// Copyright BaseFPS. All Rights Reserved.

#include "Character/FPSCharacterTypes.h"

#include "Animation/AnimSequence.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSCharacterTypes)

UAnimSequence* FFPSCardinalAnimSet::Get(EFPSCardinalDirection Direction) const
{
	switch (Direction)
	{
	case EFPSCardinalDirection::Forward:
		return Forward;
	case EFPSCardinalDirection::Backward:
		return Backward;
	case EFPSCardinalDirection::Left:
		return Left;
	case EFPSCardinalDirection::Right:
		return Right;
	}

	return nullptr;
}

UAnimSequence* FFPSTurnInPlaceAnims::Get(float RootYawOffset) const
{
	const bool bUse180 = FMath::Abs(RootYawOffset) >= Turn180MinAngle;

	// The capsule turned right of the feet: the feet turn right to catch up.
	if (RootYawOffset < 0.0f)
	{
		return (bUse180 && IsValid(Right180)) ? Right180 : Right90;
	}
	return (bUse180 && IsValid(Left180)) ? Left180 : Left90;
}
