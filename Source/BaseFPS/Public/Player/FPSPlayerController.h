// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"

#include "FPSPlayerController.generated.h"

/**
 * BaseFPS player controller. Exists on the server and the owning client only.
 * Input mapping setup arrives in roadmap step 3.
 */
UCLASS()
class BASEFPS_API AFPSPlayerController : public APlayerController
{
	GENERATED_BODY()
};
