#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"   // AActor: base class
#include "FPSRoom.generated.h"

class AFPSRoomChallenge;
class AFPSRoomExit;
class UArrowComponent;
class AFPSRoomEvent;

/** Placed once in every room level, AT THE LEVEL ORIGIN with rotation 0: floor centre of the entrance doorway, +X into the room.
 *  The level is streamed in with its origin on the previous room's exit, so this is where the two rooms meet. */
UCLASS()
class FPSGAME_API AFPSRoom : public AActor
{
	GENERATED_BODY()

public:
	AFPSRoom();

	/** Respawn spot for player N (and where AFK stragglers are moved). Wraps around. No point set: this actor. */
	AActor* GetEntrancePoint(int32 PlayerIndex);

	const TArray<TObjectPtr<AFPSRoomExit>>& GetExits() const { return Exits; }
	AFPSRoomExit* GetExit(int32 ExitIndex) const { return Exits.IsValidIndex(ExitIndex) ? Exits[ExitIndex].Get() : nullptr; }

	AFPSRoomChallenge* GetChallenge() const { return Challenge; }
	
	const TArray<TObjectPtr<AFPSRoomEvent>>& GetEvents() const { return Events; }
	
	/** This instance is the elite version (every machine knows it: it comes with the streamed instance). */
	bool IsElite() const { return bElite; }

protected:
	virtual void BeginPlay() override;

	/** Target Points placed in THIS level, further into the room than the run director's EnterDepth. */
	UPROPERTY(EditInstanceOnly, Category = "FPS|Room")
	TArray<TObjectPtr<AActor>> EntrancePoints;

	/** This room's exits (AFPSRoomExit in THIS level). Their order = exit index. */
	UPROPERTY(EditInstanceOnly, Category = "FPS|Room")
	TArray<TObjectPtr<AFPSRoomExit>> Exits;

	/** The room's challenge (THIS level). Required for Combat and Platforming rooms, ignored otherwise. */
	UPROPERTY(EditInstanceOnly, Category = "FPS|Room")
	TObjectPtr<AFPSRoomChallenge> Challenge;

	/** Only exist in the elite version (extra hazards, blockers, decoration): hidden and without collision otherwise. */
	UPROPERTY(EditInstanceOnly, Category = "FPS|Room|Elite")
	TArray<TObjectPtr<AActor>> EliteOnlyActors;
	
	/** Interactables of this room (gambling machine…), placed in THIS level. Started when the room becomes current. */
	UPROPERTY(EditInstanceOnly, Category = "FPS|Room")
	TArray<TObjectPtr<AFPSRoomEvent>> Events;

private:
	void ApplyEliteState();

	bool bElite = false;

#if WITH_EDITORONLY_DATA
	/** Points into the room: the level must be built in front of it. */
	UPROPERTY()
	TObjectPtr<UArrowComponent> Arrow;
#endif
};
