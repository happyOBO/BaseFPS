// Copyright BaseFPS. All Rights Reserved.

#include "FPSGameplayTags.h"

namespace FPSGameplayTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Move, "Input.Move", "Move input (Axis2D). Bound natively by AFPSCharacter.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Look, "Input.Look", "Look input (Axis2D). Bound natively by AFPSCharacter.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Jump, "Input.Jump", "Jump input. Bound natively by AFPSCharacter.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Sprint, "Input.Sprint", "Sprint input. Presses and releases abilities granted with this input tag.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Fire, "Input.Fire", "Fire input. Presses abilities granted with this tag, and re-activates those that ask for it while held.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Reload, "Input.Reload", "Reload input. Presses abilities granted with this input tag.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Walk, "Input.Walk", "Walk toggle input. Bound natively by AFPSCharacter.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Crouch, "Input.Crouch", "Crouch toggle input. Bound natively by AFPSCharacter.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_CrouchHold, "Input.CrouchHold", "Crouch while held. Bound natively by AFPSCharacter.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Aim, "Input.Aim",
		"Aim input. Activates abilities granted with this tag while held and releases them on key up.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Sprinting, "State.Sprinting", "Owned while the sprint ability is active. Stamina regeneration is off while it is present.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Reloading, "State.Reloading", "Owned while a weapon reload ability is active. Blocks weapon fire.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Aiming, "State.Aiming",
		"Owned while the aim ability is active. Slows ground movement, narrows the local camera's field of view and blocks sprint.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Weapon_Fire, "Cooldown.Weapon.Fire", "Granted by GE_Cooldown_WeaponFire for the weapon's fire interval. Fire cannot activate while it is present.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Damage, "Data.Damage", "SetByCaller magnitude: damage of one weapon hit (GE_Damage).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Cooldown, "Data.Cooldown", "SetByCaller magnitude: cooldown duration in seconds (GE_Cooldown_WeaponFire).");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Weapon_MagazineInserted, "Event.Weapon.MagazineInserted",
		"Sent by the reload montage's notify when the new magazine goes in. The server's reload ability moves rounds on it.");
}
