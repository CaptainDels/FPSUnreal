#include "Weapon/WeaponMaster.h"
#include "SkeletalMeshMerging/WeaponSKMMergingLibrary.h"
#include "Data/WeaponAttachmentData.h"
#include "Data/WeaponBaseIdentity.h"
#include "Data/WeaponPartData.h"
#include "Data/WeaponPartSlot.h"
#include "Data/WeaponTagBoneUtils.h"
#include "GameplayTagsManager.h"
#if WITH_EDITOR
#include "Framework/Notifications/NotificationManager.h"
#include "Widgets/Notifications/SNotificationList.h"
#include "Misc/App.h"
#endif
#define LOCTEXT_NAMESPACE "WeaponMaster"


namespace WeaponMasterBones
{
	static const FName LeftHandIK(TEXT("LeftHandIK"));
	static const FName MuzzleEndPoint(TEXT("MuzzleEndPoint"));
}


AWeaponMaster::AWeaponMaster()
{
	PrimaryActorTick.bCanEverTick = true;
	WeaponMesh = CreateDefaultSubobject<USkeletalMeshComponent>("BaseMesh");
	RootComponent = WeaponMesh;
}

void AWeaponMaster::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
}


void AWeaponMaster::BeginPlay()
{
	Super::BeginPlay();
	MergeMeshes();
}

void AWeaponMaster::MergeMeshes()
{
	using namespace WeaponTagBoneUtils;
	if (!BaseIdentity)
	{
		UE_LOG(LogTemp, Error, TEXT("%s: no BaseIdentity assigned."), *GetName());
		return;
	}
	USkeletalMesh* BaseSkeletalMesh = BaseIdentity->BaseMesh;
	if (!BaseSkeletalMesh)
	{
		UE_LOG(LogTemp, Error, TEXT("%s: '%s' has no BaseMesh."), *GetName(), *BaseIdentity->GetName());
		return;
	}
	// Rebuilt from scratch every merge: a barrel without a MuzzleEndPoint must not
	// inherit the previous barrel's.
	LeftHandIKTransform = FTransform::Identity;
	MuzzleEndPointTransform = FTransform::Identity;
	const FGameplayTag AttachmentRootTag = FGameplayTag::RequestGameplayTag(AttachmentTagRootName, false);
	const FGameplayTagContainer AttachmentTags = AttachmentRootTag.IsValid()
		? UGameplayTagsManager::Get().RequestGameplayTagChildren(AttachmentRootTag)
		: FGameplayTagContainer();
	TMap<FGameplayTag, FTransform> AttachPoints;
	FWeaponMeshMergeParams Params;
	Params.Skeleton = BaseSkeletalMesh->GetSkeleton();
	Params.bSkeletonBefore = false;
	Params.bNeedsCpuAccess = false;
	// Walk Base -> Parts -> Attachments. Each later mesh overwrites what an earlier one
	// recorded, so the most specific source wins: a suppressor's MuzzleEndPoint beats the barrel's.
	// The base mesh must be element 0: the merge takes its reference skeleton wholesale.
	Params.MeshesToMerge.Add(BaseSkeletalMesh);
	Params.MeshTransforms.Add(FTransform::Identity);
	RecordMeshBones(BaseSkeletalMesh, FTransform::Identity, AttachmentTags, AttachPoints);
	for (const TPair<FGameplayTag, FWeaponPartSlot>& Pair : CurrentParts)
	{
		const UWeaponPartData* PartData = Pair.Value.PartData;
		if (!PartData || !PartData->PartMesh)
		{
			continue;
		}
		const FTransform PartOffset = GetPartOffset(BaseSkeletalMesh, PartData->PartMesh);
		Params.MeshesToMerge.Add(PartData->PartMesh);
		Params.MeshTransforms.Add(PartOffset);
		RecordMeshBones(PartData->PartMesh, PartOffset, AttachmentTags, AttachPoints);
	}
	const FReferenceSkeleton& BaseRefSkeleton = BaseSkeletalMesh->GetRefSkeleton();
	for (const TPair<FGameplayTag, FWeaponAttachmentSlot>& Pair : CurrentAttachments)
	{
		const UWeaponAttachmentData* AttachmentData = Pair.Value.AttachmentData;
		if (!AttachmentData || !AttachmentData->PartMesh)
		{
			continue;
		}
		const FTransform* FoundPoint = AttachPoints.Find(Pair.Key);
		if (!FoundPoint)
		{
			UE_LOG(LogTemp, Warning, TEXT("%s: nothing offers attachment point '%s'; '%s' not merged."),
				*GetName(), *Pair.Key.ToString(), *AttachmentData->GetName());
			continue;
		}
		// Copy, don't hold the pointer: RecordMeshBones below can add to AttachPoints,
		// and a TMap that grows invalidates pointers into it.
		const FTransform AttachPoint = *FoundPoint;
		// Vertices bind by bone name, and only base bones survive the merge. When the point
		// is a base bone (Magazine...), the attachment's root must share its name to ride it.
		const FName LeafName = GetTagLeafName(Pair.Key);
		const FReferenceSkeleton& AttachRefSkeleton = AttachmentData->PartMesh->GetRefSkeleton();
		if (BaseRefSkeleton.FindBoneIndex(LeafName) != INDEX_NONE
			&& AttachRefSkeleton.GetRawBoneNum() > 0
			&& AttachRefSkeleton.GetBoneName(0) != LeafName)
		{
			UE_LOG(LogTemp, Warning, TEXT("%s: '%s' root bone is '%s', not '%s' - it won't follow that bone's animation."),
				*GetName(), *AttachmentData->PartMesh->GetName(),
				*AttachRefSkeleton.GetBoneName(0).ToString(), *LeafName.ToString());
		}
		Params.MeshesToMerge.Add(AttachmentData->PartMesh);
		Params.MeshTransforms.Add(AttachPoint);
		RecordMeshBones(AttachmentData->PartMesh, AttachPoint, AttachmentTags, AttachPoints);
	}
	if (Params.MeshesToMerge.Num() <= 1)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: nothing to merge onto the base mesh."), *GetName());
		return;
	}
	USkeletalMesh* MergedMesh = UWeaponSKMMergingLibrary::MergeMeshesWithOffset(Params);
	if (!MergedMesh)
	{
		UE_LOG(LogTemp, Error, TEXT("%s: mesh merge failed."), *GetName());
		return;
	}
	// MergedMesh is a bare NewObject with no outer - it must be rooted in a UPROPERTY
	// or it gets collected on the next GC pass.
	CachedMergedMesh = MergedMesh;
	WeaponMesh->SetSkeletalMeshAsset(MergedMesh);
}



