#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"   // UAnimNotifyState: base class
#include "FPSAnimNotifyState_SpareMagazine.generated.h"

class UAnimSequenceBase;

/**
 * Window placed in a reload sequence: the spare magazine is in the hand (grab → inserted).
 * Never "fired" (the arms use explicit-time evaluators): the arms test ActionTime against its window.
 */
UCLASS(meta = (DisplayName = "Spare Magazine"))
class FPSGAME_API UFPSAnimNotifyState_SpareMagazine : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	virtual FString GetNotifyName_Implementation() const override;

	/** True if Time (s, sequence time) is inside a Spare Magazine window of Sequence. */
	static bool IsActiveAt(const UAnimSequenceBase* Sequence, float Time);
};
