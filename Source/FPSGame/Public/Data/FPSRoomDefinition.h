#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"        // UPrimaryDataAsset: base class
#include "UObject/SoftObjectPtr.h"   // TSoftObjectPtr
#include "FPSRoomDefinition.generated.h"

class UTexture2D;
class UWorld;

UENUM(BlueprintType)
enum class EFPSRoomType : uint8
{
	Combat,        // challenge: clear the enemies
	Platforming,   // challenge: reach the goal
	Event,         // no combat: gambling and other special events
	Shop,          // spend ETF on augments
	Boss,          // end of the floor
	Start          // where the run begins (never picked by the floor generator)
};

/** One room curated by a level designer: its level, and how the floor generator treats it. */
UCLASS(BlueprintType, Const)
class FPSGAME_API UFPSRoomDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Challenge rooms end with the augment choice and can be rolled as elite. */
	bool IsChallenge() const
	{
		return RoomType == EFPSRoomType::Combat || RoomType == EFPSRoomType::Platforming || RoomType == EFPSRoomType::Boss;
	}

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display")
	FText DisplayName;

	/** Shown on the exit door that leads here. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display")
	TSoftObjectPtr<UTexture2D> Icon;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room")
	EFPSRoomType RoomType = EFPSRoomType::Combat;

	/** The level streamed in for this room: a NON World Partition level containing exactly one AFPSRoom. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room")
	TSoftObjectPtr<UWorld> Level;

	/** Challenge rooms only: the generator may turn this room into its elite version. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Room",
		meta = (EditCondition = "RoomType == EFPSRoomType::Combat || RoomType == EFPSRoomType::Platforming"))
	bool bCanBeElite = false;

	/** Relative chance among the rooms of the same type (floor generator). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Generation", meta = (ClampMin = "0"))
	float Weight = 1.f;
};
