// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"

#include "FPSPlayerState.generated.h"

/**
 * BaseFPS player state. Replicated to every client and survives pawn respawn,
 * so it will own the player's AbilitySystemComponent (roadmap step 5).
 */
UCLASS()
class BASEFPS_API AFPSPlayerState : public APlayerState
{
	GENERATED_BODY()
};
