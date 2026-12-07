#pragma once

#include "CoreMinimal.h"
#include "MVVMViewModelBase.h"   // UMVVMViewModelBase: base class, UE_MVVM_SET_PROPERTY_VALUE
#include "FPSHitMarkerViewModel.generated.h"

/** One confirmed hit batch (everything from one server frame) and/or a kill. */
USTRUCT(BlueprintType)
struct FPSGAME_API FFPSHitMarkerEvent
{
	GENERATED_BODY()

	/** Changes on every event, so identical consecutive hits still notify. 0 = nothing yet. */
	UPROPERTY(BlueprintReadOnly, Category = "Hit Marker")
	int32 Serial = 0;

	/** Hits merged into this marker (a shotgun blast = several). 0 = kill only (e.g. a burn finished someone). */
	UPROPERTY(BlueprintReadOnly, Category = "Hit Marker")
	int32 HitCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Hit Marker")
	bool bKill = false;

	bool operator==(const FFPSHitMarkerEvent& Other) const
	{
		return Serial == Other.Serial && HitCount == Other.HitCount && bKill == Other.bKill;
	}
};

/** What the hit marker displays. Filled by the player controller from server-confirmed hits. */
UCLASS(BlueprintType)
class FPSGAME_API UFPSHitMarkerViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	const FFPSHitMarkerEvent& GetLastHit() const { return LastHit; }
	void SetLastHit(const FFPSHitMarkerEvent& NewValue) { UE_MVVM_SET_PROPERTY_VALUE(LastHit, NewValue); }

	/** Model side: a confirmed hit batch and/or kill just happened. */
	void NotifyHits(int32 HitCount, bool bKill)
	{
		FFPSHitMarkerEvent Event;
		Event.Serial = LastHit.Serial + 1;
		Event.HitCount = HitCount;
		Event.bKill = bKill;
		SetLastHit(Event);
	}

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, Setter, meta = (AllowPrivateAccess = "true"))
	FFPSHitMarkerEvent LastHit;
};
