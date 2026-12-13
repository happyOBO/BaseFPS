// Copyright BaseFPS. All Rights Reserved.

#include "Player/FPSPlayerController.h"

#include "BaseFPS.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSPlayerController)

void AFPSPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// Mapping contexts belong to a local player; the server copy of a remote client's controller has none.
	if (!IsLocalPlayerController())
	{
		return;
	}

	if (!IsValid(DefaultMappingContext))
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: DefaultMappingContext is not set"), *GetNameSafe(this));
		return;
	}

	UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	if (!IsValid(InputSubsystem))
	{
		return;
	}

	InputSubsystem->AddMappingContext(DefaultMappingContext, 0);
}

void AFPSPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(DefaultMappingContext))
	{
		UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
		if (IsValid(InputSubsystem))
		{
			InputSubsystem->RemoveMappingContext(DefaultMappingContext);
		}
	}

	Super::EndPlay(EndPlayReason);
}
