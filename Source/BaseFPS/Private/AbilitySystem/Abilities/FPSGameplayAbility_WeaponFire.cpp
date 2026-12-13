// Copyright BaseFPS. All Rights Reserved.

#include "AbilitySystem/Abilities/FPSGameplayAbility_WeaponFire.h"

#include "Abilities/GameplayAbilityTargetTypes.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "BaseFPS.h"
#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "FPSGameplayTags.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameplayEffect.h"
#include "GameplayPrediction.h"
#include "Weapon/FPSWeapon.h"
#include "Weapon/FPSWeaponData.h"
#include "Weapon/FPSWeaponTypes.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSGameplayAbility_WeaponFire)

namespace FPSWeaponFirePrivate
{
	/** How far a client's trace start may be from the server's view location of the shooter (camera offset plus movement lag). */
	constexpr float MaxTraceStartError = 150.0f;

	/** Slack on the range check for net quantization of the hit locations. */
	constexpr float RangeTolerance = 50.0f;

	/** How far a hit may be from the target's server location (capsule size plus movement lag). Step 11 replaces it with rewind. */
	constexpr float MaxTargetError = 200.0f;
}

UFPSGameplayAbility_WeaponFire::UFPSGameplayAbility_WeaponFire(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// One instance per player keeps the target data binding; prediction lets the owner shoot without a round trip.
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

	// Owned by the reload ability while it runs.
	ActivationBlockedTags.AddTag(FPSGameplayTags::State_Reloading);
}

bool UFPSGameplayAbility_WeaponFire::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags))
	{
		return false;
	}

	const AFPSWeapon* Weapon = Cast<AFPSWeapon>(GetSourceObject(Handle, ActorInfo));
	if (!IsValid(Weapon))
	{
		return false;
	}

	// The owning client reads the replicated count, so an empty magazine does not even ask the server.
	return Weapon->GetMagazineAmmo() > 0;
}

void UFPSGameplayAbility_WeaponFire::ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo) const
{
	Super::ApplyCost(Handle, ActorInfo, ActivationInfo);

	// Ammo is server state (Lyra spends item stacks the same way). The owner learns the new count through replication.
	if (ActorInfo == nullptr)
	{
		return;
	}

	if (!ActorInfo->IsNetAuthority())
	{
		return;
	}

	AFPSWeapon* Weapon = Cast<AFPSWeapon>(GetSourceObject(Handle, ActorInfo));
	if (!IsValid(Weapon))
	{
		return;
	}

	Weapon->ConsumeRound();
}

void UFPSGameplayAbility_WeaponFire::ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo) const
{
	// Replaces UGameplayAbility::ApplyCooldown instead of extending it: the engine version applies the cooldown effect's CDO,
	// which has no duration here because the duration is the weapon's fire interval (Data.Cooldown SetByCaller).
	if (!IsValid(CooldownGameplayEffectClass))
	{
		return;
	}

	const AFPSWeapon* Weapon = Cast<AFPSWeapon>(GetSourceObject(Handle, ActorInfo));
	if (!IsValid(Weapon))
	{
		return;
	}

	const UFPSWeaponData* WeaponData = Weapon->GetWeaponData();
	if (!IsValid(WeaponData))
	{
		return;
	}

	const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(Handle, ActorInfo, ActivationInfo, CooldownGameplayEffectClass,
		GetAbilityLevel(Handle, ActorInfo));
	if (!SpecHandle.IsValid())
	{
		return;
	}

	SpecHandle.Data->SetSetByCallerMagnitude(FPSGameplayTags::Data_Cooldown, WeaponData->GetFireInterval());
	ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, SpecHandle);
}

