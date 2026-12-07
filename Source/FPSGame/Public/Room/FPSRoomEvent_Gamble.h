#pragma once

#include "CoreMinimal.h"
#include "Room/FPSRoomEvent.h"   // AFPSRoomEvent: base class
#include "FPSRoomEvent_Gamble.generated.h"

class APlayerState;

/** One possible result of a spin. */
USTRUCT()
struct FPSGAME_API FFPSGambleOutcome
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Outcome")
	FText Label;

	/** Payout = bet × this (0 = the bet is lost, 1 = refunded). */
	UPROPERTY(EditAnywhere, Category = "Outcome", meta = (ClampMin = "0"))
	float Multiplier = 0.f;

	/** Relative chance. */
	UPROPERTY(EditAnywhere, Category = "Outcome", meta = (ClampMin = "0"))
	float Weight = 1.f;
};

/** What one player did at this machine (replicated to everyone: the whole table sees the jackpot). */
USTRUCT()
struct FPSGAME_API FFPSGambleRecord
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<APlayerState> Player;

	UPROPERTY()
	int32 SpinsUsed = 0;

	UPROPERTY()
	int32 LastBet = 0;

	UPROPERTY()
	int32 LastPayout = 0;

	/** Index in Outcomes; INDEX_NONE = hasn't played yet. */
	UPROPERTY()
	int32 LastOutcome = INDEX_NONE;
};

/** Bet ETF, spin, win a multiple of it (or lose it). A few spins per player per visit. */
UCLASS()
class FPSGAME_API AFPSRoomEvent_Gamble : public AFPSRoomEvent
{
	GENERATED_BODY()

public:
	AFPSRoomEvent_Gamble();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void HandlePlayerAction(APlayerController& Player, int32 Action, int32 Value) override;
	virtual void DrawEventWindow(const APlayerController& Viewer, TFunctionRef<void(int32, int32)> SendAction) const override;

	/** Action id: spin with BetAmounts[Value]. */
	static constexpr int32 SpinAction = 0;

protected:
	virtual void OnEventStarted() override;

	/** The bets offered (ETF). */
	UPROPERTY(EditAnywhere, Category = "FPS|Gamble")
	TArray<int32> BetAmounts;

	UPROPERTY(EditAnywhere, Category = "FPS|Gamble", meta = (TitleProperty = "Label"))
	TArray<FFPSGambleOutcome> Outcomes;

	UPROPERTY(EditAnywhere, Category = "FPS|Gamble", meta = (ClampMin = "1"))
	int32 MaxSpinsPerPlayer = 3;

private:
	int32 RollOutcome() const;
	const FFPSGambleRecord* FindRecord(const APlayerState* Gambler) const;

	UPROPERTY(Replicated)
	TArray<FFPSGambleRecord> Records;
};
