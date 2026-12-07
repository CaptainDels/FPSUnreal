#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"   // UAnimNotify: base class
#include "FPSAnimNotify_ReloadCommit.generated.h"

class UAnimSequenceBase;

/**
 * Marker placed in a reload sequence: the moment the magazine is in (ammo full).
 * Never "fired": GA_Reload reads its TIME from the asset, identically on the server and the client
 * (the server has no first-person arms, and the arms use explicit-time evaluators that don't trigger notifies).
 */
UCLASS(meta = (DisplayName = "Reload Commit"))
class FPSGAME_API UFPSAnimNotify_ReloadCommit : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual FString GetNotifyName_Implementation() const override;

	/** Position of the first Reload Commit notify in Sequence, as a fraction of its length (0..1). DefaultFraction if none. */
	static float FindCommitFraction(const UAnimSequenceBase* Sequence, float DefaultFraction = 1.f);
};
