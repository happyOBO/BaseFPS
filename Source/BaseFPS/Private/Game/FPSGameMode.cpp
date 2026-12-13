// Copyright BaseFPS. All Rights Reserved.

#include "Game/FPSGameMode.h"

#include "Character/FPSCharacter.h"
#include "Player/FPSPlayerController.h"
#include "Player/FPSPlayerState.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSGameMode)

AFPSGameMode::AFPSGameMode(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PlayerControllerClass = AFPSPlayerController::StaticClass();
	PlayerStateClass = AFPSPlayerState::StaticClass();
	DefaultPawnClass = AFPSCharacter::StaticClass();
}
