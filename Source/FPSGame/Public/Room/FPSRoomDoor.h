#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"   // AActor: base class
#include "Room/FPSRoomTypes.h"
#include "FPSRoomDoor.generated.h"

class FLifetimeProperty;
class UFPSRoomDefinition;
class UBoxComponent;

/** Door between two rooms. Spawned by the run director on each exit of the current room, in the PERSISTENT level,
 *  so it outlives the room it was spawned for (the chosen one becomes the next room's closed entrance).
 *  C++ owns the gameplay (blocking collision); the Blueprint child owns the visuals (meshes, open/close animation). */
UCLASS()
class FPSGAME_API AFPSRoomDoor : public AActor
{
	GENERATED_BODY()

public:
	AFPSRoomDoor();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server: opens or closes the door on every machine. */
	void SetDoorOpen(bool bNewOpen);

	bool IsDoorOpen() const { return bOpen; }
	
	/** Server: what this door leads to (the Blueprint shows it). An invalid offer = leads nowhere this time. */
	void SetOffer(const FFPSRoomOffer& NewOffer);
	
	const FFPSRoomOffer& GetOffer() const { return Offer; }

protected:
	/** Blocks the doorway while closed. Size it to your standard doorway in the Blueprint (X = thickness, +X = next room). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS|Door")
	TObjectPtr<UBoxComponent> Blocker;

	/** Visuals only (timeline, sound): runs on every machine, also when a late joiner receives an open door. */
	UFUNCTION(BlueprintImplementableEvent, Category = "FPS|Door")
	void OnDoorOpenChanged(bool bNewOpen);
	
	/** Visuals: icon / name / elite glow over the door. Every machine, also on late join. Room null = nothing behind. */
	UFUNCTION(BlueprintImplementableEvent, Category = "FPS|Door")
	void OnOfferChanged(const UFPSRoomDefinition* Room, bool bElite);

private:
	UFUNCTION()
	void OnRep_Open();

	/** Collision + visuals for the current bOpen (server and clients: movement prediction needs the same collision). */
	void ApplyOpenState();

	UFUNCTION()
	void OnRep_Offer();

	UPROPERTY(ReplicatedUsing = OnRep_Offer)
	FFPSRoomOffer Offer;

	
	UPROPERTY(ReplicatedUsing = OnRep_Open)
	bool bOpen = false;
	
};
