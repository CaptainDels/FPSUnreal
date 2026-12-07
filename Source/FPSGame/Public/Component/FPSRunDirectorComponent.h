#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"   // UActorComponent: base class
#include "Engine/EngineTypes.h"          // EEndPlayReason
#include "Engine/TimerHandle.h"          // FTimerHandle: by-value members
#include "Math/RandomStream.h"           // FRandomStream: by-value member
#include "Room/FPSRoomTypes.h"           // FFPSRoomInstance, FFPSRoomOffer, EFPSRoomPhase: by-value members
#include "Templates/SubclassOf.h"        // TSubclassOf
#include "FPSRunDirectorComponent.generated.h"

class AFPSRoom;
class AFPSRoomChallenge;
class AFPSRoomDoor;
class APawn;
class APlayerController;
class UFPSAugmentRewardComponent;
class UFPSFloorDefinition;
class UFPSRoomDefinition;
enum class EFPSRoomType : uint8;

/** One step of the test path (used when no Floor is set). */
USTRUCT()
struct FPSGAME_API FFPSTestRoom
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Test")
	TObjectPtr<const UFPSRoomDefinition> Room;

	/** Play its elite version (only if it's a challenge room whose definition allows it). */
	UPROPERTY(EditAnywhere, Category = "Test")
	bool bElite = false;
};

/** Server only, on the GameMode. Runs the floor:
 *  - generation: what each door of the current room leads to (Floor rules, seeded);
 *  - vote: the team walks up to a door, majority / unanimity opens it;
 *  - transitions: attaches the chosen room behind that exit, opens the door once every player has it,
 *    closes it once every living player is through, then unloads the room left behind;
 *  - room flow: Challenge → Reward → Exit. */
