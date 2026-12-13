// Copyright BaseFPS. All Rights Reserved.

#include "AbilitySystem/Abilities/FPSGameplayAbility_WeaponReload.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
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

	// The server refills the magazine when its own wait ends; the client's end, which may arrive first, must not cut it short.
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

	// TODO: Play the reload montage here in step 8 and finish on its notify instead of a fixed delay.
	UAbilityTask_WaitDelay* WaitReload = UAbilityTask_WaitDelay::WaitDelay(this, WeaponData->GetReloadDuration());
	WaitReload->OnFinish.AddDynamic(this, &ThisClass::OnReloadFinished);
	WaitReload->ReadyForActivation();
}

void UFPSGameplayAbility_WeaponReload::OnReloadFinished()
{
	// Both sides wait the same duration. Only the server moves rounds; the owner receives the counts by replication.
	if (CurrentActorInfo != nullptr && CurrentActorInfo->IsNetAuthority())
	{
		AFPSWeapon* Weapon = Cast<AFPSWeapon>(GetSourceObject(CurrentSpecHandle, CurrentActorInfo));
		if (IsValid(Weapon))
		{
			Weapon->Reload();
		}
	}

	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
