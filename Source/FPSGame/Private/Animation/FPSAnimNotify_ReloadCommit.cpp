#include "Animation/FPSAnimNotify_ReloadCommit.h"
#include "Animation/AnimSequenceBase.h"   // UAnimSequenceBase::Notifies, GetPlayLength
#include "Animation/AnimTypes.h"          // FAnimNotifyEvent::GetTriggerTime

FString UFPSAnimNotify_ReloadCommit::GetNotifyName_Implementation() const
{
	return TEXT("Reload Commit");
}

float UFPSAnimNotify_ReloadCommit::FindCommitFraction(const UAnimSequenceBase* Sequence, float DefaultFraction)
{
	const float Length = Sequence ? Sequence->GetPlayLength() : 0.f;
	if (Length <= 0.f)
		return DefaultFraction;

	for (const FAnimNotifyEvent& Event : Sequence->Notifies)
	{
		if (Event.Notify && Event.Notify->IsA<UFPSAnimNotify_ReloadCommit>())
			return FMath::Clamp(Event.GetTriggerTime() / Length, 0.f, 1.f);
	}
	return DefaultFraction;
}
