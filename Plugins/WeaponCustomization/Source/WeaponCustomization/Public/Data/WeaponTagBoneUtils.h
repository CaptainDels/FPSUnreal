#pragma once
#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "GameplayTagsManager.h"
#include "ReferenceSkeleton.h"
/**
 * Shared conventions tying the Weapon.* gameplay tag tree to skeleton bone names.
 */
namespace WeaponTagBoneUtils
{
	inline const TCHAR* PartTagRootName       = TEXT("Weapon.Part");
	inline const TCHAR* AttachmentTagRootName = TEXT("Weapon.Attachment");
	
	/** An empty tag is a freshly added array row, not an error. */
	inline bool IsNonLeafTag(const FGameplayTag& Tag)
	{
		return Tag.IsValid() && !UGameplayTagsManager::Get().RequestGameplayTagChildren(Tag).IsEmpty();
	}
	
	/** "Weapon.Attachment.Magazine" -> "Magazine". NAME_None for an unknown tag. */
	inline FName GetTagLeafName(const FGameplayTag& Tag)
	{
		const TSharedPtr<FGameplayTagNode> Node = UGameplayTagsManager::Get().FindTagNode(Tag);
		return Node.IsValid() ? Node->GetSimpleTagName() : NAME_None;
	}
	/**
	 * Convention: a slot's bone is named after the leaf of its gameplay tag.
	 * Weapon.Part.Barrel <-> a bone called "Barrel". Adjust here if your bones differ.
	 */
	inline int32 FindBoneIndexForTag(const FReferenceSkeleton& RefSkeleton, const FGameplayTag& Tag)
	{
		const FName LeafName = GetTagLeafName(Tag);
		return LeafName.IsNone() ? INDEX_NONE : RefSkeleton.FindBoneIndex(LeafName);
	}
	inline bool DoesBoneMatchTag(const FReferenceSkeleton& RefSkeleton, const FGameplayTag& Tag)
	{
		return FindBoneIndexForTag(RefSkeleton, Tag) != INDEX_NONE;
	}
}