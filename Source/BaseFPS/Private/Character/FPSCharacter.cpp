// Copyright BaseFPS. All Rights Reserved.

#include "Character/FPSCharacter.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSCharacter)

AFPSCharacter::AFPSCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Movement ticks on UCharacterMovementComponent; the actor itself has nothing to tick.
	PrimaryActorTick.bCanEverTick = false;
}
