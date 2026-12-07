#include "Online/FPSSessionSubsystem.h"
#include "Online/OnlineSessionNames.h"  
#include "Engine/EngineBaseTypes.h"           // TRAVEL_Absolute
#include "Engine/GameInstance.h"              // UGameInstance::GetFirstLocalPlayerController
#include "Engine/World.h"                     // UWorld
#include "GameFramework/PlayerController.h"   // APlayerController::ClientTravel
#include "Kismet/GameplayStatics.h"           // UGameplayStatics::OpenLevel
#include "OnlineSessionSettings.h"            // FOnlineSessionSettings, FOnlineSessionSearch(Result)
#include "OnlineSubsystem.h"                  // IOnlineSubsystem
#include "OnlineSubsystemNames.h"             // NULL_SUBSYSTEM

#include "OnlineSubsystemUtils.h"        


namespace
{
	/** Tag on every party we create, so a search (on the shared test App ID 480) only lists ours. */
	const FName PartyTagKey(TEXT("FPSGAME_PARTY"));
	const FString PartyTagValue(TEXT("RoguelikeParty_v1"));   // change the suffix when builds become incompatible
}

void UFPSSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// Bound for the whole game: invites can arrive at any moment, and an invite that launched the game
	// (+connect_lobby) waits inside the Steam plugin until this delegate is bound.
	if (IOnlineSessionPtr Sessions = GetSessionInterface())
	{
		InviteAcceptedHandle = Sessions->AddOnSessionUserInviteAcceptedDelegate_Handle(
			FOnSessionUserInviteAcceptedDelegate::CreateUObject(this, &UFPSSessionSubsystem::OnSessionUserInviteAccepted));
	}
}

void UFPSSessionSubsystem::Deinitialize()
{
	if (IOnlineSessionPtr Sessions = GetSessionInterface())
	{
		Sessions->ClearOnDestroySessionCompleteDelegate_Handle(DestroyHandle);
		Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateHandle);
		Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindHandle);
		Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle);
		Sessions->ClearOnSessionUserInviteAcceptedDelegate_Handle(InviteAcceptedHandle);
	}
	Super::Deinitialize();
}

IOnlineSessionPtr UFPSSessionSubsystem::GetSessionInterface() const
{
	// Per-world lookup: each PIE instance gets its own online subsystem.
	const UGameInstance* GameInstance = GetGameInstance();
	const IOnlineSubsystem* OnlineSubsystem = GameInstance ? Online::GetSubsystem(GameInstance->GetWorld()) : nullptr;
	return OnlineSubsystem ? OnlineSubsystem->GetSessionInterface() : nullptr;
}

bool UFPSSessionSubsystem::IsLanSubsystem() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	const IOnlineSubsystem* OnlineSubsystem = GameInstance ? Online::GetSubsystem(GameInstance->GetWorld()) : nullptr;
	return !OnlineSubsystem || OnlineSubsystem->GetSubsystemName() == NULL_SUBSYSTEM;
}

void UFPSSessionSubsystem::Finish(const FString& Message)
{
	bBusy = false;
	Status = Message;
}

void UFPSSessionSubsystem::RunAfterLeavingSession(TFunction<void()> Next)
{
	IOnlineSessionPtr Sessions = GetSessionInterface();
	if (!Sessions || !Sessions->GetNamedSession(NAME_GameSession))
	{
		Next();
		return;
	}

	AfterDestroy = MoveTemp(Next);
	DestroyHandle = Sessions->AddOnDestroySessionCompleteDelegate_Handle(
		FOnDestroySessionCompleteDelegate::CreateUObject(this, &UFPSSessionSubsystem::OnDestroySessionComplete));

	// Some subsystems answer inside DestroySession; if it refused without answering, continue ourselves.
	if (!Sessions->DestroySession(NAME_GameSession) && AfterDestroy)
		OnDestroySessionComplete(NAME_GameSession, false);
}

void UFPSSessionSubsystem::OnDestroySessionComplete(FName SessionName, bool bWasSuccessful)
{
	if (IOnlineSessionPtr Sessions = GetSessionInterface())
		Sessions->ClearOnDestroySessionCompleteDelegate_Handle(DestroyHandle);

	// Even a failed destroy leaves us without a usable session: carry on.
	TFunction<void()> Next = MoveTemp(AfterDestroy);
	AfterDestroy = nullptr;
	if (Next)
		Next();
}

