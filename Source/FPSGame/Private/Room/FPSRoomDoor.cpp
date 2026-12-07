#include "Room/FPSRoomDoor.h"
#include "Components/BoxComponent.h"     // UBoxComponent
#include "Components/SceneComponent.h"   // USceneComponent: root
#include "Engine/EngineTypes.h"          // ECollisionEnabled
#include "Data/FPSRoomDefinition.h"
#include "Net/UnrealNetwork.h"           // DOREPLIFETIME

AFPSRoomDoor::AFPSRoomDoor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;   // few actors, and a far player must still get the state before walking up to it

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Blocker = CreateDefaultSubobject<UBoxComponent>(TEXT("Blocker"));
	Blocker->SetupAttachment(RootComponent);
	Blocker->SetBoxExtent(FVector(10.f, 150.f, 150.f));    // 20 cm thick, 300 × 300 doorway
	Blocker->SetRelativeLocation(FVector(0.f, 0.f, 150.f)); // root = floor centre of the doorway
	Blocker->SetCollisionProfileName(TEXT("BlockAll"));
}

void AFPSRoomDoor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPSRoomDoor, bOpen);
	DOREPLIFETIME(AFPSRoomDoor, Offer);
}

void AFPSRoomDoor::SetDoorOpen(bool bNewOpen)
{
	if (!HasAuthority() || bOpen == bNewOpen)
		return;
	bOpen = bNewOpen;
	ApplyOpenState();   // OnRep only runs on clients
	ForceNetUpdate();   // players are waiting on it: don't wait for the next net update
}

void AFPSRoomDoor::OnRep_Open()
{
	ApplyOpenState();
}

void AFPSRoomDoor::ApplyOpenState()
{
	if (Blocker)
		Blocker->SetCollisionEnabled(bOpen ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	OnDoorOpenChanged(bOpen);
}

void AFPSRoomDoor::SetOffer(const FFPSRoomOffer& NewOffer)
{
	if (!HasAuthority())
		return;
	Offer = NewOffer;
	OnRep_Offer();      // OnRep only runs on clients
	ForceNetUpdate();
}
void AFPSRoomDoor::OnRep_Offer()
{
	OnOfferChanged(Offer.Room, Offer.bElite);
}
