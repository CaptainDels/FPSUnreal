
#include "Data/WeaponBaseIdentity.h"
#if WITH_EDITOR
#include "GameplayTagsManager.h"
#include "Framework/Notifications/NotificationManager.h"
#include "Widgets/Notifications/SNotificationList.h"
#include "Misc/App.h"
#include "Misc/DataValidation.h"
#include "Engine/SkeletalMesh.h"
#include "Data/WeaponTagBoneUtils.h"
#endif
#define LOCTEXT_NAMESPACE "WeaponBaseIdentity"
#if WITH_EDITOR
namespace WeaponIdentityValidation
{
	using namespace WeaponTagBoneUtils;
	static void ShowRejectionNotification(const TArray<FName>& RejectedTags)
	{
		if (RejectedTags.IsEmpty() || !GIsEditor || IsRunningCommandlet() || FApp::IsUnattended())
		{
			return;
		}
		TArray<FString> TagStrings;
		TagStrings.Reserve(RejectedTags.Num());
		for (const FName& TagName : RejectedTags)
		{
			TagStrings.Add(TagName.ToString());
		}
		FNotificationInfo Info(LOCTEXT("NonLeafTagRejected", "A non-leaf gameplay tag can't be added"));
		Info.SubText = FText::FromString(FString::Join(TagStrings, TEXT("\n")));
		Info.ExpireDuration = 5.0f;
		Info.bFireAndForget = true;
		Info.bUseSuccessFailIcons = true;
		if (TSharedPtr<SNotificationItem> Item = FSlateNotificationManager::Get().AddNotification(Info))
		{
			Item->SetCompletionState(SNotificationItem::CS_Fail);
		}
	}
	
	static void ShowInfoNotification(const FText& Message, const TArray<FString>& Details, bool bSuccess)
	{
		if (!GIsEditor || IsRunningCommandlet() || FApp::IsUnattended())
		{
			return;
		}
		FNotificationInfo Info(Message);
		if (!Details.IsEmpty())
		{
			Info.SubText = FText::FromString(FString::Join(Details, TEXT("\n")));
		}
		Info.ExpireDuration = 5.0f;
		Info.bFireAndForget = true;
		Info.bUseSuccessFailIcons = true;
		if (TSharedPtr<SNotificationItem> Item = FSlateNotificationManager::Get().AddNotification(Info))
		{
			Item->SetCompletionState(bSuccess ? SNotificationItem::CS_Success : SNotificationItem::CS_Fail);
		}
	}
}

void UWeaponBaseIdentity::SyncNecessaryPartsFromBaseMesh()
{
	using namespace WeaponIdentityValidation;
	const TArray<FGameplayTag> PreviousParts = NecessaryParts;
	Modify();
	NecessaryParts.Reset();
	if (!BaseMesh)
	{
		if (!PreviousParts.IsEmpty())
		{
			MarkPackageDirty();
		}
		ShowInfoNotification(LOCTEXT("NoBaseMesh", "No Base Mesh assigned - necessary parts cleared"), {}, false);
		return;
	}
	const FGameplayTag RootTag = FGameplayTag::RequestGameplayTag(PartTagRootName, /*ErrorIfNotFound*/ false);
	if (!RootTag.IsValid())
	{
		NecessaryParts = PreviousParts;	// nothing to rebuild from; leave the asset as it was
		ShowInfoNotification(FText::Format(
			LOCTEXT("NoRootTag", "Tag '{0}' does not exist"), FText::FromString(PartTagRootName)), {}, false);
		return;
	}
	const FReferenceSkeleton& RefSkeleton = BaseMesh->GetRefSkeleton();
	const FGameplayTagContainer PartTags = UGameplayTagsManager::Get().RequestGameplayTagChildren(RootTag);
	for (const FGameplayTag& Tag : PartTags)
	{
		// NecessaryParts only accepts leaves - PostEditChangeProperty would reject anything else.
		if (IsNonLeafTag(Tag))
		{
			continue;
		}
		if (DoesBoneMatchTag(RefSkeleton, Tag))
		{
			NecessaryParts.AddUnique(Tag);
		}
	}
	// Stable order, so re-running produces no spurious asset diff.
	NecessaryParts.Sort();
	TArray<FString> Changes;
	for (const FGameplayTag& Tag : NecessaryParts)
	{
		if (!PreviousParts.Contains(Tag))
		{
			Changes.Add(FString::Printf(TEXT("+ %s"), *Tag.ToString()));
		}
	}
	for (const FGameplayTag& Tag : PreviousParts)
	{
		if (!NecessaryParts.Contains(Tag))
		{
			Changes.Add(FString::Printf(TEXT("- %s"), *Tag.ToString()));
		}
	}
	if (!Changes.IsEmpty())
	{
		MarkPackageDirty();
	}
	ShowInfoNotification(
		FText::Format(LOCTEXT("PartsSynced", "{0} necessary part(s) from '{1}'"),
			FText::AsNumber(NecessaryParts.Num()),
			FText::FromString(BaseMesh->GetName())),
		Changes, true);
}

