// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DefaultMovementSet/CharacterMoverComponent.h"

#include "FPSMoverComponent.generated.h"

struct FFPSMoverInputs;

/**
 * Player movement on Mover (Network Prediction backend). Before each simulation tick it turns FFPSMoverInputs into the
 * crouch intent and the ground speed and acceleration; UCharacterMoverComponent then handles jump and stance from that intent.
 * Runs on the owning client, on the server, and again during client resimulation, so it may only read the input cmd and
 * this component's simulation state.
 */
UCLASS(ClassGroup = (BaseFPS), meta = (BlueprintSpawnableComponent))
class BASEFPS_API UFPSMoverComponent : public UCharacterMoverComponent
{
	GENERATED_BODY()

public:
	UFPSMoverComponent();

	virtual void OnPreSimulate(const FMoverTimeStep& TimeStep, const FMoverTickStartData& StartingData) override;

protected:
	/**
	 * Crouch intent, then ground speed and acceleration for this tick. Shared settings are not rollback state, so both are
	 * written every tick from the input and the simulated stance: a resimulated tick then moves as the original one did.
	 */
	void ApplyInputs(const FFPSMoverInputs& Inputs);

	/** Ground speed for the requested gait. Aim caps every gait at AimSpeed; sprint beats walk; walk beats jog. */
	float GetGaitSpeed(const FFPSMoverInputs& Inputs) const;

	/**
	 * The server trusts a remote client's sprint flag only while its own copy of the sprint ability is active, so a modified
	 * client cannot sprint without paying stamina. The owning client and a listen host trust their own input.
	 */
	bool CanSprint() const;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Mover|Gait", meta = (ClampMin = "0.0", Units = "CentimetersPerSecond"))
	float WalkSpeed = 200.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Mover|Gait", meta = (ClampMin = "0.0", Units = "CentimetersPerSecond"))
	float JogSpeed = 600.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Mover|Gait", meta = (ClampMin = "0.0", Units = "CentimetersPerSecond"))
	float SprintSpeed = 900.0f;

	/** Highest ground speed while aiming. Walking slower than this stays at the walk speed. */
	UPROPERTY(EditDefaultsOnly, Category = "Mover|Gait", meta = (ClampMin = "0.0", Units = "CentimetersPerSecond"))
	float AimSpeed = 300.0f;

	/** Ground acceleration while standing. Crouched values come from UStanceSettings. */
	UPROPERTY(EditDefaultsOnly, Category = "Mover|Gait", meta = (ClampMin = "0.0", Units = "CentimetersPerSecondSquared"))
	float StandingAcceleration = 2048.0f;
};
