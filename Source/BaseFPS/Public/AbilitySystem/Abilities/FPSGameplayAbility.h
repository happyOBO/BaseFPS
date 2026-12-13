// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"

#include "FPSGameplayAbility.generated.h"

/**
 * BaseFPS ability base. Adds how a held input activates the ability; AFPSCharacter reads it.
 * Abilities that do not need it (sprint) may stay direct UGameplayAbility subclasses.
 */
UCLASS(Abstract)
class BASEFPS_API UFPSGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UFPSGameplayAbility(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	bool ShouldActivateWhileInputHeld() const { return bActivateWhileInputHeld; }

protected:
	/**
	 * If true, AFPSCharacter tries to activate this ability every frame its input is held, not only on press
	 * (automatic fire). Cooldown, cost and blocking tags decide whether a try succeeds.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	bool bActivateWhileInputHeld = false;
};
