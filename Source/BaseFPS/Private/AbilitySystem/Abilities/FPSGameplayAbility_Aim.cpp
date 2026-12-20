// Copyright BaseFPS. All Rights Reserved.

#include "AbilitySystem/Abilities/FPSGameplayAbility_Aim.h"

#include "FPSGameplayTags.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSGameplayAbility_Aim)

UFPSGameplayAbility_Aim::UFPSGameplayAbility_Aim(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// One instance per player; prediction lets the owner start aiming without a round trip.
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

	// Keeps trying while the key is held, so aiming starts as soon as a blocking sprint ends.
	bActivateWhileInputHeld = true;

	ActivationOwnedTags.AddTag(FPSGameplayTags::State_Aiming);
	ActivationBlockedTags.AddTag(FPSGameplayTags::State_Sprinting);
}

void UFPSGameplayAbility_Aim::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	// No cost or cooldown is set; Commit still runs the checks a subclass or GA_Aim may add.
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Stays active until InputReleased. State.Aiming (ActivationOwnedTags) does the rest.
}

void UFPSGameplayAbility_Aim::InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputReleased(Handle, ActorInfo, ActivationInfo);

	// Runs where the key was released (owning client or listen host). EndAbility replicates the end to the server.
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}