UCLASS(ClassGroup = (FPS), meta = (BlueprintSpawnableComponent))
class FPSGAME_API UFPSRunDirectorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSRunDirectorComponent();

	/** Server: streams Room in behind exit ExitIndex of the current room; its door opens once every player has it.
	 *  Only in the Exit phase, never during a transition. */
	void OpenExitToRoom(int32 ExitIndex, const UFPSRoomDefinition* Room, bool bElite);

	/** Server, test path (no Floor): exit 0 → next entry of TestRoomSequence (wraps around). */
	void OpenNextTestRoom();

	/** Server, debug: counts the current challenge as beaten (whatever it spawned is removed). */
	void CompleteCurrentRoom();

	/** Server, debug: drops the pending augment choices and goes to Exit. */
	void SkipRewards();

	/** Server, debug: ends the vote now on this door (Exit phase, Floor mode). */
	void ForceChooseExit(int32 ExitIndex);

	/** Server, debug: new offers on the current room's doors. */
	void RerollOffers();

	/** Server, from AFPSPlayerController::Server_ReportRoomShown: that player's machine shows room Serial. */
	void NotifyPlayerRoomShown(const APlayerController* Player, int32 Serial);

	/** The streamed room the players are in (null in the hub, before the first room). */
	AFPSRoom* GetCurrentRoomActor() const;

	bool IsTransitionPending() const { return Step != ETransitionStep::None; }

	/** Server: may this player get a pawn now? With a StartRoom: only once their machine shows the room they would
	 *  spawn in (no falling through a floor that isn't loaded yet). */
	bool CanPlayerSpawn(const APlayerController* Player) const;

	EFPSRoomPhase GetRoomPhase() const { return RoomPhase; }

	// ---------- Debug getters ----------
	const FFPSRoomInstance& GetCurrentRoom() const { return CurrentRoom; }
	AFPSRoomChallenge* GetActiveChallenge() const { return ActiveChallenge.Get(); }
	const TCHAR* GetTransitionStepName() const;
	const UFPSFloorDefinition* GetFloor() const { return Floor; }
	int32 GetFloorRoomIndex() const { return FloorRoomIndex; }
	int32 GetShopsVisited() const { return ShopsVisited; }
	int32 GetActiveSeed() const { return ActiveSeed; }
	bool IsFloorComplete() const { return bFloorComplete; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Where the run begins, streamed at the world origin; players spawn at its Target Points.
	 *  Empty = legacy hub: an AFPSRoom placed in the persistent map (never unloads). */
	UPROPERTY(EditAnywhere, Category = "Run")
	TObjectPtr<const UFPSRoomDefinition> StartRoom;

	/** The floor being played: its pools and rules decide what each door offers. Empty = the test path. */
	UPROPERTY(EditAnywhere, Category = "Run")
	TObjectPtr<const UFPSFloorDefinition> Floor;

	/** Same seed = same offers and elites (a run can be replayed). 0 = a new random seed every run. */
	UPROPERTY(EditAnywhere, Category = "Run")
	int32 RunSeed = 0;

	/** Rooms played in order when no Floor is set. */
	UPROPERTY(EditAnywhere, Category = "Run|Test", meta = (TitleProperty = "Room"))
	TArray<FFPSTestRoom> TestRoomSequence;

	/** Test path: whenever a room is done (Exit phase), open the next test room by itself after AutoAdvanceDelay. */
	UPROPERTY(EditAnywhere, Category = "Run|Test")
	bool bAutoAdvance = true;

	UPROPERTY(EditAnywhere, Category = "Run|Test", meta = (ClampMin = "0", Units = "s"))
	float AutoAdvanceDelay = 3.f;

	/** A living player this close to a door (on the room's side) votes for it. */
	UPROPERTY(EditAnywhere, Category = "Run|Vote", meta = (ClampMin = "50", Units = "cm"))
	float VoteRadius = 400.f;

	/** From the first vote: when it runs out, the most voted door opens (ties: random). */
	UPROPERTY(EditAnywhere, Category = "Run|Vote", meta = (ClampMin = "1", Units = "s"))
	float VoteDuration = 15.f;

	/** Every living player on the same door: it opens after this (time to change one's mind). */
	UPROPERTY(EditAnywhere, Category = "Run|Vote", meta = (ClampMin = "0", Units = "s"))
	float ConsensusDelay = 2.f;

	/** Spawned on every exit of the current room: a Blueprint child of AFPSRoomDoor with the meshes and animation. */
	UPROPERTY(EditAnywhere, Category = "Run|Doors")
	TSubclassOf<AFPSRoomDoor> DoorClass;

	/** A player has entered the new room once this far past the doorway (keep the room's Target Points further in). */
	UPROPERTY(EditAnywhere, Category = "Run|Doors", meta = (ClampMin = "0", Units = "cm"))
	float EnterDepth = 250.f;

	/** Length of the door's closing animation: the old room unloads (and the new room starts) after it. */
	UPROPERTY(EditAnywhere, Category = "Run|Doors", meta = (ClampMin = "0", Units = "s"))
	float DoorCloseTime = 1.f;

	/** Living players still outside after this are moved to the new room's entrance (AFK). 0 = wait forever. */
	UPROPERTY(EditAnywhere, Category = "Run|Doors", meta = (ClampMin = "0", Units = "s"))
	float StragglerTimeout = 0.f;

	/** A machine that still doesn't show the new room after this doesn't hold the door shut any longer. */
	UPROPERTY(EditAnywhere, Category = "Run|Streaming", meta = (ClampMin = "1", Units = "s"))
	float LoadTimeout = 15.f;
	
	/** ETF every player earns when a challenge room is beaten. */
	UPROPERTY(EditAnywhere, Category = "Run|Economy", meta = (ClampMin = "0"))
	float RoomClearETF = 25.f;
	
	/** Elite rooms pay RoomClearETF × this. */
	UPROPERTY(EditAnywhere, Category = "Run|Economy", meta = (ClampMin = "1"))
	float EliteRewardMultiplier = 2.f;

private:
	enum class ETransitionStep : uint8
	{
		None,              // in a room, doors closed
		Loading,           // next room streaming in everywhere
		WaitingForEntry,   // its door is open, players walking through
		Closing            // door closing, old room unloads after DoorCloseTime
	};

	// ---------- Transitions ----------
	void OnServerRoomShown(int32 Serial);
	void TryOpenTransitionDoor();
	void OpenTransitionDoor();
	void CheckPlayersEntered();
	void CompleteEntry();
	void FinishTransition();
	void MoveStragglers();
	bool HasEntered(const APawn& Pawn) const;

	// ---------- Room flow ----------
	/** The players are in for good (old room gone): roll the doors' offers, start the challenge or go to Exit. */
	void BeginCurrentRoom();
	void OnChallengeCompleted();
	void BeginReward();
	void OnRewardsFinished();
	void SetRoomPhase(EFPSRoomPhase NewPhase);
	void UnbindChallenge();
	UFPSAugmentRewardComponent* GetRewardComponent() const;

	// ---------- Floor generation ----------
	/** Rolls an offer for every exit door of the current room (Floor mode) and publishes them. */
	void GenerateOffers();
	/** One door's offer: a type under the floor rules, then a room of that type. False = nothing fits. */
	bool RollOffer(const TArray<FFPSRoomOffer>& Batch, FFPSRoomOffer& OutOffer);
	/** A room of Type, not already on another door; rooms not played on this floor first. */
	const UFPSRoomDefinition* PickRoom(EFPSRoomType Type, const TArray<FFPSRoomOffer>& Batch);
	bool HasRoomOfType(EFPSRoomType Type, const TArray<FFPSRoomOffer>& Batch) const;
	/** Doors + GameState get CurrentOffers. */
	void PublishOffers();

	// ---------- Vote ----------
	void StartVoting();
	void StopVoting();
	void CheckVotes();
	/** The offered door this pawn stands at (nearest within VoteRadius, room side), or INDEX_NONE. */
	int32 FindVotedExit(const APawn& Pawn) const;
	void ResolveVote(const TArray<int32>& Votes);

	// ---------- Helpers ----------
	void SpawnExitDoors(const AFPSRoom& Room);
	void SpawnWaitingPlayers();
	AFPSRoom* GetActiveRoom() const;
	AFPSRoom* FindRoomActor(int32 Serial) const;

	ETransitionStep Step = ETransitionStep::None;
	EFPSRoomPhase RoomPhase = EFPSRoomPhase::None;
	int32 NextSerial = 0;
	int32 TestRoomIndex = 0;
	bool bServerRoomShown = false;
	bool bStartRoomReady = false;

	/** The room the players are in (Serial INDEX_NONE = hub). */
	UPROPERTY(Transient)
	FFPSRoomInstance CurrentRoom;

	/** The room of the transition in progress (Serial INDEX_NONE = none). */
	UPROPERTY(Transient)
	FFPSRoomInstance PendingRoom;

	// ---------- Floor state ----------
	FRandomStream RunRandom;
	int32 ActiveSeed = 0;
	/** Rooms entered on this floor (start room = 0). */
	int32 FloorRoomIndex = 0;
	int32 ShopsVisited = 0;
	bool bFloorComplete = false;

	/** Rooms already played on this floor (offered again only once the pool runs dry). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<const UFPSRoomDefinition>> VisitedRooms;

	/** What each exit of the current room leads to (index = exit index). */
	UPROPERTY(Transient)
	TArray<FFPSRoomOffer> CurrentOffers;

	// ---------- Vote state (server world time; < 0 = not running) ----------
	float VoteDeadline = -1.f;
	float ConsensusTime = -1.f;

	/** Players whose machine reported the pending room visible. */
	TSet<TWeakObjectPtr<const APlayerController>> ReadyPlayers;

	/** Every room each player's machine reported visible (spawn gate). */
	TMap<TWeakObjectPtr<const APlayerController>, TSet<int32>> ShownRoomsByPlayer;

	/** The AFPSRoom placed in the persistent map (legacy hub). */
	UPROPERTY(Transient)
	TObjectPtr<AFPSRoom> HubRoom;

	/** Doors on the current room's exits (index = exit index). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<AFPSRoomDoor>> ExitDoors;

	/** The exit door being used by the transition in progress. */
	UPROPERTY(Transient)
	TObjectPtr<AFPSRoomDoor> TransitionDoor;

	/** The closed door the players came in through. */
	UPROPERTY(Transient)
	TObjectPtr<AFPSRoomDoor> EntranceDoor;

	/** The previous entrance door: removed together with the room it belonged to. */
	UPROPERTY(Transient)
	TObjectPtr<AFPSRoomDoor> DoorToRemoveWithOldRoom;

	/** The challenge running in the current room. */
	TWeakObjectPtr<AFPSRoomChallenge> ActiveChallenge;
	FDelegateHandle ChallengeCompletedHandle;
	FDelegateHandle RewardsFinishedHandle;

	FTimerHandle AutoAdvanceTimer;
	FTimerHandle LoadTimeoutTimer;
	FTimerHandle EntryCheckTimer;
	FTimerHandle StragglerTimer;
	FTimerHandle CloseTimer;
	FTimerHandle VoteCheckTimer;
	FDelegateHandle RoomShownHandle;
};