void UFPSGameplayAbility_WeaponFire::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	if (ActorInfo == nullptr)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponentFromActorInfo();
	if (!IsValid(AbilitySystem))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Checked before anything is committed so a misconfigured GA_Weapon_Fire spends no ammo.
	if (!IsValid(DamageEffectClass))
	{
		UE_LOG(LogBaseFPS, Error, TEXT("%s: DamageEffectClass is not set"), *GetNameSafe(this));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const AFPSWeapon* Weapon = Cast<AFPSWeapon>(GetSourceObject(Handle, ActorInfo));
	if (!IsValid(Weapon))
	{
		UE_LOG(LogBaseFPS, Error, TEXT("%s: granted without an AFPSWeapon source object"), *GetNameSafe(this));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const UFPSWeaponData* WeaponData = Weapon->GetWeaponData();
	if (!IsValid(WeaponData))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Both sides listen. The owning client calls the handler itself below; the server is called when the client's data arrives.
	const FPredictionKey ActivationKey = ActivationInfo.GetActivationPredictionKey();
	TargetDataDelegateHandle = AbilitySystem->AbilityTargetDataSetDelegate(Handle, ActivationKey).AddUObject(this, &ThisClass::OnTargetDataReady);

	if (ActorInfo->IsLocallyControlled())
	{
		FHitResult Hit;
		if (!TraceShot(*ActorInfo, *Weapon, *WeaponData, Hit))
		{
			EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
			return;
		}

		// The handle owns the new entry (shared pointer), as in Lyra's StartRangedWeaponTargeting.
		const FGameplayAbilityTargetDataHandle TargetData(new FGameplayAbilityTargetData_SingleTargetHit(Hit));
		OnTargetDataReady(TargetData, FGameplayTag());
		return;
	}

	// Server for a remote client: the target data may have arrived before this activation did.
	AbilitySystem->CallReplicatedTargetDataDelegatesIfSet(Handle, ActivationKey);
}

void UFPSGameplayAbility_WeaponFire::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// Every path ends here (fired, failed commit, misconfigured, cancelled); the cleanup is safe to run twice.
	if (IsEndAbilityValid(Handle, ActorInfo))
	{
		UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponentFromActorInfo();
		if (IsValid(AbilitySystem))
		{
			const FPredictionKey ActivationKey = ActivationInfo.GetActivationPredictionKey();
			AbilitySystem->AbilityTargetDataSetDelegate(Handle, ActivationKey).Remove(TargetDataDelegateHandle);
			AbilitySystem->ConsumeClientReplicatedTargetData(Handle, ActivationKey);
		}

		TargetDataDelegateHandle.Reset();
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

bool UFPSGameplayAbility_WeaponFire::TraceShot(const FGameplayAbilityActorInfo& ActorInfo, const AFPSWeapon& Weapon,
	const UFPSWeaponData& WeaponData, FHitResult& OutHit) const
{
	const APawn* AvatarPawn = Cast<APawn>(ActorInfo.AvatarActor.Get());
	if (!IsValid(AvatarPawn))
	{
		return false;
	}

	const AController* Controller = AvatarPawn->GetController();
	if (!IsValid(Controller))
	{
		return false;
	}

	const UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return false;
	}

	// For a player this is the camera, so the shot goes where the crosshair points.
	FVector ViewLocation = FVector::ZeroVector;
	FRotator ViewRotation = FRotator::ZeroRotator;
	Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);

	const FVector TraceEnd = ViewLocation + ViewRotation.Vector() * WeaponData.GetMaxRange();

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(FPSWeaponFire), false, AvatarPawn);
	QueryParams.AddIgnoredActor(&Weapon);

	if (!World->LineTraceSingleByChannel(OutHit, ViewLocation, TraceEnd, FPSCollisionChannels::Weapon, QueryParams))
	{
		// A miss still carries the shot line; the server reads TraceStart from it.
		OutHit = FHitResult(ViewLocation, TraceEnd);
	}

	return true;
}

bool UFPSGameplayAbility_WeaponFire::IsHitPlausible(const FGameplayAbilityActorInfo& ActorInfo, const UFPSWeaponData& WeaponData,
	const FHitResult& Hit) const
{
	const APawn* AvatarPawn = Cast<APawn>(ActorInfo.AvatarActor.Get());
	if (!IsValid(AvatarPawn))
	{
		return false;
	}

	if (Hit.GetActor() == AvatarPawn)
	{
		return false;
	}

	const FVector TraceStart = Hit.TraceStart;
	const float MaxStartError = FPSWeaponFirePrivate::MaxTraceStartError;
	if (FVector::DistSquared(TraceStart, AvatarPawn->GetPawnViewLocation()) > FMath::Square(MaxStartError))
	{
		return false;
	}

	const FVector ImpactPoint(Hit.ImpactPoint);
	const float MaxDistance = WeaponData.GetMaxRange() + FPSWeaponFirePrivate::RangeTolerance;
	if (FVector::DistSquared(TraceStart, ImpactPoint) > FMath::Square(MaxDistance))
	{
		return false;
	}

	// The client picks the actor it hit, so the server checks that the actor is where the hit is.
	const AActor* HitActor = Hit.GetActor();
	if (!IsValid(HitActor))
	{
		return false;
	}

	const float MaxTargetError = FPSWeaponFirePrivate::MaxTargetError;
	if (FVector::DistSquared(ImpactPoint, HitActor->GetActorLocation()) > FMath::Square(MaxTargetError))
	{
		return false;
	}

	const UWorld* World = AvatarPawn->GetWorld();
	if (!IsValid(World))
	{
		return false;
	}

	// No static geometry between the shot's start and the hit. Moving objects are left out so their lag cannot reject a fair shot.
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(FPSWeaponFireValidate), false, AvatarPawn);
	QueryParams.AddIgnoredActor(HitActor);
	return !World->LineTraceTestByObjectType(TraceStart, ImpactPoint, FCollisionObjectQueryParams(ECC_WorldStatic), QueryParams);
}

