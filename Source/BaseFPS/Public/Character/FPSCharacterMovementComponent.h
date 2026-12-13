// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"

#include "FPSCharacterMovementComponent.generated.h"

/**
 * Adds a predicted sprint. The owning client sends bWantsToSprint with every saved move (FLAG_Custom_0),
 * so the server simulates the same speed and does not correct the client.
 * Whether the player may sprint (stamina) is decided by UFPSGameplayAbility_Sprint. The server accepts a remote
 * client's flag only while that ability's State.Sprinting tag is on the owner's ASC.
 */
UCLASS()
class BASEFPS_API UFPSCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	virtual float GetMaxSpeed() const override;
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;

	/** Set on the locally controlled side only. The server takes the value from the client's moves. */
	void SetWantsToSprint(bool bInWantsToSprint) { bWantsToSprint = bInWantsToSprint; }
	bool GetWantsToSprint() const { return bWantsToSprint; }

protected:
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;

protected:
	/** MaxWalkSpeed multiplier while sprinting on the ground. */
	UPROPERTY(EditDefaultsOnly, Category = "Character Movement: Sprint", meta = (ClampMin = "1.0"))
	float SprintSpeedMultiplier = 1.5f;

	/** Not a replicated property: it travels inside the saved moves. */
	UPROPERTY(Transient)
	bool bWantsToSprint = false;
};