FTransform AWeaponMaster::GetPartOffset(const USkeletalMesh* BaseSkeletalMesh, const USkeletalMesh* PartMesh) const
{
	if (!BaseSkeletalMesh || !PartMesh)
	{
		return FTransform::Identity;
	}
	const FReferenceSkeleton& PartRefSkeleton = PartMesh->GetRefSkeleton();
	if (PartRefSkeleton.GetRawBoneNum() == 0)
	{
		return FTransform::Identity;
	}
	// Each part has a single bone whose name matches a bone on the base weapon.
	const FName AttachBoneName = PartRefSkeleton.GetBoneName(0);
	const FReferenceSkeleton& BaseRefSkeleton = BaseSkeletalMesh->GetRefSkeleton();
	const int32 BaseBoneIndex = BaseRefSkeleton.FindBoneIndex(AttachBoneName);
	if (BaseBoneIndex == INDEX_NONE)
	{
		UE_LOG(LogTemp, Error, TEXT("%s: part mesh '%s' has bone '%s', which does not exist on '%s'."),
			*GetName(), *PartMesh->GetName(), *AttachBoneName.ToString(), *BaseSkeletalMesh->GetName());
		return FTransform::Identity;
	}
	return FAnimationRuntime::GetComponentSpaceTransformRefPose(BaseRefSkeleton, BaseBoneIndex);
}

