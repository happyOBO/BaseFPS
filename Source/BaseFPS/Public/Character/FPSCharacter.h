// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"

#include "FPSCharacter.generated.h"

/**
 * BaseFPS character base. Movement replication comes from ACharacter / UCharacterMovementComponent.
 * Input (step 3), first-person camera and arms (step 4) and ASC init (step 5) are added in later steps.
 */
UCLASS()
class BASEFPS_API AFPSCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AFPSCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
};