void UWeaponBaseIdentity::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	
	using namespace WeaponIdentityValidation;
	TArray<FName> RejectedTags;
	auto SanitizeTag = [&RejectedTags](FGameplayTag& Tag)
	{
		if (IsNonLeafTag(Tag))
		{
			RejectedTags.Add(Tag.GetTagName());
			Tag = FGameplayTag::EmptyTag;
		}
	};
	auto SanitizeArray = [&SanitizeTag](TArray<FGameplayTag>& Tags)
	{
		for (FGameplayTag& Tag : Tags)
		{
			SanitizeTag(Tag);
		}
	};
	const FName MemberName = PropertyChangedEvent.GetMemberPropertyName();
	if (MemberName == GET_MEMBER_NAME_CHECKED(UWeaponBaseIdentity, BaseMesh))
	{
		SyncNecessaryPartsFromBaseMesh();
		return;
	}
	if (MemberName == GET_MEMBER_NAME_CHECKED(UWeaponBaseIdentity, NecessaryParts))
	{
		SanitizeArray(NecessaryParts);
	}
	else if (MemberName == GET_MEMBER_NAME_CHECKED(UWeaponBaseIdentity, BannedAttachments))
	{
		SanitizeArray(BannedAttachments);
	}
	else if (MemberName == GET_MEMBER_NAME_CHECKED(UWeaponBaseIdentity, PossibleFireModes))
	{
		SanitizeArray(PossibleFireModes);
	}
	else if (MemberName == GET_MEMBER_NAME_CHECKED(UWeaponBaseIdentity, WeaponType))
	{
		SanitizeTag(WeaponType);
	}
	else if (MemberName.IsNone())
	{
		// Bulk change (paste onto the asset, undo/redo replay) — no single member to key off.
		SanitizeArray(NecessaryParts);
		SanitizeArray(BannedAttachments);
		SanitizeArray(PossibleFireModes);
		SanitizeTag(WeaponType);
	}
	else
	{
		return;
	}
	ShowRejectionNotification(RejectedTags);
}

EDataValidationResult UWeaponBaseIdentity::IsDataValid(FDataValidationContext& Context) const
{
	using namespace WeaponIdentityValidation;
	EDataValidationResult Result = Super::IsDataValid(Context);
	auto ValidateTag = [&Context, &Result](const FGameplayTag& Tag, const FName PropertyName)
	{
		if (IsNonLeafTag(Tag))
		{
			Context.AddError(FText::Format(
				LOCTEXT("NonLeafTagError", "{0}: '{1}' is not a leaf tag; only leaf tags are allowed."),
				FText::FromName(PropertyName),
				FText::FromName(Tag.GetTagName())));
			Result = EDataValidationResult::Invalid;
		}
	};
	auto ValidateArray = [&ValidateTag](const TArray<FGameplayTag>& Tags, const FName PropertyName)
	{
		for (const FGameplayTag& Tag : Tags)
		{
			ValidateTag(Tag, PropertyName);
		}
	};
	ValidateArray(NecessaryParts,     GET_MEMBER_NAME_CHECKED(UWeaponBaseIdentity, NecessaryParts));
	ValidateArray(BannedAttachments,  GET_MEMBER_NAME_CHECKED(UWeaponBaseIdentity, BannedAttachments));
	ValidateArray(PossibleFireModes,  GET_MEMBER_NAME_CHECKED(UWeaponBaseIdentity, PossibleFireModes));
	ValidateTag(WeaponType,           GET_MEMBER_NAME_CHECKED(UWeaponBaseIdentity, WeaponType));
	return Result;
}
#endif // WITH_EDITOR
#undef LOCTEXT_NAMESPACE


