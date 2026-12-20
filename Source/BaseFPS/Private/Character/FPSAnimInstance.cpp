// Copyright BaseFPS. All Rights Reserved.

#include "Character/FPSAnimInstance.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Animation/AnimSequence.h"
#include "BaseFPS.h"
#include "Character/FPSCharacter.h"
#include "CollisionQueryParams.h"
#include "Components/SkeletalMeshComponent.h"
#include "DefaultMovementSet/CharacterMoverComponent.h"
#include "DefaultMovementSet/Settings/CommonLegacyMovementSettings.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "FPSGameplayTags.h"
#include "GameFramework/Pawn.h"
#include "KismetAnimationLibrary.h"
#include "Weapon/FPSWeapon.h"
#include "Weapon/FPSWeaponData.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSAnimInstance)

namespace
{
	/** Quadrant of a direction in degrees (-180 to 180, positive to the right, as UKismetAnimationLibrary::CalculateDirection). */
	EFPSCardinalDirection GetCardinalDirection(float AngleDegrees)
	{
		const float AbsAngle = FMath::Abs(AngleDegrees);
		if (AbsAngle <= 45.0f)
		{
			return EFPSCardinalDirection::Forward;
		}
		if (AbsAngle >= 135.0f)
		{
			return EFPSCardinalDirection::Backward;
		}
		return AngleDegrees > 0.0f ? EFPSCardinalDirection::Right : EFPSCardinalDirection::Left;
	}

	/**
	 * First time at which a rising distance curve reaches Distance, by binary search. Clamped to the clip: a distance before
	 * the curve's first value gives 0, one past its last value gives the clip length. Twelve halvings of a 2-second clip
	 * land within 0.5 ms, finer than one frame of the 30 fps source.
	 */
	float FindTimeAtDistance(const UAnimSequence& Sequence, FName CurveName, float Distance)
	{
		FAnimExtractContext Context;
		float Low = 0.0f;
		float High = Sequence.GetPlayLength();
		for (int32 Step = 0; Step < 12; ++Step)
		{
			const float Mid = 0.5f * (Low + High);
			Context.CurrentTime = Mid;
			if (Sequence.EvaluateCurveData(CurveName, Context) < Distance)
			{
				Low = Mid;
			}
			else
			{
				High = Mid;
			}
		}
		return High;
	}

	/** A clip is usable only with the curves the anim instance reads from it: distance for starts and stops, turn yaw for turns. */
	bool HasCurve(const UAnimSequence* Sequence, FName CurveName)
	{
		if (!IsValid(Sequence))
		{
			return false;
		}
		if (!Sequence->HasCurveData(CurveName, false))
		{
			UE_LOG(LogBaseFPS, Warning, TEXT("Locomotion clip %s has no %s curve; skipping it."), *GetNameSafe(Sequence),
				*CurveName.ToString());
			return false;
		}
		return true;
	}

	/** Value of a float curve at Time in Sequence. */
	float EvaluateCurveAt(const UAnimSequence& Sequence, FName CurveName, float Time)
	{
		FAnimExtractContext Context;
		Context.CurrentTime = Time;
		return Sequence.EvaluateCurveData(CurveName, Context);
	}

	/** Clears a turn clip that lacks either turn curve. Checked once per weapon, so a bad clip is not reported every frame. */
	void ValidateTurnClip(TObjectPtr<UAnimSequence>& Sequence, const FFPSTurnInPlaceAnims& TurnAnims)
	{
		if (!IsValid(Sequence))
		{
			return;
		}
		if (!HasCurve(Sequence, TurnAnims.TurnYawWeightCurveName) || !HasCurve(Sequence, TurnAnims.RemainingTurnYawCurveName))
		{
			Sequence = nullptr;
		}
	}
}

void UFPSAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();

	// Linked layer instances run on the same mesh, so they find the same pawn.
	OwningPawn = TryGetPawnOwner();
	MoverComponent = IsValid(OwningPawn) ? OwningPawn->FindComponentByClass<UCharacterMoverComponent>() : nullptr;
}

void UFPSAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	// Game thread: the only place this class reads other objects.
	if (!IsValid(OwningPawn))
	{
		return;
	}

	// Linked layer instances run on the same mesh as the body instance, which the mesh names as its anim instance.
	const USkeletalMeshComponent* MeshComponent = GetSkelMeshComponent();
	bIsLinkedLayerInstance = IsValid(MeshComponent) && MeshComponent->GetAnimInstance() != this;

	// The cached Mover component skips APawn::GetVelocity's per-call component search. It holds the velocity on every role.
	Velocity = IsValid(MoverComponent) ? MoverComponent->GetVelocity() : OwningPawn->GetVelocity();
	ActorRotation = OwningPawn->GetActorRotation();

	// The capsule's axis in mesh space, where the root has to turn about to keep the feet planted while the capsule turns.
	if (IsValid(MeshComponent))
	{
		const FVector PivotInMesh = MeshComponent->GetComponentTransform().InverseTransformPosition(OwningPawn->GetActorLocation());
		RootYawPivot = FVector(PivotInMesh.X, PivotInMesh.Y, 0.0);
	}

	// Owner and server: the controller's view. Simulated proxies have no controller and get the replicated view pitch.
	AimRotation = OwningPawn->GetBaseAimRotation();

	// Mover keeps this state as gameplay tags in its sync state, so it also holds on simulated proxies.
	bIsFalling = IsValid(MoverComponent) && MoverComponent->IsFalling();

	// State.Sprinting and State.Aiming are activation-owned tags. ReplicateActivationOwnedTags (on by default) sends them to every
	// client, so other players' characters sprint and aim too. The ASC lives on the PlayerState and may arrive later.
	const UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwningPawn);
	bIsSprinting = IsValid(AbilitySystem) && AbilitySystem->HasMatchingGameplayTag(FPSGameplayTags::State_Sprinting);
	bIsAiming = IsValid(AbilitySystem) && AbilitySystem->HasMatchingGameplayTag(FPSGameplayTags::State_Aiming);

	// Mover keeps the move input in its replicated sync state: the owner, the server and simulated proxies all see it.
	MoveIntent = IsValid(MoverComponent) ? MoverComponent->GetMovementIntent() : FVector::ZeroVector;

	// UFPSMoverComponent writes the gait speed into the shared settings on the owner and the server only.
	const UCommonLegacyMovementSettings* MovementSettings =
		IsValid(MoverComponent) ? MoverComponent->FindSharedSettings<UCommonLegacyMovementSettings>() : nullptr;
	GaitSpeed = IsValid(MovementSettings) ? MovementSettings->MaxSpeed : 0.0f;

	// The held weapon picks the start, stop and turn clips. Only the body graph plays them. Copy them only when the weapon
	// changes, so the worker thread reads this instance's own copy.
	if (!bIsLinkedLayerInstance)
	{
		const AFPSCharacter* Character = Cast<AFPSCharacter>(OwningPawn);
		const AFPSWeapon* Weapon = IsValid(Character) ? Character->GetWeapon() : nullptr;
		const UFPSWeaponData* WeaponData = IsValid(Weapon) ? Weapon->GetWeaponData() : nullptr;
		if (WeaponData != LocomotionAnimsSource)
		{
			LocomotionAnimsSource = WeaponData;
			LocomotionAnims = IsValid(WeaponData) ? WeaponData->GetLocomotionAnims() : FFPSLocomotionAnims();

			// Turn clips are picked every frame the feet are far enough behind, so drop unusable ones here, once.
			FFPSTurnInPlaceAnims& TurnAnims = LocomotionAnims.TurnInPlace;
			ValidateTurnClip(TurnAnims.Left90, TurnAnims);
			ValidateTurnClip(TurnAnims.Right90, TurnAnims);
			ValidateTurnClip(TurnAnims.Left180, TurnAnims);
			ValidateTurnClip(TurnAnims.Right180, TurnAnims);
		}
	}

	// After bIsFalling: the feet are traced only on the ground.
	UpdateFootIKTargets();
}

void UFPSAnimInstance::NativeThreadSafeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeThreadSafeUpdateAnimation(DeltaSeconds);

	// Worker thread: only the copies made above are read here.
	GroundSpeed = Velocity.Size2D();
	bShouldMove = GroundSpeed > MoveSpeedThreshold;

	// Standing still keeps the last direction: snapping it to 0 swung the blend space toward forward in the stopping frames.
	if (bShouldMove)
	{
		Direction = UKismetAnimationLibrary::CalculateDirection(Velocity, ActorRotation);
	}

	// Replicated view pitch arrives as 0..360; the aim offset wants -90..90.
	AimPitch = FRotator::NormalizeAxis(AimRotation.Pitch);

	// Layer graphs read only the values above. The phase machine, the turn in place and foot IK drive the body graph alone.
	if (bIsLinkedLayerInstance)
	{
		return;
	}

	UpdateLocomotionPhase(DeltaSeconds);

	// After the phase: whether the feet may stay behind depends on it.
	UpdateRootYawOffset(DeltaSeconds);
	UpdateTurnInPlace(DeltaSeconds);

	// Rotate Root Bone turns the root about the mesh origin. Moving the root by this turns it about the capsule's axis instead.
	RootYawOffsetTranslation = RootYawPivot - FRotator(0.0, RootYawOffset, 0.0).RotateVector(RootYawPivot);

	UpdateFootIK(DeltaSeconds);
}

