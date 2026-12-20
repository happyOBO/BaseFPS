// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"

#include "FPSAnimInstance.generated.h"

class APawn;
class UCharacterMoverComponent;

/**
 * Parent class of the character body AnimBP (ABP_FPSCharacter) and the weapon layer AnimBPs (ABP_WeaponLayers_*).
 * NativeUpdateAnimation copies the owner's state on the game thread; NativeThreadSafeUpdateAnimation derives the values the
 * anim graph reads on a worker thread. Simulated proxies work the same way: velocity and falling come from the Mover
 * component's replicated state, view pitch from the pawn's replicated view, and State.Sprinting and State.Aiming from the
 * replicated activation-owned tags of the sprint and aim abilities.
 */
UCLASS()
class BASEFPS_API UFPSAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual void NativeThreadSafeUpdateAnimation(float DeltaSeconds) override;

protected:
	/** Below this horizontal speed the character counts as standing still. */
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion", meta = (ClampMin = "0.0", Units = "CentimetersPerSecond"))
	float MoveSpeedThreshold = 3.0f;

	/** The pawn owning the mesh. Null in the AnimBP editor preview, where every value keeps its default. */
	UPROPERTY(Transient)
	TObjectPtr<APawn> OwningPawn = nullptr;

	/** The owner's Mover component. Null on pawns that move without Mover. */
	UPROPERTY(Transient)
	TObjectPtr<UCharacterMoverComponent> MoverComponent = nullptr;

	/** Game thread copy of the owner's velocity. */
	UPROPERTY(Transient)
	FVector Velocity = FVector::ZeroVector;

	/** Game thread copy of the owner's rotation. */
	UPROPERTY(Transient)
	FRotator ActorRotation = FRotator::ZeroRotator;

	/** Game thread copy of where the owner looks. */
	UPROPERTY(Transient)
	FRotator AimRotation = FRotator::ZeroRotator;

	/** Horizontal speed. Drives the locomotion blend spaces. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion")
	float GroundSpeed = 0.0f;

	/** Movement direction relative to the actor's facing, -180 to 180 degrees. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion")
	float Direction = 0.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion")
	bool bShouldMove = false;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion")
	bool bIsFalling = false;

	/** True while the owner's ASC carries State.Sprinting. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion")
	bool bIsSprinting = false;

	/** True while the owner's ASC carries State.Aiming. The weapon layer's WeaponPose switches to its aim pose on it. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Aim")
	bool bIsAiming = false;

	/** View pitch, -90 (down) to 90 (up). Drives the aim offset. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Aim")
	float AimPitch = 0.0f;
};
