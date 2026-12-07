#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"   // UPrimaryDataAsset: base class
#include "FPSFloorDefinition.generated.h"

class UFPSRoomDefinition;

/** Relative chance of each room type behind a door. */
USTRUCT()
struct FPSGAME_API FFPSRoomTypeWeights
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Types", meta = (ClampMin = "0"))
	float Combat = 60.f;

	UPROPERTY(EditAnywhere, Category = "Types", meta = (ClampMin = "0"))
	float Platforming = 20.f;

	UPROPERTY(EditAnywhere, Category = "Types", meta = (ClampMin = "0"))
	float Event = 12.f;

	UPROPERTY(EditAnywhere, Category = "Types", meta = (ClampMin = "0"))
	float Shop = 8.f;
};

/** One floor of the run: which rooms it may offer, in what proportions, under which rules, and its boss. */
UCLASS(BlueprintType, Const)
class FPSGAME_API UFPSFloorDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display")
	FText DisplayName;

	/** Rooms played before the boss (the start room doesn't count). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Floor", meta = (ClampMin = "1"))
	int32 RoomCount = 8;

	/** Every room this floor may offer. Their type comes from their definition (Start / Boss entries are ignored here). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Floor")
	TArray<TObjectPtr<const UFPSRoomDefinition>> Rooms;

	/** One of these ends the floor. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Floor")
	TArray<TObjectPtr<const UFPSRoomDefinition>> BossRooms;

	UPROPERTY(EditDefaultsOnly, Category = "Generation")
	FFPSRoomTypeWeights TypeWeights;

	/** A type already shown on another door of the same room: its weight × this (variety between doors). */
	UPROPERTY(EditDefaultsOnly, Category = "Generation", meta = (ClampMin = "0", ClampMax = "1"))
	float RepeatTypeWeightScale = 0.3f;

	/** Chance a challenge room (that allows it) is offered as elite. */
	UPROPERTY(EditDefaultsOnly, Category = "Rules", meta = (ClampMin = "0", ClampMax = "1"))
	float EliteChance = 0.25f;

	/** No elite before this room number (1 = first room after the start). */
	UPROPERTY(EditDefaultsOnly, Category = "Rules", meta = (ClampMin = "1"))
	int32 MinRoomIndexForElite = 3;

	UPROPERTY(EditDefaultsOnly, Category = "Rules", meta = (ClampMin = "0"))
	int32 MaxShops = 1;

	UPROPERTY(EditDefaultsOnly, Category = "Rules", meta = (ClampMin = "1"))
	int32 MinRoomIndexForShop = 3;

	/** Never an Event / Shop right after an Event / Shop. */
	UPROPERTY(EditDefaultsOnly, Category = "Rules")
	bool bNoBackToBackRestRooms = true;
};