// ---------- Create ----------

void UFPSSessionSubsystem::CreateParty(const TSoftObjectPtr<UWorld>& LobbyLevel, int32 MaxPlayers)
{
	if (bBusy)
		return;
	if (LobbyLevel.IsNull())
	{
		Status = TEXT("No Lobby Level set on the menu controller.");
		return;
	}

	PendingLobbyPath = LobbyLevel.GetLongPackageName();
	PendingMaxPlayers = FMath::Max(MaxPlayers, 1);
	bBusy = true;
	Status = TEXT("Creating party...");
	RunAfterLeavingSession([this]() { StartCreateSession(); });
}

void UFPSSessionSubsystem::StartCreateSession()
{
	IOnlineSessionPtr Sessions = GetSessionInterface();
	if (!Sessions)
	{
		Finish(TEXT("No online subsystem."));
		return;
	}

	FOnlineSessionSettings Settings;
	Settings.NumPublicConnections = PendingMaxPlayers;
	Settings.bShouldAdvertise = true;
	Settings.bAllowJoinInProgress = true;   // friends can still join while the host picks a class
	Settings.bIsLANMatch = IsLanSubsystem();
	Settings.bUsesPresence = true;           // what Steam/EOS will need; ignored by Null LAN
	Settings.bAllowJoinViaPresence = true;
	Settings.bUseLobbiesIfAvailable = true;
	
	// Advertised in the lobby data so searches can filter on it.
	Settings.Set(PartyTagKey, PartyTagValue, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);

	CreateHandle = Sessions->AddOnCreateSessionCompleteDelegate_Handle(
		FOnCreateSessionCompleteDelegate::CreateUObject(this, &UFPSSessionSubsystem::OnCreateSessionComplete));
	if (!Sessions->CreateSession(0, NAME_GameSession, Settings))
	{
		Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateHandle);
		Finish(TEXT("Could not create the party."));
	}
}

void UFPSSessionSubsystem::OnCreateSessionComplete(FName SessionName, bool bWasSuccessful)
{
	if (IOnlineSessionPtr Sessions = GetSessionInterface())
		Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateHandle);

	if (!bWasSuccessful)
	{
		Finish(TEXT("Could not create the party."));
		return;
	}

	Finish(TEXT("Party created, opening the lobby..."));
	// "listen": this machine becomes the server the others connect to.
	UGameplayStatics::OpenLevel(GetGameInstance(), FName(*PendingLobbyPath), /*bAbsolute=*/true, TEXT("listen"));
}

// ---------- Find ----------

void UFPSSessionSubsystem::FindParties()
{
	IOnlineSessionPtr Sessions = GetSessionInterface();
	if (bBusy || !Sessions)
		return;

	bBusy = true;
	Status = TEXT("Searching for parties...");

	SessionSearch = MakeShared<FOnlineSessionSearch>();
	SessionSearch->bIsLanQuery = IsLanSubsystem();
	SessionSearch->MaxSearchResults = SessionSearch->bIsLanQuery ? 50 : 10000;   // App 480 is crowded: fetch many, keep ours
	SessionSearch->QuerySettings.Set(SEARCH_LOBBIES, true, EOnlineComparisonOp::Equals);
	SessionSearch->QuerySettings.Set(PartyTagKey, PartyTagValue, EOnlineComparisonOp::Equals);

	FindHandle = Sessions->AddOnFindSessionsCompleteDelegate_Handle(
		FOnFindSessionsCompleteDelegate::CreateUObject(this, &UFPSSessionSubsystem::OnFindSessionsComplete));
	if (!Sessions->FindSessions(0, SessionSearch.ToSharedRef()))
	{
		Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindHandle);
		Finish(TEXT("Search failed."));
	}
}

void UFPSSessionSubsystem::OnFindSessionsComplete(bool bWasSuccessful)
{
	if (IOnlineSessionPtr Sessions = GetSessionInterface())
		Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindHandle);
	// Keep only our parties (the query filter is a hint; not every service applies it), and only joinable ones.
	if (SessionSearch)
	{
		SessionSearch->SearchResults.RemoveAll([](const FOnlineSessionSearchResult& Result)
		{
			FString Tag;
			return !Result.IsValid()
				|| !Result.Session.SessionSettings.Get(PartyTagKey, Tag)
				|| Tag != PartyTagValue;
		});
	}
	const int32 Count = SessionSearch ? SessionSearch->SearchResults.Num() : 0;
	Finish(bWasSuccessful ? FString::Printf(TEXT("%d party(ies) found."), Count) : FString(TEXT("Search failed.")));
}