void UFPSAnimInstance::UpdateLocomotionPhase(float DeltaSeconds)
{
	if (DeltaSeconds <= UE_KINDA_SMALL_NUMBER)
	{
		return;
	}

	// PreviousGroundSpeed keeps last update's speed until the phase is decided: Mover can brake from a jog to a halt within
	// one animation update, and the stop has to be judged by the speed the character was moving at.
	SpeedChangeRate = (GroundSpeed - PreviousGroundSpeed) / DeltaSeconds;
	PhaseElapsedTime += DeltaSeconds;

	const bool bHasMoveIntent = MoveIntent.SizeSquared2D() > UE_KINDA_SMALL_NUMBER;

	// The Falling and Sprinting states show other poses. When they end, the cycle or the idle pose takes over directly.
	if (bIsFalling || bIsSprinting)
	{
		SetLocomotionPhase(bShouldMove ? EFPSLocomotionPhase::Cycle : EFPSLocomotionPhase::Idle);
		PreviousGroundSpeed = GroundSpeed;
		return;
	}

	switch (LocomotionPhase)
	{
	case EFPSLocomotionPhase::Idle:
		if (bHasMoveIntent)
		{
			EnterStart();
		}
		else if (bShouldMove)
		{
			// Pushed without input (a moving base, a knockback): no start clip.
			SetLocomotionPhase(EFPSLocomotionPhase::Cycle);
		}
		break;

	case EFPSLocomotionPhase::Start:
		if (!bHasMoveIntent)
		{
			EnterStop();
		}
		else
		{
			UpdateStart(DeltaSeconds);
		}
		break;

	case EFPSLocomotionPhase::Cycle:
		if (!bHasMoveIntent && FMath::Max(GroundSpeed, PreviousGroundSpeed) >= StopMinSpeed)
		{
			EnterStop();
		}
		else if (!bHasMoveIntent && !bShouldMove)
		{
			SetLocomotionPhase(EFPSLocomotionPhase::Idle);
		}
		break;

	case EFPSLocomotionPhase::Stop:
		if (bHasMoveIntent && GroundSpeed < StartMaxSpeed)
		{
			EnterStart();
		}
		else if (bHasMoveIntent)
		{
			SetLocomotionPhase(EFPSLocomotionPhase::Cycle);
		}
		else
		{
			UpdateStop(DeltaSeconds);
		}
		break;
	}

	PreviousGroundSpeed = GroundSpeed;
}

void UFPSAnimInstance::EnterStart()
{
	// Velocity is still near zero here, so the move input gives the direction.
	const float IntentDirection = UKismetAnimationLibrary::CalculateDirection(MoveIntent, ActorRotation);
	const FFPSCardinalAnimSet& Starts =
		GaitSpeed >= LocomotionAnims.JogMinSpeed ? LocomotionAnims.JogStarts : LocomotionAnims.WalkStarts;
	UAnimSequence* Sequence = Starts.Get(GetCardinalDirection(IntentDirection));
	if (!HasCurve(Sequence, LocomotionAnims.DistanceCurveName))
	{
		SetLocomotionPhase(EFPSLocomotionPhase::Cycle);
		return;
	}

	StartSequence = Sequence;
	StartTime = 0.0f;
	StartDistanceTravelled = 0.0f;
	SetLocomotionPhase(EFPSLocomotionPhase::Start);
}

void UFPSAnimInstance::EnterStop()
{
	// Pick the gait the same way as the start: by the gait's speed cap, not the current speed. Mover brakes within a frame
	// or two, and a simulated proxy sees that braking smoothed over several frames, so the current speed is already low.
	const FFPSCardinalAnimSet& Stops =
		GaitSpeed >= LocomotionAnims.JogMinSpeed ? LocomotionAnims.JogStops : LocomotionAnims.WalkStops;
	UAnimSequence* Sequence = Stops.Get(GetCardinalDirection(Direction));
	if (!HasCurve(Sequence, LocomotionAnims.DistanceCurveName))
	{
		SetLocomotionPhase(EFPSLocomotionPhase::Cycle);
		return;
	}

	// Stop curves rise from minus the clip's stopping distance to 0. A shorter real stop enters the clip part way through.
	StopSequence = Sequence;
	StopTime = FindTimeAtDistance(*Sequence, LocomotionAnims.DistanceCurveName, -GetRemainingStopDistance());
	SetLocomotionPhase(EFPSLocomotionPhase::Stop);
}

