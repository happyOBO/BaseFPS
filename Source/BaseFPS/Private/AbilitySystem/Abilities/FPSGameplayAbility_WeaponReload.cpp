// Copyright BaseFPS. All Rights Reserved.

#include "AbilitySystem/Abilities/FPSGameplayAbility_WeaponReload.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Animation/AnimMontage.h"
#include "BaseFPS.h"
#include "FPSGameplayTags.h"
#include "Weapon/FPSWeapon.h"
#include "Weapon/FPSWeaponData.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSGameplayAbility_WeaponReload)

UFPSGameplayAbility_WeaponReload::UFPSGameplayAbility_WeaponReload(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

	// The server refills the magazine on its own montage's notify; the client's end, which may arrive first, must not cut it short.
	bServerRespectsRemoteAbilityCancellation = false;

	// UFPSGameplayAbility_WeaponFire is blocked by this tag.
	ActivationOwnedTags.AddTag(FPSGameplayTags::State_Reloading);
}

bool UFPSGameplayAbility_WeaponReload::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	const AFPSWeapon* Weapon = Cast<AFPSWeapon>(GetSourceObject(Handle, ActorInfo));
	if (!IsValid(Weapon))
	{
		return false;
	}

	// The owning client checks its replicated counts; the server checks the real ones.
	return Weapon->CanReload();
}

void UFPSGameplayAbility_WeaponReload::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const AFPSWeapon* Weapon = Cast<AFPSWeapon>(GetSourceObject(Handle, ActorInfo));
	if (!IsValid(Weapon))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const UFPSWeaponData* WeaponData = Weapon->GetWeaponData();
	if (!IsValid(WeaponData))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UAnimMontage* ReloadMontage = WeaponData->GetReloadMontage();
	if (!IsValid(ReloadMontage))
	{
		UE_LOG(LogBaseFPS, Error, TEXT("%s: %s has no ReloadMontage"), *GetNameSafe(this), *GetNameSafe(WeaponData));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Only the server moves rounds, so only it listens. Started before the montage so the notify cannot be missed.
	if (ActorInfo->IsNetAuthority())
	{
		UAbilityTask_WaitGameplayEvent* WaitMagazine = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
			this, FPSGameplayTags::Event_Weapon_MagazineInserted, nullptr, true, true);
		WaitMagazine->EventReceived.AddDynamic(this, &ThisClass::OnMagazineInserted);
		WaitMagazine->ReadyForActivation();
	}

	// Played through the ASC, so the server replicates it to the other clients and the owner predicts its own copy.
	UAbilityTask_PlayMontageAndWait* PlayReload = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this, NAME_None, ReloadMontage);
	PlayReload->OnBlendOut.AddDynamic(this, &ThisClass::OnReloadMontageEnded);
	PlayReload->OnCompleted.AddDynamic(this, &ThisClass::OnReloadMontageEnded);
	PlayReload->OnInterrupted.AddDynamic(this, &ThisClass::OnReloadMontageInterrupted);
	PlayReload->OnCancelled.AddDynamic(this, &ThisClass::OnReloadMontageInterrupted);
	PlayReload->ReadyForActivation();
}

void UFPSGameplayAbility_WeaponReload::OnMagazineInserted(FGameplayEventData Payload)
{
	if (CurrentActorInfo == nullptr || !CurrentActorInfo->IsNetAuthority())
	{
		return;
	}

	// The owner receives the new counts by replication.
	AFPSWeapon* Weapon = Cast<AFPSWeapon>(GetSourceObject(CurrentSpecHandle, CurrentActorInfo));
	if (!IsValid(Weapon))
	{
		return;
	}

	Weapon->Reload();
}

void UFPSGameplayAbility_WeaponReload::OnReloadMontageEnded()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UFPSGameplayAbility_WeaponReload::OnReloadMontageInterrupted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}
