#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"   // ECollisionChannel

/** Custom channels and presets from Project Settings → Collision. Keep in sync with DefaultEngine.ini. */
namespace FPSCollision
{
	/** Trace channel "Weapon" (default Block): hitscan bullets, line-of-sight for attacks. */
	inline constexpr ECollisionChannel Weapon = ECC_GameTraceChannel1;

	/** Object channel "Projectile" (default Block): the object type of every AFPSProjectile. */
	inline constexpr ECollisionChannel Projectile = ECC_GameTraceChannel2;

	/** Preset "Projectile": object type Projectile, blocks the world and pawns, ignores other projectiles,
	 *  Weapon traces, Visibility and Camera. */
	inline const FName ProjectileProfile(TEXT("Projectile"));
}
