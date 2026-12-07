#pragma once

#include "CoreMinimal.h"
#include "Interfaces/OnlineSessionInterface.h"   // IOnlineSessionPtr, EOnJoinSessionCompleteResult
#include "Subsystems/GameInstanceSubsystem.h"    // UGameInstanceSubsystem: base class
#include "UObject/SoftObjectPtr.h"               // TSoftObjectPtr
#include "Online/CoreOnlineFwd.h"
#include "FPSSessionSubsystem.generated.h"

class FOnlineSessionSearch;
class FOnlineSessionSearchResult;
class UWorld;
class FSubsystemCollectionBase;



/** One party found on the network, as shown in the Join list. */
struct FFPSPartyInfo
{
	FString HostName;
	int32 OpenSlots = 0;
	int32 MaxPlayers = 0;
	int32 PingMs = 0;
};

/** Create / find / join a party session, and accept Steam invites. Lives on the GameInstance, so it survives
 *  every level change. Uses the default online subsystem: Steam in a standalone game, Null (LAN) in PIE. */

UCLASS()
class FPSGAME_API UFPSSessionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;


	/** Host: creates the session, then opens LobbyLevel as a listen server. */
	void CreateParty(const TSoftObjectPtr<UWorld>& LobbyLevel, int32 MaxPlayers);

	/** Starts a search; results via GetFoundParties when IsBusy() turns false. */
	void FindParties();

	/** Joins a result of the last search, then travels to its host. */
	void JoinParty(int32 PartyIndex);

	bool IsBusy() const { return bBusy; }
	const FString& GetStatus() const { return Status; }
	void GetFoundParties(TArray<FFPSPartyInfo>& OutParties) const;

private:
	IOnlineSessionPtr GetSessionInterface() const;
	bool IsLanSubsystem() const;

	/** Runs Next once we're out of any previous session (destroys it first if needed). */
	void RunAfterLeavingSession(TFunction<void()> Next);
	void StartCreateSession();
	void StartJoinSession(const FOnlineSessionSearchResult& Party);
	/** Leaves any current session, then joins Party and travels to its host. Shared by the Join list and invites. */
	void BeginJoin(const FOnlineSessionSearchResult& Party);
	/** Steam: a friend's invite (or "Join game") was accepted, in game or by launching the game with +connect_lobby. */
	void OnSessionUserInviteAccepted(const bool bWasSuccessful, const int32 ControllerId, FUniqueNetIdPtr UserId,
		const FOnlineSessionSearchResult& InviteResult);
	void Finish(const FString& Message);

	void OnDestroySessionComplete(FName SessionName, bool bWasSuccessful);
	void OnCreateSessionComplete(FName SessionName, bool bWasSuccessful);
	void OnFindSessionsComplete(bool bWasSuccessful);
	void OnJoinSessionComplete(FName SessionName, EOnJoinSessionCompleteResult::Type Result);

	TSharedPtr<FOnlineSessionSearch> SessionSearch;
	TFunction<void()> AfterDestroy;
	FString PendingLobbyPath;
	int32 PendingMaxPlayers = 4;

	FDelegateHandle DestroyHandle;
	FDelegateHandle CreateHandle;
	FDelegateHandle FindHandle;
	FDelegateHandle JoinHandle;
	FDelegateHandle InviteAcceptedHandle;


	bool bBusy = false;
	FString Status;
};
