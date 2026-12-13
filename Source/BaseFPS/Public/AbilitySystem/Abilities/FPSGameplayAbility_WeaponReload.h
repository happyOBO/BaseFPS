// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/FPSGameplayAbility.h"

#include "FPSGameplayAbility_WeaponReload.generated.h"

/**
 * Reloads the weapon that granted it (the spec's source object is the AFPSWeapon). Local predicted.
 * Owns State.Reloading for the weapon's reload duration, which blocks fire; the server then refills the magazine.
 * Can only activate when the magazine is not full and the reserve has rounds.
 */
UCLASS()
class BASEFPS_API UFPSGameplayAbility_WeaponReload : public UFPSGameplayAbility
{
	GENERATED_BODY()

public:
	UFPSGameplayAbility_WeaponReload(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	UFUNCTION()
	void OnReloadFinished();
};
