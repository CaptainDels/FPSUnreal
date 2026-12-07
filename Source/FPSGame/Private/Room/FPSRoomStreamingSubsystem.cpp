#include "Room/FPSRoomStreamingSubsystem.h"
#include "Data/FPSRoomDefinition.h"         // UFPSRoomDefinition::Level
#include "Engine/Level.h"                   // ULevel::Actors
#include "Engine/LevelStreamingDynamic.h"   // ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr, OnLevelShown
#include "Engine/World.h"                   // UWorld
#include "Room/FPSRoom.h"                   // AFPSRoom

DEFINE_LOG_CATEGORY_STATIC(LogFPSRoomStreaming, Log, All);

void UFPSRoomStreamingSubsystem::Deinitialize()
{
	OnRoomShown.Clear();
	LoadedRooms.Reset();
	RoomInstances.Reset();   // ← R2: the world is going away, forget everything
	ShownRooms.Reset();
	Super::Deinitialize();
}

void UFPSRoomStreamingSubsystem::LoadRoom(const FFPSRoomInstance& Room)
{
	if (!Room.IsValid() || LoadedRooms.Contains(Room.Serial))
		return;   // nothing to load, or already loading (the server path and an OnRep may both ask)

	bool bSuccess = false;
	ULevelStreamingDynamic* Streaming = ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr(
		GetWorld(), Room.Definition->Level, Room.LevelTransform, bSuccess, Room.GetLevelName());
	if (!bSuccess || !Streaming)
	{
		UE_LOG(LogFPSRoomStreaming, Error, TEXT("Room %d: could not stream level '%s'."), Room.Serial, *Room.Definition->Level.ToString());
		return;
	}

	Streaming->OnLevelShown.AddDynamic(this, &UFPSRoomStreamingSubsystem::HandleLevelShown);
	LoadedRooms.Add(Room.Serial, Streaming);
	RoomInstances.Add(Room.Serial, Room);   // ← R2: remember what this room is (its AFPSRoom reads the elite flag)
}

void UFPSRoomStreamingSubsystem::UnloadRoomsBefore(int32 Serial)
{
	for (auto It = LoadedRooms.CreateIterator(); It; ++It)
	{
		if (It.Key() >= Serial)
			continue;
		if (ULevelStreamingDynamic* Streaming = It.Value())
		{
			Streaming->OnLevelShown.RemoveDynamic(this, &UFPSRoomStreamingSubsystem::HandleLevelShown);
			Streaming->SetIsRequestingUnloadAndRemoval(true);   // unloads and removes it from the world's streaming list
		}
		ShownRooms.Remove(It.Key());
		RoomInstances.Remove(It.Key());   // ← R2: same key as the entry removed on the next line
		It.RemoveCurrent();
	}
}

AFPSRoom* UFPSRoomStreamingSubsystem::FindRoomActor(int32 Serial) const
{
	const TObjectPtr<ULevelStreamingDynamic>* Streaming = LoadedRooms.Find(Serial);
	const ULevel* Level = (Streaming && *Streaming) ? (*Streaming)->GetLoadedLevel() : nullptr;
	if (!Level)
		return nullptr;

	for (const TObjectPtr<AActor>& Actor : Level->Actors)
	{
		if (AFPSRoom* Room = Cast<AFPSRoom>(Actor.Get()))
			return Room;
	}
	return nullptr;
}

const FFPSRoomInstance* UFPSRoomStreamingSubsystem::FindRoomForLevel(const ULevel* Level) const   // ← R2
{
	if (!Level)
		return nullptr;
	// Which loaded room owns this level? Then its instance (same serial key).
	for (const TPair<int32, TObjectPtr<ULevelStreamingDynamic>>& Pair : LoadedRooms)
	{
		if (Pair.Value && Pair.Value->GetLoadedLevel() == Level)
			return RoomInstances.Find(Pair.Key);
	}
	return nullptr;
}

void UFPSRoomStreamingSubsystem::HandleLevelShown()
{
	// The delegate doesn't say which level: collect every newly visible room FIRST,
	// because listeners may unload rooms (which edits LoadedRooms) while we broadcast.
	TArray<int32, TInlineAllocator<2>> NewlyShown;
	for (const TPair<int32, TObjectPtr<ULevelStreamingDynamic>>& Pair : LoadedRooms)
	{
		if (Pair.Value && Pair.Value->IsLevelVisible() && !ShownRooms.Contains(Pair.Key))
			NewlyShown.Add(Pair.Key);
	}
	for (const int32 Serial : NewlyShown)
	{
		ShownRooms.Add(Serial);
		OnRoomShown.Broadcast(Serial);
	}
}
