// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

#include "FPSCharacterTypes.generated.h"

class UAnimSequence;

/** Movement direction relative to where the character faces, in four 90-degree quadrants. Picks start and stop clips. */
UENUM(BlueprintType)
enum class EFPSCardinalDirection : uint8
{
	Forward,
	Backward,
	Left,
	Right
};

/** One clip per cardinal direction. */
USTRUCT(BlueprintType)
struct BASEFPS_API FFPSCardinalAnimSet
{
	GENERATED_BODY()

	/** The clip for Direction. Null when none is set. */
	UAnimSequence* Get(EFPSCardinalDirection Direction) const;

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> Forward = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> Backward = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> Left = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> Right = nullptr;
};

/**
 * Turn in place clips the body AnimBP plays while the character stands and its feet fall behind the capsule's facing.
 * Each clip needs its root locked, since the root yaw offset does the actual turning, and two float curves (the Lyra
 * convention): a weight that is 1 while the clip turns, and the yaw the clip still has to turn, falling to 0.
 */
USTRUCT(BlueprintType)
struct BASEFPS_API FFPSTurnInPlaceAnims
{
	GENERATED_BODY()

	/**
	 * The clip that turns the feet back toward the capsule's facing. RootYawOffset is the feet's yaw relative to the capsule:
	 * negative when the capsule turned right of them. Falls back to the 90-degree clip without a 180-degree one. Null when
	 * none is set.
	 */
	UAnimSequence* Get(float RootYawOffset) const;

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> Left90 = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> Right90 = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> Left180 = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> Right180 = nullptr;

	/** From this root yaw offset on, the 180-degree clips play. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation", meta = (ClampMin = "0.0", ClampMax = "180.0", Units = "Degrees"))
	float Turn180MinAngle = 130.0f;

	/** Float curve that is 1 while a clip turns and 0 once it only settles. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	FName TurnYawWeightCurveName = TEXT("TurnYawWeight");

	/** Float curve holding the yaw a clip still has to turn, falling to 0. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	FName RemainingTurnYawCurveName = TEXT("RemainingTurnYaw");
};

/**
 * Start, stop and turn in place clips the body AnimBP plays. Start and stop clips are distance matched: each needs root motion
 * enabled and a distance curve. Start clips count the distance travelled from 0 upward, stop clips count the distance left to
 * the stop point from a negative value up to 0 (the Lyra convention).
 */
USTRUCT(BlueprintType)
struct BASEFPS_API FFPSLocomotionAnims
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	FFPSCardinalAnimSet WalkStarts;

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	FFPSCardinalAnimSet JogStarts;

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	FFPSCardinalAnimSet WalkStops;

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	FFPSCardinalAnimSet JogStops;

	/** From this speed on, the jog clips play instead of the walk clips. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation", meta = (ClampMin = "0.0", Units = "CentimetersPerSecond"))
	float JogMinSpeed = 400.0f;

	/** Float curve holding the root's travelled distance in every start and stop clip. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	FName DistanceCurveName = TEXT("Distance");

	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	FFPSTurnInPlaceAnims TurnInPlace;
};
