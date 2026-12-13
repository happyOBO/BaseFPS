// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"

#include "FPSPlayerController.generated.h"

class UInputMappingContext;

/**
 * BaseFPS player controller. Exists on the server and the owning client only.
 * Registers the default input mapping context for the local player.
 */
UCLASS()
class BASEFPS_API AFPSPlayerController : public APlayerController
{
	GENERATED_BODY()

protected:
	virtual void SetupInputComponent() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

protected:
	/** Added to the local player's Enhanced Input subsystem. Assigned in BP_FPSPlayerController. */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext = nullptr;
};