void UFPSAnimInstance::UpdateStart(float DeltaSeconds)
{
	if (!IsValid(StartSequence))
	{
		SetLocomotionPhase(EFPSLocomotionPhase::Cycle);
		return;
	}

	// Advance by the distance actually covered, within the play rate clamp.
	StartDistanceTravelled += GroundSpeed * DeltaSeconds;
	const float MatchedTime = FindTimeAtDistance(*StartSequence, LocomotionAnims.DistanceCurveName, StartDistanceTravelled);
	const float MinTime = StartTime + DeltaSeconds * static_cast<float>(StartPlayRateClamp.X);
	const float MaxTime = StartTime + DeltaSeconds * static_cast<float>(StartPlayRateClamp.Y);
	StartTime = FMath::Clamp(MatchedTime, MinTime, MaxTime);

	const float Length = StartSequence->GetPlayLength();
	const bool bSettled = PhaseElapsedTime >= MinStartDuration && SpeedChangeRate <= StartSettleAcceleration;
	if (bSettled || StartTime >= Length)
	{
		SetLocomotionPhase(EFPSLocomotionPhase::Cycle);
	}
	StartTime = FMath::Min(StartTime, Length);
}

void UFPSAnimInstance::UpdateStop(float DeltaSeconds)
{
	if (!IsValid(StopSequence))
	{
		SetLocomotionPhase(EFPSLocomotionPhase::Idle);
		return;
	}

	if (bShouldMove)
	{
		// Still sliding: follow the distance left, and never run the clip backward.
		const float MatchedTime = FindTimeAtDistance(*StopSequence, LocomotionAnims.DistanceCurveName, -GetRemainingStopDistance());
		StopTime = FMath::Max(StopTime, MatchedTime);
	}
	else
	{
		// Stopped: the rest of the clip settles into the idle pose at its own speed.
		StopTime += DeltaSeconds;
	}

	const float Length = StopSequence->GetPlayLength();
	if (StopTime >= Length)
	{
		SetLocomotionPhase(EFPSLocomotionPhase::Idle);
	}
	StopTime = FMath::Min(StopTime, Length);
}

float UFPSAnimInstance::GetRemainingStopDistance() const
{
	// Use the deceleration seen over the last update once it beats the configured one, so a hard stop is not overestimated.
	const float Deceleration = FMath::Max(-SpeedChangeRate, StopFallbackDeceleration);
	return FMath::Square(GroundSpeed) / (2.0f * Deceleration);
}

void UFPSAnimInstance::SetLocomotionPhase(EFPSLocomotionPhase NewPhase)
{
	if (NewPhase != LocomotionPhase)
	{
		LocomotionPhase = NewPhase;
		PhaseElapsedTime = 0.0f;
	}

	bIsStarting = LocomotionPhase == EFPSLocomotionPhase::Start;
	bIsStopping = LocomotionPhase == EFPSLocomotionPhase::Stop;
}

bool UFPSAnimInstance::IsStandingForTurnInPlace() const
{
	// The stop clip keeps its feet planted as well, so a look around while stopping does not slide them.
	return !bIsFalling && (LocomotionPhase == EFPSLocomotionPhase::Idle || LocomotionPhase == EFPSLocomotionPhase::Stop);
}

void UFPSAnimInstance::UpdateRootYawOffset(float DeltaSeconds)
{
	// How far the capsule turned since the last update. The first update has nothing to compare with.
	const float ActorYaw = static_cast<float>(ActorRotation.Yaw);
	const float YawDelta = bHasPreviousActorYaw ? FRotator::NormalizeAxis(ActorYaw - PreviousActorYaw) : 0.0f;
	PreviousActorYaw = ActorYaw;
	bHasPreviousActorYaw = true;

	if (IsStandingForTurnInPlace())
	{
		// The feet stay where they are: turn the root back by what the capsule turned.
		RootYawOffset = FMath::Clamp(FRotator::NormalizeAxis(RootYawOffset - YawDelta), -MaxRootYawOffset, MaxRootYawOffset);
		RootYawOffsetSpringState.Reset();
		return;
	}

	// Moving or in the air: the feet follow the capsule again.
	RootYawOffset = UKismetMathLibrary::FloatSpringInterp(RootYawOffset, 0.0f, RootYawOffsetSpringState,
		RootYawOffsetBlendOutStiffness, 1.0f, DeltaSeconds);
}

