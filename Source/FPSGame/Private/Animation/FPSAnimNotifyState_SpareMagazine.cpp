#include "Animation/FPSAnimNotifyState_SpareMagazine.h"
#include "Animation/AnimSequenceBase.h"   // UAnimSequenceBase::Notifies
#include "Animation/AnimTypes.h"          // FAnimNotifyEvent::NotifyStateClass, GetTriggerTime, GetEndTriggerTime

FString UFPSAnimNotifyState_SpareMagazine::GetNotifyName_Implementation() const
{
	return TEXT("Spare Magazine");
}

bool UFPSAnimNotifyState_SpareMagazine::IsActiveAt(const UAnimSequenceBase* Sequence, float Time)
{
	if (!Sequence)
		return false;

	for (const FAnimNotifyEvent& Event : Sequence->Notifies)
	{
		if (Event.NotifyStateClass && Event.NotifyStateClass->IsA<UFPSAnimNotifyState_SpareMagazine>()
			&& Time >= Event.GetTriggerTime() && Time <= Event.GetEndTriggerTime())
		{
			return true;
		}
	}
	return false;
}
