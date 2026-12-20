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
 * Start and stop clips the body AnimBP plays by distance matching. Each clip needs root motion enabled and a distance curve:
 * start clips count the distance travelled from 0 upward, stop clips count the distance left to the stop point from a
 * negative value up to 0 (the Lyra convention).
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
};
