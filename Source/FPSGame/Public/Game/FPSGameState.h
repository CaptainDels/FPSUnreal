#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"   // AGameStateBase: base class
#include "Engine/TimerHandle.h"            // FTimerHandle: by-value member
#include "Room/FPSRoomTypes.h"             // FFPSRoomInstance, EFPSRoomPhase: replicated by-value members
#include "FPSGameState.generated.h"

class FLifetimeProperty;
class UFPSRoomStreamingSubsystem;

DECLARE_MULTICAST_DELEGATE_OneParam(FFPSOnRoomPhaseChanged, EFPSRoomPhase /*NewPhase*/);

/** Replicated run state every machine needs: which room to stream in, which room the players are in, its phase. */
UCLASS()
class FPSGAME_API AFPSGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** The room being entered or played (streamed in on every machine). */
	const FFPSRoomInstance& GetCurrentRoom() const { return CurrentRoom; }

	/** Room the players were moved into; older rooms unload. INDEX_NONE = still in the hub. */
	int32 GetPlayersRoomSerial() const { return PlayersRoomSerial; }

	EFPSRoomPhase GetRoomPhase() const { return RoomPhase; }

	/** Server: streams this room in everywhere. */
	void SetCurrentRoom(const FFPSRoomInstance& Room);

	/** Server: the players are now in this room; everything older unloads everywhere. */
	void SetPlayersRoomSerial(int32 Serial);

	/** Server: the run director's room flow. */
	void SetRoomPhase(EFPSRoomPhase NewPhase);
	
	/** The current room's offers, by exit index (invalid = that door leads nowhere). */
	const TArray<FFPSRoomOffer>& GetRoomOffers() const { return RoomOffers; }

	/** Votes per exit index (living players standing at that door). */
	const TArray<int32>& GetExitVotes() const { return ExitVotes; }

	/** Server world time (GetServerWorldTimeSeconds) when the majority wins; < 0 = no vote running. */
	float GetVoteDeadline() const { return VoteDeadline; }

	/** Server world time when the unanimous door opens; < 0 = not unanimous. */
	float GetConsensusTime() const { return ConsensusTime; }

	/** Server. */
	void SetRoomOffers(const TArray<FFPSRoomOffer>& Offers);

	/** Server. */
	void SetVoteState(const TArray<int32>& Votes, float InVoteDeadline, float InConsensusTime);


	/** Every machine (server when set, clients on replication): for HUD / door visuals. */
	FFPSOnRoomPhaseChanged OnRoomPhaseChanged;

protected:
	/** Delay before unloading the old room once the players are in the new one. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Rooms", meta = (ClampMin = "0", Units = "s"))
	float OldRoomUnloadDelay = 1.f;

private:
	UFUNCTION()
	void OnRep_CurrentRoom();

	UFUNCTION()
	void OnRep_PlayersRoomSerial();

	UFUNCTION()
	void OnRep_RoomPhase();

	UFPSRoomStreamingSubsystem* GetRoomStreaming() const;

	UPROPERTY(ReplicatedUsing = OnRep_CurrentRoom)
	FFPSRoomInstance CurrentRoom;

	UPROPERTY(ReplicatedUsing = OnRep_PlayersRoomSerial)
	int32 PlayersRoomSerial = INDEX_NONE;

	UPROPERTY(ReplicatedUsing = OnRep_RoomPhase)
	EFPSRoomPhase RoomPhase = EFPSRoomPhase::None;

	FTimerHandle UnloadTimer;
	
	UPROPERTY(Replicated)
	TArray<FFPSRoomOffer> RoomOffers;

	UPROPERTY(Replicated)
	TArray<int32> ExitVotes;

	UPROPERTY(Replicated)
	float VoteDeadline = -1.f;

	UPROPERTY(Replicated)
	float ConsensusTime = -1.f;

};
