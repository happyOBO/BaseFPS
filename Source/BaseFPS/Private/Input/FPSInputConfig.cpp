// Copyright BaseFPS. All Rights Reserved.

#include "Input/FPSInputConfig.h"

#include "BaseFPS.h"
#include "InputAction.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSInputConfig)

const UInputAction* UFPSInputConfig::FindNativeInputActionForTag(const FGameplayTag& InputTag) const
{
	for (const FFPSInputAction& Action : NativeInputActions)
	{
		if (Action.InputTag == InputTag && IsValid(Action.InputAction))
		{
			return Action.InputAction;
		}
	}

	UE_LOG(LogBaseFPS, Warning, TEXT("%s: no native input action for tag [%s]"), *GetNameSafe(this), *InputTag.ToString());
	return nullptr;
}
