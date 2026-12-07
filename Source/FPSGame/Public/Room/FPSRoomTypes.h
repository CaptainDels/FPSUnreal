#pragma once

#include "CoreMinimal.h"
#include "FPSRoomTypes.generated.h"

class UFPSRoomDefinition;

/** Where the current room is in its flow (replicated on the GameState). */
UENUM(BlueprintType)
enum class EFPSRoomPhase : uint8
{
	None,        // hub, or between two rooms (transition in progress)
	Challenge,   // the room's challenge is running: the exits stay shut
	Reward,      // challenge beaten: augment choice (R3)
	Exit         // room done: the next room can be chosen
};

/** One streamed room: what, where, and its serial. The serial is also its level instance name on every machine. */
USTRUCT()
struct FPSGAME_API FFPSRoomInstance
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<const UFPSRoomDefinition> Definition;

	/** Where the level's origin goes: the transform of the exit it is attached to (location + yaw). */
	UPROPERTY()
	FTransform LevelTransform = FTransform::Identity;

	/** 0, 1, 2… for the whole run. INDEX_NONE = no room. */
	UPROPERTY()
	int32 Serial = INDEX_NONE;

	/** Elite version: tougher challenge (bigger budget, elite effects, the level's elite-only actors), better rewards. */
	UPROPERTY()
	bool bElite = false;

	bool IsValid() const { return Definition != nullptr && Serial != INDEX_NONE; }

	/** Identical on server and clients: that is what lets the actors placed in the room replicate. */
	FString GetLevelName() const { return FString::Printf(TEXT("FPSRoom_%d"), Serial); }
};

/** What a door leads to (rolled by the floor generator, shown on the door, voted on). */
USTRUCT(BlueprintType)
struct FPSGAME_API FFPSRoomOffer
{
	GENERATED_BODY()

	/** Null = this door leads nowhere this time (nothing left to offer). */
	UPROPERTY(BlueprintReadOnly, Category = "Room")
	TObjectPtr<const UFPSRoomDefinition> Room;

	UPROPERTY(BlueprintReadOnly, Category = "Room")
	bool bElite = false;

	bool IsValid() const { return Room != nullptr; }
};