void UFPSSessionSubsystem::GetFoundParties(TArray<FFPSPartyInfo>& OutParties) const
{
	OutParties.Reset();
	if (!SessionSearch)
		return;

	for (const FOnlineSessionSearchResult& Result : SessionSearch->SearchResults)
	{
		FFPSPartyInfo& Party = OutParties.AddDefaulted_GetRef();
		Party.HostName   = Result.Session.OwningUserName;
		Party.MaxPlayers = Result.Session.SessionSettings.NumPublicConnections;
		Party.OpenSlots  = Result.Session.NumOpenPublicConnections;
		Party.PingMs     = Result.PingInMs;
	}
}

// ---------- Join ----------

void UFPSSessionSubsystem::JoinParty(int32 PartyIndex)
{
	if (bBusy || !SessionSearch || !SessionSearch->SearchResults.IsValidIndex(PartyIndex))
		return;
	BeginJoin(SessionSearch->SearchResults[PartyIndex]);
}

void UFPSSessionSubsystem::StartJoinSession(const FOnlineSessionSearchResult& Party)
{
	IOnlineSessionPtr Sessions = GetSessionInterface();
	if (!Sessions)
	{
		Finish(TEXT("No online subsystem."));
		return;
	}

	JoinHandle = Sessions->AddOnJoinSessionCompleteDelegate_Handle(
		FOnJoinSessionCompleteDelegate::CreateUObject(this, &UFPSSessionSubsystem::OnJoinSessionComplete));
	if (!Sessions->JoinSession(0, NAME_GameSession, Party))
	{
		Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle);
		Finish(TEXT("Could not join the party."));
	}
}


void UFPSSessionSubsystem::BeginJoin(const FOnlineSessionSearchResult& Party)
{
	bBusy = true;
	Status = TEXT("Joining party...");
	const FOnlineSessionSearchResult PartyCopy = Party;   // the source (search results, invite) may not outlive the destroy
	RunAfterLeavingSession([this, PartyCopy]() { StartJoinSession(PartyCopy); });
}

void UFPSSessionSubsystem::OnSessionUserInviteAccepted(const bool bWasSuccessful, const int32 ControllerId,
	FUniqueNetIdPtr UserId, const FOnlineSessionSearchResult& InviteResult)
{
	if (!bWasSuccessful || !InviteResult.IsValid())
	{
		Status = TEXT("The invite could not be accepted (the party may be gone).");
		return;
	}

	if (bBusy)
	{
		Status = TEXT("Busy: accept the invite again in a moment.");
		return;
	}

	// Invited to the party we are already in (the host's own lobby, or a second accept): nothing to do.
	if (IOnlineSessionPtr Sessions = GetSessionInterface())
	{
		const FNamedOnlineSession* Current = Sessions->GetNamedSession(NAME_GameSession);
		if (Current && Current->GetSessionIdStr() == InviteResult.GetSessionIdStr())
			return;
	}

	// Same path as the Join list: leave any session (lobby, run), join, travel to the host.
	BeginJoin(InviteResult);
}


void UFPSSessionSubsystem::OnJoinSessionComplete(FName SessionName, EOnJoinSessionCompleteResult::Type Result)
{
	IOnlineSessionPtr Sessions = GetSessionInterface();
	if (Sessions)
		Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle);

	if (Result != EOnJoinSessionCompleteResult::Success)
	{
		Finish(TEXT("Could not join the party (full or gone)."));
		return;
	}

	// The session knows the host's address: travel there as a client.
	FString HostAddress;
	APlayerController* LocalController = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController() : nullptr;
	if (!Sessions || !LocalController || !Sessions->GetResolvedConnectString(SessionName, HostAddress))
	{
		Finish(TEXT("Could not resolve the host address."));
		return;
	}

	Finish(TEXT("Connecting to the party..."));
	LocalController->ClientTravel(HostAddress, TRAVEL_Absolute);
}
