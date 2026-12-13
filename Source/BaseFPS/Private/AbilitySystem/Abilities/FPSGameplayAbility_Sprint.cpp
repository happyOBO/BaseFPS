// Copyright BaseFPS. All Rights Reserved.

#include "AbilitySystem/Abilities/FPSGameplayAbility_Sprint.h"

#include "Abilities/Tasks/AbilityTask_WaitAttributeChangeThreshold.h"
#include "AbilitySystem/FPSAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "BaseFPS.h"
#include "Character/FPSCharacterMovementComponent.h"
#include "FPSGameplayTags.h"
#include "GameplayEffect.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSGameplayAbility_Sprint)

UFPSGameplayAbility_Sprint::UFPSGameplayAbility_Sprint(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// One instance per player holds the drain handle; prediction lets the owner start without a round trip.
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

	// GE_StaminaRegen ignores this tag, so regeneration pauses while sprinting.
	ActivationOwnedTags.AddTag(FPSGameplayTags::State_Sprinting);
}

void UFPSGameplayAbility_Sprint::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	// Checked before CommitAbility so a misconfigured GA_Sprint does not charge the cost.
	if (!IsValid(SprintEffectClass))
	{
		UE_LOG(LogBaseFPS, Error, TEXT("%s: SprintEffectClass is not set"), *GetNameSafe(this));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Applies CostGameplayEffectClass (GE_SprintCost). Fails when Stamina would drop below 0.
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(Handle, ActorInfo, ActivationInfo, SprintEffectClass, GetAbilityLevel(Handle, ActorInfo));
	SprintEffectHandle = ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, SpecHandle);

	SetWantsToSprint(ActorInfo, true);

	// Broadcasts once right away with the current value, then whenever Stamina crosses 0.
	UAbilityTask_WaitAttributeChangeThreshold* WaitStamina = UAbilityTask_WaitAttributeChangeThreshold::WaitForAttributeChangeThreshold(
		this, UFPSAttributeSet::GetStaminaAttribute(), EWaitAttributeChangeComparison::LessThanOrEqualTo, 0.0f, false);
	WaitStamina->OnChange.AddDynamic(this, &ThisClass::OnStaminaThresholdChanged);
	WaitStamina->ReadyForActivation();
}

void UFPSGameplayAbility_Sprint::InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputReleased(Handle, ActorInfo, ActivationInfo);

	// Runs where the key was released (owning client or listen host). EndAbility replicates the end to the server.
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

void UFPSGameplayAbility_Sprint::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// Input release and stamina-out can both end the ability; everything below is safe to run twice.
	SetWantsToSprint(ActorInfo, false);

	if (SprintEffectHandle.IsValid())
	{
		UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponentFromActorInfo();
		if (IsValid(AbilitySystem))
		{
			AbilitySystem->RemoveActiveGameplayEffect(SprintEffectHandle);
		}

		SprintEffectHandle.Invalidate();
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UFPSGameplayAbility_Sprint::SetWantsToSprint(const FGameplayAbilityActorInfo* ActorInfo, bool bInWantsToSprint) const
{
	if (ActorInfo == nullptr)
	{
		return;
	}

	// The server learns a remote client's request from its saved moves (UFPSCharacterMovementComponent::UpdateFromCompressedFlags).
	if (!ActorInfo->IsLocallyControlled())
	{
		return;
	}

	UFPSCharacterMovementComponent* Movement = Cast<UFPSCharacterMovementComponent>(ActorInfo->MovementComponent.Get());
	if (!IsValid(Movement))
	{
		return;
	}

	Movement->SetWantsToSprint(bInWantsToSprint);
}

void UFPSGameplayAbility_Sprint::OnStaminaThresholdChanged(bool bMatchesComparison, float CurrentValue)
{
	if (!bMatchesComparison)
	{
		return;
	}

	// Out of stamina. The server's end replicates to the owner; a predicting client that sees 0 first ends its own copy.
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
