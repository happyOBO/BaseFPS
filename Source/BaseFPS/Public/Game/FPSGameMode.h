// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"

#include "FPSGameMode.generated.h"

/**
 * Server-only rules object. Assigns the BaseFPS controller, player state and pawn classes.
 * Asset references (the pawn Blueprint) are set in BP_FPSGameMode.
 */
UCLASS()
class BASEFPS_API AFPSGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFPSGameMode(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
};