void UFPSAnimInstance::UpdateTurnInPlace(float DeltaSeconds)
{
	// Turns play only from the idle pose. A start, a stop or a fall takes over, and the root springs back from there.
	if (LocomotionPhase != EFPSLocomotionPhase::Idle || bIsFalling)
	{
		EndTurnInPlace();
		return;
	}

	const FFPSTurnInPlaceAnims& TurnAnims = LocomotionAnims.TurnInPlace;

	if (bIsTurningInPlace)
	{
		if (!IsValid(TurnSequence))
		{
			EndTurnInPlace();
			return;
		}

		// The further behind the feet are, the faster they step, so a quick look around does not leave them dragging.
		const float PlayRate = static_cast<float>(FMath::GetMappedRangeValueClamped(
			FVector2D(TurnInPlaceStartAngle, MaxRootYawOffset), TurnPlayRateRange, FMath::Abs(RootYawOffset)));
		const float Length = TurnSequence->GetPlayLength();
		const float PreviousTime = TurnTime;
		TurnTime = FMath::Min(TurnTime + DeltaSeconds * PlayRate, Length);

		// The clip's root is locked; the root yaw offset does its turn. Take off what the clip turned this update, so the
		// body turns exactly as far as the feet step.
		const FName RemainingYawCurve = TurnAnims.RemainingTurnYawCurveName;
		RootYawOffset -= EvaluateCurveAt(*TurnSequence, RemainingYawCurve, TurnTime)
			- EvaluateCurveAt(*TurnSequence, RemainingYawCurve, PreviousTime);

		// Weight 0: the turn is done and the feet only settle. The settle plays out in the recovery state, where a new turn
		// can blend in over it.
		const float TurnYawWeight = EvaluateCurveAt(*TurnSequence, TurnAnims.TurnYawWeightCurveName, TurnTime);
		if (TurnYawWeight <= UE_KINDA_SMALL_NUMBER || TurnTime >= Length)
		{
			TurnRecoverySequence = TurnSequence;
			TurnRecoveryTime = TurnTime;
			bIsTurningInPlace = false;
			bIsTurnRecovering = true;
		}
	}
	else if (bIsTurnRecovering)
	{
		if (!IsValid(TurnRecoverySequence))
		{
			EndTurnInPlace();
			return;
		}

		const float Length = TurnRecoverySequence->GetPlayLength();
		TurnRecoveryTime = FMath::Min(TurnRecoveryTime + DeltaSeconds, Length);
		if (TurnRecoveryTime >= Length)
		{
			bIsTurnRecovering = false;
		}
	}

	// A new turn can start from the idle pose or over the last turn's settle.
	if (!bIsTurningInPlace && FMath::Abs(RootYawOffset) >= TurnInPlaceStartAngle)
	{
		EnterTurnInPlace();
	}
}

void UFPSAnimInstance::EnterTurnInPlace()
{
	UAnimSequence* Sequence = LocomotionAnims.TurnInPlace.Get(RootYawOffset);
	if (!IsValid(Sequence))
	{
		return;
	}

	TurnSequence = Sequence;
	TurnTime = 0.0f;
	bIsTurningInPlace = true;

	// The recovery state, if active, blends out under the new turn.
	bIsTurnRecovering = false;
}

void UFPSAnimInstance::EndTurnInPlace()
{
	bIsTurningInPlace = false;
	bIsTurnRecovering = false;
}