void AWeaponMaster::RecordMeshBones(const USkeletalMesh* Mesh, const FTransform& MeshToMerged,
	const FGameplayTagContainer& AttachmentTags, TMap<FGameplayTag, FTransform>& InOutAttachPoints)
{
	using namespace WeaponTagBoneUtils;
	if (!Mesh)
	{
		return;
	}
	const FReferenceSkeleton& RefSkeleton = Mesh->GetRefSkeleton();
	// The same transform this mesh's vertices are merged with, so every point stays glued
	// to the geometry it was authored on.
	auto ToMergedSpace = [&RefSkeleton, &MeshToMerged](const int32 BoneIndex)
	{
		return FAnimationRuntime::GetComponentSpaceTransformRefPose(RefSkeleton, BoneIndex) * MeshToMerged;
	};
	for (const FGameplayTag& Tag : AttachmentTags)
	{
		const int32 BoneIndex = FindBoneIndexForTag(RefSkeleton, Tag);
		if (BoneIndex != INDEX_NONE)
		{
			// TMap::Add replaces an existing key - the later mesh wins.
			InOutAttachPoints.Add(Tag, ToMergedSpace(BoneIndex));
		}
	}
	const int32 LeftHandIKIndex = RefSkeleton.FindBoneIndex(WeaponMasterBones::LeftHandIK);
	if (LeftHandIKIndex != INDEX_NONE)
	{
		LeftHandIKTransform = ToMergedSpace(LeftHandIKIndex);
	}
	const int32 MuzzleEndPointIndex = RefSkeleton.FindBoneIndex(WeaponMasterBones::MuzzleEndPoint);
	if (MuzzleEndPointIndex != INDEX_NONE)
	{
		MuzzleEndPointTransform = ToMergedSpace(MuzzleEndPointIndex);
	}
}


