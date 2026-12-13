// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "ActiveGameplayEffectHandle.h"

#include "FPSGameplayAbility_Sprint.generated.h"

class UGameplayEffect;

/**
 * Hold-to-sprint. Local predicted: the owning client starts at once and the server confirms.
 * Speed comes from UFPSCharacterMovementComponent, which sends the sprint request with every move.
 * The start cost is CostGameplayEffectClass; the drain is SprintEffectClass, applied while active.
 * Ends on input release or when Stamina reaches 0.
 */
UCLASS()
class BASEFPS_API UFPSGameplayAbility_Sprint : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UFPSGameplayAbility_Sprint(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	/** Only the locally controlled side sets the movement flag; the server reads it from the client's moves. */
	void SetWantsToSprint(const FGameplayAbilityActorInfo* ActorInfo, bool bInWantsToSprint) const;

	UFUNCTION()
	void OnStaminaThresholdChanged(bool bMatchesComparison, float CurrentValue);

protected:
	/** Infinite periodic effect that drains Stamina while sprinting (GE_SprintDrain). Assigned in GA_Sprint. */
	UPROPERTY(EditDefaultsOnly, Category = "Sprint")
	TSubclassOf<UGameplayEffect> SprintEffectClass = nullptr;

	/** The drain effect applied by the current activation. */
	UPROPERTY(Transient)
	FActiveGameplayEffectHandle SprintEffectHandle;
};
