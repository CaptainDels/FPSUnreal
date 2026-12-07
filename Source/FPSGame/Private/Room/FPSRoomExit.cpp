#include "Room/FPSRoomExit.h"
#include "Components/ArrowComponent.h"   // UArrowComponent (editor arrow)
#include "Components/SceneComponent.h"   // USceneComponent: root

AFPSRoomExit::AFPSRoomExit()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;   // a marker: every machine has it from the level
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

#if WITH_EDITORONLY_DATA
	Arrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("Arrow"));
	if (Arrow)
	{
		Arrow->SetupAttachment(RootComponent);
		Arrow->ArrowColor = FColor::Green;
		Arrow->ArrowSize = 3.f;
	}
#endif
}

FTransform AFPSRoomExit::GetConnectionTransform() const
{
	return FTransform(FRotator(0.f, GetActorRotation().Yaw, 0.f), GetActorLocation());
}
