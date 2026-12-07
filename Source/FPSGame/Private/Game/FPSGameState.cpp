#include "Game/FPSGameState.h"
#include "Engine/World.h"                     // UWorld::GetSubsystem
#include "Net/UnrealNetwork.h"                // DOREPLIFETIME
#include "Room/FPSRoomStreamingSubsystem.h"   // LoadRoom, UnloadRoomsBefore
#include "TimerManager.h"                     // FTimerManager, FTimerDelegate

void AFPSGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPSGameState, CurrentRoom);
	DOREPLIFETIME(AFPSGameState, PlayersRoomSerial);
	DOREPLIFETIME(AFPSGameState, RoomPhase);
	DOREPLIFETIME(AFPSGameState, RoomOffers);
	DOREPLIFETIME(AFPSGameState, ExitVotes);
	DOREPLIFETIME(AFPSGameState, VoteDeadline);
	DOREPLIFETIME(AFPSGameState, ConsensusTime);

}

void AFPSGameState::SetCurrentRoom(const FFPSRoomInstance& Room)
{
	if (!HasAuthority())
		return;
	CurrentRoom = Room;
	OnRep_CurrentRoom();   // the server streams it too (OnReps only run on clients)
}

void AFPSGameState::SetPlayersRoomSerial(int32 Serial)
{
	if (!HasAuthority())
		return;
	PlayersRoomSerial = Serial;
	OnRep_PlayersRoomSerial();
}

void AFPSGameState::SetRoomPhase(EFPSRoomPhase NewPhase)
{
	if (!HasAuthority() || RoomPhase == NewPhase)
		return;
	RoomPhase = NewPhase;
	OnRep_RoomPhase();
}

void AFPSGameState::OnRep_CurrentRoom()
{
	if (UFPSRoomStreamingSubsystem* RoomStreaming = GetRoomStreaming())
		RoomStreaming->LoadRoom(CurrentRoom);
}

void AFPSGameState::OnRep_PlayersRoomSerial()
{
	if (PlayersRoomSerial == INDEX_NONE)
		return;

	const int32 KeepFromSerial = PlayersRoomSerial;
	const FTimerDelegate UnloadOldRooms = FTimerDelegate::CreateWeakLambda(this, [this, KeepFromSerial]()
	{
		if (UFPSRoomStreamingSubsystem* RoomStreaming = GetRoomStreaming())
			RoomStreaming->UnloadRoomsBefore(KeepFromSerial);
	});
	GetWorldTimerManager().SetTimer(UnloadTimer, UnloadOldRooms, FMath::Max(OldRoomUnloadDelay, 0.01f), false);
}

void AFPSGameState::OnRep_RoomPhase()
{
	OnRoomPhaseChanged.Broadcast(RoomPhase);
}

UFPSRoomStreamingSubsystem* AFPSGameState::GetRoomStreaming() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetSubsystem<UFPSRoomStreamingSubsystem>() : nullptr;
}

void AFPSGameState::SetRoomOffers(const TArray<FFPSRoomOffer>& Offers)
{
	if (HasAuthority())
		RoomOffers = Offers;
}

void AFPSGameState::SetVoteState(const TArray<int32>& Votes, float InVoteDeadline, float InConsensusTime)
{
	if (!HasAuthority())
		return;
	// Only write what changed: the check runs 4× per second, the values rarely move.
	if (ExitVotes != Votes)
		ExitVotes = Votes;
	VoteDeadline = InVoteDeadline;
	ConsensusTime = InConsensusTime;
}