void UFPSGameplayAbility_WeaponFire::OnTargetDataReady(const FGameplayAbilityTargetDataHandle& InData, FGameplayTag ApplicationTag)
{
	UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponentFromActorInfo();
	if (!IsValid(AbilitySystem))
	{
		return;
	}

	if (CurrentActorInfo == nullptr)
	{
		return;
	}

	// A copy shares the entries, so consuming the ASC's cached data below cannot free what we still read.
	const FGameplayAbilityTargetDataHandle TargetData = InData;
	const FPredictionKey ActivationKey = CurrentActivationInfo.GetActivationPredictionKey();

	{
		// Client: commit and the cooldown effect fall under the activation's prediction key. Server: does nothing.
		FScopedPredictionWindow ScopedPrediction(AbilitySystem);

		if (CurrentActorInfo->IsLocallyControlled() && !CurrentActorInfo->IsNetAuthority())
		{
			AbilitySystem->CallServerSetReplicatedTargetData(CurrentSpecHandle, ActivationKey, TargetData, ApplicationTag,
				AbilitySystem->ScopedPredictionKey);
		}

		AbilitySystem->ConsumeClientReplicatedTargetData(CurrentSpecHandle, ActivationKey);

		// Spends a round (server) and starts the fire interval. Fails on an empty magazine or a shot that came too early.
		if (!CommitAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo))
		{
			EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
			return;
		}
	}

	if (CurrentActorInfo->IsNetAuthority())
	{
		ApplyDamage(TargetData);
	}

	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UFPSGameplayAbility_WeaponFire::ApplyDamage(const FGameplayAbilityTargetDataHandle& TargetData) const
{
	if (CurrentActorInfo == nullptr)
	{
		return;
	}

	const AFPSWeapon* Weapon = Cast<AFPSWeapon>(GetSourceObject(CurrentSpecHandle, CurrentActorInfo));
	if (!IsValid(Weapon))
	{
		return;
	}

	const UFPSWeaponData* WeaponData = Weapon->GetWeaponData();
	if (!IsValid(WeaponData))
	{
		return;
	}

	// TraceShot sends exactly one entry. Anything else did not come from this ability.
	if (TargetData.Num() != 1)
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: rejected target data with %d entries"), *GetNameSafe(this), TargetData.Num());
		return;
	}

	const FGameplayAbilityTargetData* Entry = TargetData.Get(0);
	if (Entry == nullptr)
	{
		return;
	}

	const FHitResult* Hit = Entry->GetHitResult();
	if (Hit == nullptr)
	{
		return;
	}

	// A miss: nothing to damage.
	if (!Hit->bBlockingHit)
	{
		return;
	}

	// Walls and props have no ability system: nothing to damage and nothing to check.
	if (UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Hit->GetActor()) == nullptr)
	{
		return;
	}

	if (!IsHitPlausible(*CurrentActorInfo, *WeaponData, *Hit))
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: rejected an implausible hit on %s"), *GetNameSafe(this), *GetNameSafe(Hit->GetActor()));
		return;
	}

	const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo,
		DamageEffectClass, GetAbilityLevel(CurrentSpecHandle, CurrentActorInfo));
	if (!SpecHandle.IsValid())
	{
		return;
	}

	SpecHandle.Data->SetSetByCallerMagnitude(FPSGameplayTags::Data_Damage, WeaponData->GetDamage());

	// Applies to the hit actor's ASC (a player character resolves to its PlayerState's).
	ApplyGameplayEffectSpecToTarget(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, SpecHandle, TargetData);
}