void UFPSAnimInstance::UpdateFootIKTargets()
{
	LeftFootTargetOffset = FVector::ZeroVector;
	RightFootTargetOffset = FVector::ZeroVector;
	LeftFootTargetRotation = FRotator::ZeroRotator;
	RightFootTargetRotation = FRotator::ZeroRotator;
	PelvisTargetOffset = FVector::ZeroVector;

	// Only the body graph applies foot IK. A dedicated server draws nothing, and in the air the feet hang free. The offsets
	// ease back to zero from the cleared targets.
	if (bIsLinkedLayerInstance || bIsFalling)
	{
		return;
	}
	if (!IsValid(OwningPawn))
	{
		return;
	}
	if (OwningPawn->IsNetMode(NM_DedicatedServer))
	{
		return;
	}

	const USkeletalMeshComponent* MeshComponent = GetSkelMeshComponent();
	if (!IsValid(MeshComponent))
	{
		return;
	}

	const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(FPSFootIK), false, OwningPawn);
	float LeftGroundHeight = 0.0f;
	float RightGroundHeight = 0.0f;
	TraceFootGround(LeftFootBone, QueryParams, LeftGroundHeight, LeftFootTargetOffset, LeftFootTargetRotation);
	TraceFootGround(RightFootBone, QueryParams, RightGroundHeight, RightFootTargetOffset, RightFootTargetRotation);

	// The pelvis drops to the lower foot's ground so both legs reach theirs. It never rises: a foot on higher ground bends its knee.
	const float PelvisDrop = FMath::Clamp(FMath::Min(LeftGroundHeight, RightGroundHeight), -MaxPelvisDrop, 0.0f);
	const FTransform& MeshTransform = MeshComponent->GetComponentTransform();
	PelvisTargetOffset = MeshTransform.InverseTransformVector(MeshTransform.GetUnitAxis(EAxis::Z) * PelvisDrop);
}

void UFPSAnimInstance::TraceFootGround(FName FootBone, const FCollisionQueryParams& QueryParams, float& OutGroundHeight,
	FVector& OutTargetOffset, FRotator& OutTargetRotation) const
{
	OutGroundHeight = 0.0f;
	OutTargetOffset = FVector::ZeroVector;
	OutTargetRotation = FRotator::ZeroRotator;

	const USkeletalMeshComponent* MeshComponent = GetSkelMeshComponent();
	if (!IsValid(MeshComponent))
	{
		return;
	}
	const UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return;
	}

	// Last frame's foot, flattened onto the plane through the mesh origin. Only where the foot stands is used, not how high,
	// so the IK applied last frame does not feed back into the trace.
	const FTransform& MeshTransform = MeshComponent->GetComponentTransform();
	const FVector MeshUp = MeshTransform.GetUnitAxis(EAxis::Z);
	const FVector FootLocation = MeshComponent->GetSocketLocation(FootBone);
	const FVector FootOnPlane = FootLocation - MeshUp * FVector::DotProduct(FootLocation - MeshTransform.GetLocation(), MeshUp);

	FHitResult Hit;
	const FVector TraceStart = FootOnPlane + MeshUp * FootTraceUpDistance;
	const FVector TraceEnd = FootOnPlane - MeshUp * FootTraceDownDistance;
	if (!World->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, FootTraceChannel, QueryParams))
	{
		return;
	}

	// IK foot bones hang off the root, not the pelvis, so the foot moves by the full ground height whatever the pelvis does.
	OutGroundHeight = static_cast<float>(FVector::DotProduct(Hit.ImpactPoint - FootOnPlane, MeshUp));
	OutTargetOffset = MeshTransform.InverseTransformVector(MeshUp * OutGroundHeight);

	// Tilt the foot onto the slope, up to MaxFootSlopeAngle.
	const FVector NormalInMesh = MeshTransform.InverseTransformVectorNoScale(Hit.ImpactNormal);
	FQuat SlopeRotation = FQuat::FindBetweenNormals(FVector::UpVector, NormalInMesh);
	const float MaxSlopeRadians = FMath::DegreesToRadians(MaxFootSlopeAngle);
	if (SlopeRotation.GetAngle() > MaxSlopeRadians)
	{
		SlopeRotation = FQuat(SlopeRotation.GetRotationAxis(), MaxSlopeRadians);
	}
	OutTargetRotation = SlopeRotation.Rotator();
}

void UFPSAnimInstance::UpdateFootIK(float DeltaSeconds)
{
	LeftFootOffset = FMath::VInterpTo(LeftFootOffset, LeftFootTargetOffset, DeltaSeconds, FootIKInterpSpeed);
	RightFootOffset = FMath::VInterpTo(RightFootOffset, RightFootTargetOffset, DeltaSeconds, FootIKInterpSpeed);
	LeftFootRotation = FMath::RInterpTo(LeftFootRotation, LeftFootTargetRotation, DeltaSeconds, FootIKInterpSpeed);
	RightFootRotation = FMath::RInterpTo(RightFootRotation, RightFootTargetRotation, DeltaSeconds, FootIKInterpSpeed);
	PelvisOffset = FMath::VInterpTo(PelvisOffset, PelvisTargetOffset, DeltaSeconds, PelvisIKInterpSpeed);
}
