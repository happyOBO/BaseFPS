// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"

/** Project collision channels. Names and default responses live in Config/DefaultEngine.ini ([/Script/Engine.CollisionProfile]). */
namespace FPSCollisionChannels
{
	/** "Weapon" trace channel, default response Block. Hitscan shots trace on it; pawn capsules and meshes block it. */
	inline constexpr ECollisionChannel Weapon = ECC_GameTraceChannel1;
}
