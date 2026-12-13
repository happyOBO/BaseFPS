// Copyright BaseFPS. All Rights Reserved.

#include "FPSGameplayTags.h"

namespace FPSGameplayTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Move, "Input.Move", "Move input (Axis2D). Bound natively by AFPSCharacter.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Look, "Input.Look", "Look input (Axis2D). Bound natively by AFPSCharacter.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Jump, "Input.Jump", "Jump input. Bound natively by AFPSCharacter.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Sprint, "Input.Sprint", "Sprint input. Presses and releases abilities granted with this input tag.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Sprinting, "State.Sprinting", "Owned while the sprint ability is active. Stamina regeneration is off while it is present.");
}
