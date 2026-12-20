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
