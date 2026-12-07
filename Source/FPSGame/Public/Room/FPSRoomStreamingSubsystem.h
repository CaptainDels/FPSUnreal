#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"   // UWorldSubsystem: base class
#include "Room/FPSRoomTypes.h"           // FFPSRoomInstance
#include "FPSRoomStreamingSubsystem.generated.h"

class AFPSRoom;
class ULevel;
class ULevelStreamingDynamic;

DECLARE_MULTICAST_DELEGATE_OneParam(FFPSOnRoomShown, int32 /*Serial*/);

/** Streams room levels in and out, on the server AND on every client (each machine loads the same instance names).
 *  Driven by AFPSGameState's replicated room state: it never decides anything by itself. */
UCLASS()
class FPSGAME_API UFPSRoomStreamingSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override
	{
		return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
	}
	virtual void Deinitialize() override;

	/** Starts streaming the room's level instance. Asking twice for the same serial does nothing. */
	void LoadRoom(const FFPSRoomInstance& Room);

	/** Unloads every room instance older than Serial. */
	void UnloadRoomsBefore(int32 Serial);

	/** The room's level is loaded AND visible on this machine (its collision exists). */
	bool IsRoomShown(int32 Serial) const { return ShownRooms.Contains(Serial); }

	/** The AFPSRoom placed in that room's level (null if not loaded yet or the level designer forgot it). */
	AFPSRoom* FindRoomActor(int32 Serial) const;

	/** The streamed room instance whose level this is (null for the persistent map's own actors). */   // ← R2
	const FFPSRoomInstance* FindRoomForLevel(const ULevel* Level) const;

	/** A room became visible on this machine. */
	FFPSOnRoomShown OnRoomShown;
	
	/** Debug: every room loaded (or loading) on this machine, by serial. */
	const TMap<int32, FFPSRoomInstance>& GetLoadedRoomInstances() const { return RoomInstances; }


private:
	/** ULevelStreaming::OnLevelShown (dynamic, no parameter: we find which room it was). */
	UFUNCTION()
	void HandleLevelShown();

	/** The streaming object of each loaded room, by serial. */
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<ULevelStreamingDynamic>> LoadedRooms;

	/** What each loaded room is (definition, elite flag…), by serial. Same keys as LoadedRooms. */   // ← R2
	UPROPERTY(Transient)
	TMap<int32, FFPSRoomInstance> RoomInstances;

	TSet<int32> ShownRooms;
};
