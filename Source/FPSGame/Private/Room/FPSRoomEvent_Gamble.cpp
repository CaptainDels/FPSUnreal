#include "Room/FPSRoomEvent_Gamble.h"
#include "AbilitySystem/FPSEconomy.h"         // GetETF, TrySpendETF, AddETFRaw
#include "AbilitySystemComponent.h"           // UAbilitySystemComponent
#include "AbilitySystemGlobals.h"             // GetAbilitySystemComponentFromActor
#include "GameFramework/PlayerController.h"   // APlayerController::GetPlayerState
#include "GameFramework/PlayerState.h"        // APlayerState
#include "Net/UnrealNetwork.h"                // DOREPLIFETIME

#ifndef IMGUI_DISABLE
THIRD_PARTY_INCLUDES_START
#include <imgui.h>
THIRD_PARTY_INCLUDES_END
#endif

AFPSRoomEvent_Gamble::AFPSRoomEvent_Gamble()
{
	DisplayName = NSLOCTEXT("FPSGamble", "Name", "Gambling machine");
	BetAmounts = { 25, 50, 100 };

	const auto AddOutcome = [this](const FText& Label, float Multiplier, float Weight)
	{
		FFPSGambleOutcome& Outcome = Outcomes.AddDefaulted_GetRef();
		Outcome.Label = Label;
		Outcome.Multiplier = Multiplier;
		Outcome.Weight = Weight;
	};
	// Expected return ≈ 0.98: the house wins a little; a run can still swing either way.
	AddOutcome(NSLOCTEXT("FPSGamble", "Bust", "Bust"),           0.f, 45.f);
	AddOutcome(NSLOCTEXT("FPSGamble", "Small", "Small win"),     1.5f, 35.f);
	AddOutcome(NSLOCTEXT("FPSGamble", "Double", "Double"),       2.f, 15.f);
	AddOutcome(NSLOCTEXT("FPSGamble", "Jackpot", "Jackpot"),     4.f, 5.f);
}

void AFPSRoomEvent_Gamble::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPSRoomEvent_Gamble, Records);
}

void AFPSRoomEvent_Gamble::OnEventStarted()
{
	Records.Reset();   // every visit starts fresh
}

int32 AFPSRoomEvent_Gamble::RollOutcome() const
{
	float TotalWeight = 0.f;
	for (const FFPSGambleOutcome& Outcome : Outcomes)
		TotalWeight += FMath::Max(Outcome.Weight, 0.f);
	if (TotalWeight <= 0.f)
		return 0;

	float Roll = FMath::FRandRange(0.f, TotalWeight);
	for (int32 Index = 0; Index < Outcomes.Num(); ++Index)
	{
		Roll -= FMath::Max(Outcomes[Index].Weight, 0.f);
		if (Roll <= 0.f)
			return Index;
	}
	return Outcomes.Num() - 1;   // float rounding
}

const FFPSGambleRecord* AFPSRoomEvent_Gamble::FindRecord(const APlayerState* Gambler) const
{
	return Records.FindByPredicate([Gambler](const FFPSGambleRecord& Record) { return Record.Player == Gambler; });
}

void AFPSRoomEvent_Gamble::HandlePlayerAction(APlayerController& Player, int32 Action, int32 Value)
{
	if (Action != SpinAction || !BetAmounts.IsValidIndex(Value) || Outcomes.IsEmpty() || !CanPlayerAct(Player))
		return;

	APlayerState* Gambler = Player.GetPlayerState<APlayerState>();
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Gambler);
	if (!Gambler || !ASC)
		return;

	FFPSGambleRecord* Record = Records.FindByPredicate([Gambler](const FFPSGambleRecord& Existing) { return Existing.Player == Gambler; });
	if (!Record)
	{
		Record = &Records.AddDefaulted_GetRef();
		Record->Player = Gambler;
	}
	if (Record->SpinsUsed >= MaxSpinsPerPlayer)
		return;

	const int32 Bet = BetAmounts[Value];
	if (!FPSEconomy::TrySpendETF(ASC, static_cast<float>(Bet)))
		return;   // can't afford it: nothing happens

	const int32 OutcomeIndex = RollOutcome();
	const int32 Payout = FMath::RoundToInt(static_cast<float>(Bet) * Outcomes[OutcomeIndex].Multiplier);
	FPSEconomy::AddETFRaw(ASC, static_cast<float>(Payout));   // winnings: no gain multiplier

	++Record->SpinsUsed;
	Record->LastBet = Bet;
	Record->LastPayout = Payout;
	Record->LastOutcome = OutcomeIndex;
	ForceNetUpdate();   // the player is staring at the window
}

void AFPSRoomEvent_Gamble::DrawEventWindow(const APlayerController& Viewer, TFunctionRef<void(int32, int32)> SendAction) const
{
#if !UE_BUILD_SHIPPING && !defined(IMGUI_DISABLE)
	const APlayerState* ViewerState = Viewer.GetPlayerState<APlayerState>();
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(ViewerState);
	const float Wallet = FPSEconomy::GetETF(ASC);
	const FFPSGambleRecord* Record = FindRecord(ViewerState);
	const int32 SpinsLeft = MaxSpinsPerPlayer - (Record ? Record->SpinsUsed : 0);

	ImGui::Text("ETF : %.0f    Spins left : %d / %d", Wallet, SpinsLeft, MaxSpinsPerPlayer);

	// The odds are public: it's a choice, not a trap.
	float TotalWeight = 0.f;
	for (const FFPSGambleOutcome& Outcome : Outcomes)
		TotalWeight += FMath::Max(Outcome.Weight, 0.f);
	for (const FFPSGambleOutcome& Outcome : Outcomes)
	{
		const float Chance = TotalWeight > 0.f ? FMath::Max(Outcome.Weight, 0.f) / TotalWeight * 100.f : 0.f;
		ImGui::BulletText("%s  x%.1f  (%.0f%%)", TCHAR_TO_UTF8(*Outcome.Label.ToString()), Outcome.Multiplier, Chance);
	}
	ImGui::Separator();

	if (Record && Outcomes.IsValidIndex(Record->LastOutcome))
	{
		const ImVec4 Color = Record->LastPayout > Record->LastBet ? ImVec4(0.4f, 1.f, 0.4f, 1.f)
			: Record->LastPayout == 0 ? ImVec4(1.f, 0.35f, 0.35f, 1.f)
			: ImVec4(0.9f, 0.9f, 0.9f, 1.f);
		ImGui::TextColored(Color, "Last spin: bet %d -> %s (+%d ETF)", Record->LastBet,
			TCHAR_TO_UTF8(*Outcomes[Record->LastOutcome].Label.ToString()), Record->LastPayout);
	}

	for (int32 BetIndex = 0; BetIndex < BetAmounts.Num(); ++BetIndex)
	{
		ImGui::PushID(BetIndex);
		const int32 Bet = BetAmounts[BetIndex];
		ImGui::BeginDisabled(SpinsLeft <= 0 || Wallet + KINDA_SMALL_NUMBER < static_cast<float>(Bet));
		if (ImGui::Button(TCHAR_TO_UTF8(*FString::Printf(TEXT("Bet %d"), Bet))))
			SendAction(SpinAction, BetIndex);   // the server rolls: the client never decides the outcome
		ImGui::EndDisabled();
		if (BetIndex + 1 < BetAmounts.Num())
			ImGui::SameLine();
		ImGui::PopID();
	}
#endif
}