#if WITH_EDITOR
namespace WeaponMasterEditor
{
	static uint64 LastPartsNotifyFrame = 0;
	static uint64 LastAttachmentsNotifyFrame = 0;
	static void ShowRebuildNotification(uint64& LastFrame, const FText& Message, const TArray<FString>& Details, bool bSuccess)
	{
		if (!GIsEditor || IsRunningCommandlet() || FApp::IsUnattended())
		{
			return;
		}
		if (GFrameCounter == LastFrame)
		{
			return;
		}
		LastFrame = GFrameCounter;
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
void AWeaponMaster::RebuildCurrentPartsFromIdentity()
{
	using namespace WeaponMasterEditor;
	TArray<FGameplayTag> PreviousKeys;
	CurrentParts.GenerateKeyArray(PreviousKeys);
	Modify();
	CurrentParts.Reset();
	if (!BaseIdentity)
	{
		MarkPackageDirty();
		ShowRebuildNotification(LastPartsNotifyFrame,
			LOCTEXT("PartsClearedNoIdentity", "Current Parts cleared - no Base Identity assigned"),
			{}, false);
		return;
	}
	for (const FGameplayTag& Tag : BaseIdentity->GetNecessaryParts())
	{
		// An empty tag is an unfilled row on the identity, not a slot.
		if (Tag.IsValid())
		{
			CurrentParts.Add(Tag, FWeaponPartSlot());
		}
	}
	// Stable order, so re-running produces no spurious Blueprint diff.
	CurrentParts.KeySort([](const FGameplayTag& A, const FGameplayTag& B) { return A < B; });
	TArray<FString> Changes;
	for (const TPair<FGameplayTag, FWeaponPartSlot>& Pair : CurrentParts)
	{
		if (!PreviousKeys.Contains(Pair.Key))
		{
			Changes.Add(FString::Printf(TEXT("+ %s"), *Pair.Key.ToString()));
		}
	}
	for (const FGameplayTag& Tag : PreviousKeys)
	{
		if (!CurrentParts.Contains(Tag))
		{
			Changes.Add(FString::Printf(TEXT("- %s"), *Tag.ToString()));
		}
	}
	MarkPackageDirty();
	ShowRebuildNotification(LastPartsNotifyFrame,
		FText::Format(LOCTEXT("PartsRebuilt", "{0} part slot(s) from '{1}'"),
			FText::AsNumber(CurrentParts.Num()),
			FText::FromString(BaseIdentity->GetName())),
		Changes, true);
}

void AWeaponMaster::RebuildCurrentAttachmentsFromMeshes()
{
	using namespace WeaponMasterEditor;
	using namespace WeaponTagBoneUtils;
	// Keep the whole slots map, not just the keys: a rebuild triggered by an unrelated
	// part edit must not discard AttachmentData already assigned to surviving slots.
	const TMap<FGameplayTag, FWeaponAttachmentSlot> PreviousSlots = CurrentAttachments;
	Modify();
	CurrentAttachments.Reset();
	const FGameplayTag RootTag = FGameplayTag::RequestGameplayTag(AttachmentTagRootName, false);
	if (!BaseIdentity || !RootTag.IsValid())
	{
		if (!PreviousSlots.IsEmpty())
		{
			MarkPackageDirty();
		}
		return;
	}
	const FGameplayTagContainer AttachmentTags = UGameplayTagsManager::Get().RequestGameplayTagChildren(RootTag);
	// The base mesh first, then every assigned part mesh - a handguard can introduce
	// rail slots the bare receiver doesn't have.
	TArray<const USkeletalMesh*> MeshesToScan;
	MeshesToScan.Add(BaseIdentity->BaseMesh);
	for (const TPair<FGameplayTag, FWeaponPartSlot>& Pair : CurrentParts)
	{
		if (const UWeaponPartData* PartData = Pair.Value.PartData)
		{
			MeshesToScan.Add(PartData->PartMesh);
		}
	}
	for (const USkeletalMesh* Mesh : MeshesToScan)
	{
		if (!Mesh)
		{
			continue;
		}
		const FReferenceSkeleton& RefSkeleton = Mesh->GetRefSkeleton();
		for (const FGameplayTag& Tag : AttachmentTags)
		{
			// First mesh to offer a slot wins; a later part can't claim one twice.
			if (!CurrentAttachments.Contains(Tag) && DoesBoneMatchTag(RefSkeleton, Tag))
			{
				// FindRef gives a default slot when this tag is new.
				CurrentAttachments.Add(Tag, PreviousSlots.FindRef(Tag));
			}
		}
	}
	// Stable order, so re-running produces no spurious Blueprint diff.
	CurrentAttachments.KeySort([](const FGameplayTag& A, const FGameplayTag& B) { return A < B; });
	TArray<FString> Added;
	TArray<FString> Removed;
	for (const TPair<FGameplayTag, FWeaponAttachmentSlot>& Pair : CurrentAttachments)
	{
		if (!PreviousSlots.Contains(Pair.Key))
		{
			Added.Add(Pair.Key.ToString());
		}
	}
	for (const TPair<FGameplayTag, FWeaponAttachmentSlot>& Pair : PreviousSlots)
	{
		if (!CurrentAttachments.Contains(Pair.Key))
		{
			Removed.Add(Pair.Key.ToString());
		}
	}
	// A rebuild that lands on the same slot set is a no-op worth staying quiet about.
	if (Added.IsEmpty() && Removed.IsEmpty())
	{
		return;
	}
	MarkPackageDirty();
	TArray<FString> Details;
	Details.Reserve(Added.Num() + Removed.Num());
	for (const FString& Tag : Added)
	{
		Details.Add(FString::Printf(TEXT("+ %s"), *Tag));
	}
	for (const FString& Tag : Removed)
	{
		Details.Add(FString::Printf(TEXT("- %s"), *Tag));
	}
	FText Message;
	if (Removed.IsEmpty())
	{
		Message = FText::Format(LOCTEXT("AttachmentsAdded", "{0} attachment slot(s) added"),
			FText::AsNumber(Added.Num()));
	}
	else if (Added.IsEmpty())
	{
		Message = FText::Format(LOCTEXT("AttachmentsRemoved", "{0} attachment slot(s) removed"),
			FText::AsNumber(Removed.Num()));
	}
	else
	{
		Message = FText::Format(LOCTEXT("AttachmentsChanged", "{0} attachment slot(s) added, {1} removed"),
			FText::AsNumber(Added.Num()),
			FText::AsNumber(Removed.Num()));
	}
	ShowRebuildNotification(LastAttachmentsNotifyFrame, Message, Details, true);
}

void AWeaponMaster::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	const FName MemberName = PropertyChangedEvent.GetMemberPropertyName();
	if (MemberName == GET_MEMBER_NAME_CHECKED(AWeaponMaster, BaseIdentity))
	{
		// Parts first: the attachment scan reads the part meshes they point at.
		RebuildCurrentPartsFromIdentity();
		RebuildCurrentAttachmentsFromMeshes();
	}
	else if (MemberName == GET_MEMBER_NAME_CHECKED(AWeaponMaster, CurrentParts))
	{
		RebuildCurrentAttachmentsFromMeshes();
	}
}
#endif // WITH_EDITOR

#undef LOCTEXT_NAMESPACE




