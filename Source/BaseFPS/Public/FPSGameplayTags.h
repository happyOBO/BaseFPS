// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

/**
 * Native gameplay tags. Registered with the tag manager when the module loads, so assets can pick them
 * without an ini entry and code gets a compile error on a typo.
 */
namespace FPSGameplayTags
{
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Move);
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Look);
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Jump);
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Sprint);
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Fire);
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Reload);
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Walk);
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Crouch);
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_CrouchHold);
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Aim);

	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Sprinting);
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Reloading);
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Aiming);

	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cooldown_Weapon_Fire);

	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Damage);
	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Cooldown);

	BASEFPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Weapon_MagazineInserted);
}
