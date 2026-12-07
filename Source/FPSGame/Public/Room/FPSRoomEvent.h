#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"   // AActor: base class
#include "Templates/Function.h"    // TFunctionRef
#include "FPSRoomEvent.generated.h"

class APlayerController;
class FLifetimeProperty;

/** Something players interact with in a room (gambling machine, altar, trader…). Placed in the room level and listed
 *  on its AFPSRoom; active only while that room is the current one. A player uses it by standing within InteractRadius:
 *  the local UI draws the event's own window and sends (Action, Value) through the player controller, and the server
 *  validates in HandlePlayerAction. Placed = stably named, so it can be passed in RPCs. */
UCLASS(Abstract)
class FPSGAME_API AFPSRoomEvent : public AActor
{
	GENERATED_BODY()

public:
	AFPSRoomEvent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server: its room became the current one. */
	void StartEvent();

	/** Server: its room is being left. */
	void EndEvent();

	bool IsEventActive() const { return bActive; }
	bool IsInRange(const FVector& Location) const;
	const FText& GetDisplayName() const { return DisplayName; }

	/** The first ACTIVE event whose InteractRadius contains Location, or null. Any machine. */
	static AFPSRoomEvent* FindNearby(const UWorld* World, const FVector& Location);

	/** Server, from AFPSPlayerController::Server_RoomEventAction. Validate everything here (CanPlayerAct + your rules). */
	virtual void HandlePlayerAction(APlayerController& Player, int32 Action, int32 Value) {}

	/** Local UI (ImGui, non-shipping builds): this event's window content. SendAction(Action, Value) reaches
	 *  HandlePlayerAction on the server. */
	virtual void DrawEventWindow(const APlayerController& Viewer, TFunctionRef<void(int32, int32)> SendAction) const {}

protected:
	virtual void OnEventStarted() {}
	virtual void OnEventEnded() {}

	/** Server check every action needs: event active, player alive and within range. */
	bool CanPlayerAct(const APlayerController& Player) const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FPS|Event")
	FText DisplayName;

	UPROPERTY(EditAnywhere, Category = "FPS|Event", meta = (ClampMin = "50", Units = "cm"))
	float InteractRadius = 300.f;

private:
	UPROPERTY(Replicated)
	bool bActive = false;
};
