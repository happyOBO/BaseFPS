// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Character/FPSCharacterTypes.h"
#include "Kismet/KismetMathLibrary.h"

#include "FPSAnimInstance.generated.h"

class APawn;
class UAnimSequence;
class UCharacterMoverComponent;
class UFPSWeaponData;

/** Where ground locomotion is between standing and cycling. The body AnimBP's Starting and Stopping states follow it. */
UENUM()
enum class EFPSLocomotionPhase : uint8
{
	Idle,
	Start,
	Cycle,
	Stop
};

/**
 * Parent class of the character body AnimBP (ABP_FPSCharacter) and the weapon layer AnimBPs (ABP_WeaponLayers_*).
 * NativeUpdateAnimation copies the owner's state on the game thread; NativeThreadSafeUpdateAnimation derives the values the
 * anim graph reads on a worker thread. Simulated proxies work the same way: velocity and falling come from the Mover
 * component's replicated state, view pitch from the pawn's replicated view, and State.Sprinting and State.Aiming from the
 * replicated activation-owned tags of the sprint and aim abilities.
 * Start and stop clips are distance matched here: the start clip follows the distance travelled since the move input began,
 * the stop clip the distance left until the character stops. The move input comes from Mover's replicated sync state.
 * Standing still, the root yaw offset keeps the feet planted while the capsule turns with the view, and turn in place clips
 * step the feet around once they fall too far behind. Only the lower body turns; the upper body keeps facing the view.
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
	/** Worker thread: moves the locomotion phase on and distance matches the start or stop clip. */
	void UpdateLocomotionPhase(float DeltaSeconds);

	/** Picks the start clip for the move input's direction and the current gait. Without one, the cycle plays at once. */
	void EnterStart();

	/** Picks the stop clip for the velocity's direction and speed. Without one, the cycle slows into the idle pose. */
	void EnterStop();

	void UpdateStart(float DeltaSeconds);
	void UpdateStop(float DeltaSeconds);

	/** Stopping distance left at the current speed and deceleration. */
	float GetRemainingStopDistance() const;

	void SetLocomotionPhase(EFPSLocomotionPhase NewPhase);

	/** True while the feet may stay behind the capsule's facing: on the ground and standing or stopping. */
	bool IsStandingForTurnInPlace() const;

	/** Worker thread: counters the capsule's turn while standing, and springs back to 0 otherwise. */
	void UpdateRootYawOffset(float DeltaSeconds);

	/** Worker thread: starts, advances and ends the turn in place clips. Runs after UpdateRootYawOffset. */
	void UpdateTurnInPlace(float DeltaSeconds);

	/** Picks the turn clip for RootYawOffset and starts it. Without one, the feet stay twisted up to MaxRootYawOffset. */
	void EnterTurnInPlace();

	void EndTurnInPlace();

	/** Below this horizontal speed the character counts as standing still. */
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion", meta = (ClampMin = "0.0", Units = "CentimetersPerSecond"))
	float MoveSpeedThreshold = 3.0f;

	/** Movement that begins below this speed plays a start clip. A faster restart goes straight to the cycle. */
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Start Stop", meta = (ClampMin = "0.0", Units = "CentimetersPerSecond"))
	float StartMaxSpeed = 150.0f;

	/** A move input that ends at or above this speed plays a stop clip. */
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Start Stop", meta = (ClampMin = "0.0", Units = "CentimetersPerSecond"))
	float StopMinSpeed = 100.0f;

	/** The start clip hands over to the cycle once the speed stops rising, but not before this. */
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Start Stop", meta = (ClampMin = "0.0", Units = "Seconds"))
	float MinStartDuration = 0.2f;

	/** Speed gain per second under which the start counts as settled. */
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Start Stop", meta = (ClampMin = "0.0", Units = "CentimetersPerSecondSquared"))
	float StartSettleAcceleration = 300.0f;

	/**
	 * Deceleration assumed for the stopping distance until the speed has been seen falling. Matches Mover's default
	 * UCommonLegacyMovementSettings::Deceleration.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Start Stop", meta = (ClampMin = "1.0", Units = "CentimetersPerSecondSquared"))
	float StopFallbackDeceleration = 4000.0f;

	/** Play rate range distance matching may run a start clip at. Keeps a near-stationary start from freezing the clip. */
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Start Stop")
	FVector2D StartPlayRateClamp = FVector2D(0.5, 2.0);

	/** Once the feet are this far behind the capsule's facing, a turn in place clip plays. */
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Turn In Place", meta = (ClampMin = "0.0", ClampMax = "180.0", Units = "Degrees"))
	float TurnInPlaceStartAngle = 90.0f;

	/** The feet never fall further behind than this. Past it they turn along with the capsule. */
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Turn In Place", meta = (ClampMin = "0.0", ClampMax = "180.0", Units = "Degrees"))
	float MaxRootYawOffset = 135.0f;

	/** Play rate of a turn clip when the feet are TurnInPlaceStartAngle (X) up to MaxRootYawOffset (Y) behind. */
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Turn In Place")
	FVector2D TurnPlayRateRange = FVector2D(1.0, 1.5);

	/** Stiffness of the critically damped spring that turns the feet back to the capsule's facing once the character moves. */
	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Turn In Place", meta = (ClampMin = "0.0"))
	float RootYawOffsetBlendOutStiffness = 80.0f;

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

	/**
	 * Game thread copy of the capsule's vertical axis in mesh space, at height 0. The capsule turns about it, and it need not
	 * pass through the mesh's origin: BP_PlayerCharacter sets the body back from the capsule for the first person camera.
	 */
	UPROPERTY(Transient)
	FVector RootYawPivot = FVector::ZeroVector;

	/** Game thread copy of where the owner looks. */
	UPROPERTY(Transient)
	FRotator AimRotation = FRotator::ZeroRotator;

	/** Game thread copy of the move input in world space, magnitude 0 to 1. Mover replicates it, so it holds on every role. */
	UPROPERTY(Transient)
	FVector MoveIntent = FVector::ZeroVector;

	/**
	 * Game thread copy of the ground speed the gait asks for. Only the owner and the server update it; simulated proxies keep
	 * the settings' default and so pick the jog starts and stops.
	 */
	UPROPERTY(Transient)
	float GaitSpeed = 0.0f;

	/** The weapon data LocomotionAnims was copied from, to copy again only when the weapon changes. */
	UPROPERTY(Transient)
	TObjectPtr<const UFPSWeaponData> LocomotionAnimsSource = nullptr;

	/** Game thread copy of the held weapon's start and stop clips. Empty without a weapon. */
	UPROPERTY(Transient)
	FFPSLocomotionAnims LocomotionAnims;

	UPROPERTY(Transient)
	EFPSLocomotionPhase LocomotionPhase = EFPSLocomotionPhase::Idle;

	UPROPERTY(Transient)
	float PhaseElapsedTime = 0.0f;

	UPROPERTY(Transient)
	float PreviousGroundSpeed = 0.0f;

	/** Change of GroundSpeed per second over the last update. Positive while speeding up. */
	UPROPERTY(Transient)
	float SpeedChangeRate = 0.0f;

	/** Distance covered since the start clip began. */
	UPROPERTY(Transient)
	float StartDistanceTravelled = 0.0f;

	/** Capsule yaw at the last update, to measure how far it turned since. */
	UPROPERTY(Transient)
	float PreviousActorYaw = 0.0f;

	/** False until the first update has stored PreviousActorYaw. */
	UPROPERTY(Transient)
	bool bHasPreviousActorYaw = false;

	/** State of the spring that turns the feet back while moving. Reset while standing. */
	UPROPERTY(Transient)
	FFloatSpringState RootYawOffsetSpringState;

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

	/** True while the start clip plays. The Starting state follows it. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Start Stop")
	bool bIsStarting = false;

	/** True while the stop clip plays. The Stopping state follows it. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Start Stop")
	bool bIsStopping = false;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Start Stop")
	TObjectPtr<UAnimSequence> StartSequence = nullptr;

	/** Distance matched time in StartSequence. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Start Stop")
	float StartTime = 0.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Start Stop")
	TObjectPtr<UAnimSequence> StopSequence = nullptr;

	/** Distance matched time in StopSequence. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Start Stop")
	float StopTime = 0.0f;

	/**
	 * Yaw of the feet relative to the capsule, -MaxRootYawOffset to MaxRootYawOffset. Negative when the capsule turned right of
	 * them. Drives the Rotate Root Bone node on the lower body branch.
	 */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Turn In Place")
	float RootYawOffset = 0.0f;

	/**
	 * Component space move of the root that, added after the Rotate Root Bone node's turn about the mesh origin, makes the root
	 * turn about the capsule's axis (RootYawPivot) instead.
	 */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Turn In Place")
	FVector RootYawOffsetTranslation = FVector::ZeroVector;

	/** True while a turn clip turns the feet. The TurningInPlace state follows it. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Turn In Place")
	bool bIsTurningInPlace = false;

	/** True while a finished turn clip settles. The TurnRecovery state follows it; a new turn can blend in over it. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Turn In Place")
	bool bIsTurnRecovering = false;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Turn In Place")
	TObjectPtr<UAnimSequence> TurnSequence = nullptr;

	/** Time in TurnSequence. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Turn In Place")
	float TurnTime = 0.0f;

	/** The clip the TurnRecovery state plays out: the turn clip that finished turning. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Turn In Place")
	TObjectPtr<UAnimSequence> TurnRecoverySequence = nullptr;

	/** Time in TurnRecoverySequence. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion|Turn In Place")
	float TurnRecoveryTime = 0.0f;

	/** View pitch, -90 (down) to 90 (up). Drives the aim offset. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Aim")
	float AimPitch = 0.0f;
};
