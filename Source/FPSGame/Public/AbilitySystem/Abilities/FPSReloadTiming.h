#pragma once

#include "CoreMinimal.h"

/** Shell-by-shell reload timeline, matching the arms' animation segments (UFPSArmAnimInstance::UpdateArmAction):
 *  the segment of round i ends at (i + 1) × ReloadTime; the round goes in where the Reload Commit notify sits in it. */
struct FFPSPerRoundReloadTiming
{
	/** The start sequence inserts a shell (it is round 0). Off: it is only the opening. */
	bool bStartLoadsRound = true;
	/** Authored length of the start sequence (s). */
	float StartLength = 0.f;
	/** Reload Commit position in the start / loop sequence (0..1). 1 = at the end of the segment. */
	float StartCommitFraction = 1.f;
	float LoopCommitFraction = 1.f;

	/** Seconds from the reload start at which round RoundIndex (0 = first) goes in. */
	float GetRoundCommitTime(int32 RoundIndex, float ReloadTime) const
	{
		const float RoundDuration = FMath::Max(ReloadTime, 0.05f);
		if (RoundIndex > 0)
			return (RoundIndex + LoopCommitFraction) * RoundDuration;

		if (bStartLoadsRound && StartLength > 0.f)
			return StartCommitFraction * RoundDuration;   // the start is round 0

		// Opening-only start: round 0 is the first loop, squeezed into what the start leaves of the first ReloadTime.
		const float StartDuration = FMath::Min(StartLength, 0.5f * RoundDuration);
		return StartDuration + LoopCommitFraction * (RoundDuration - StartDuration);
	}

	/** Seconds from the reload start at which the animation segment of round RoundIndex ends. */
	static float GetRoundSegmentEnd(int32 RoundIndex, float ReloadTime)
	{
		return (RoundIndex + 1) * FMath::Max(ReloadTime, 0.05f);
	}
};
