// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/FPSGameplayAbility.h"

#include "FPSGameplayAbility_Aim.generated.h"

/**
 * Hold-to-aim (ADS). Local predicted: the owning client starts at once and the server confirms.
 * Everything else follows the activation-owned State.Aiming tag: AFPSCharacter::ProduceInput sends it with every Mover input cmd
 * (UFPSMoverComponent slows the ground speed), AFPSCharacter narrows the local camera's field of view, and UFPSAnimInstance
 * exposes it to the weapon layer's WeaponPose. Cannot start while sprinting; sprint cannot start while aiming.
 * Granted by the weapon's ability set, so a pawn without a weapon cannot aim.
 */
UCLASS()
class BASEFPS_API UFPSGameplayAbility_Aim : public UFPSGameplayAbility
{
	GENERATED_BODY()

public:
	UFPSGameplayAbility_Aim(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) override;
};
