#pragma once

#include "CoreMinimal.h"

class APawn;

/** Small server helpers shared by the run director and the room challenges. */
namespace FPSRoom
{
	/** Has a pawn and no Status.Dead (read from its ASC: works for any pawn class). */
	FPSGAME_API bool IsLivingPawn(const APawn* Pawn);

	/** Server: moves a player's pawn (no momentum kept) and turns its view to Yaw. */
	FPSGAME_API void TeleportPlayerPawn(APawn& Pawn, const FVector& Location, float Yaw);
}
