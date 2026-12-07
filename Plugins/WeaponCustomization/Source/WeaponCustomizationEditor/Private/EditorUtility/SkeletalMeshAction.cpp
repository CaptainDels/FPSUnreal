#include "WeaponCustomizationEditor/Public/EditorUtility/SkeletalMeshAction.h"

#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshLODSettings.h"
#include "Materials/MaterialInterface.h"
#include "SkeletalMeshEditorSubsystem.h"
#include "SkeletonModifier.h"
#include "Engine/SkeletalMeshSocket.h"
#include "IMeshReductionInterfaces.h"
#include "Animation/Skeleton.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "MeshDescription.h"
#include "ScopedTransaction.h"
#include "SkeletalMeshAttributes.h"
#include "Subsystems/EditorAssetSubsystem.h"


USkeletalMeshAction::USkeletalMeshAction()
{
	SupportedClasses.Add(USkeletalMesh::StaticClass());
}

void USkeletalMeshAction::ApplyLODSettingsAndGenerate(const FAssetData& SelectedAsset, USkeletalMeshLODSettings* LODSettings)
{
	USkeletalMesh* Mesh = Cast<USkeletalMesh>(SelectedAsset.GetAsset());
	if (!Mesh)
	{
		UE_LOG(LogTemp, Error, TEXT("%s is not a Skeletal Mesh."), *SelectedAsset.AssetName.ToString());
		return;
	}
	// RegenerateLOD returns true even when nothing can be reduced, so check the reducer ourselves.
	IMeshReductionModule& ReductionModule = FModuleManager::Get().LoadModuleChecked<IMeshReductionModule>("MeshReductionInterface");
	const IMeshReduction* MeshReduction = ReductionModule.GetSkeletalMeshReductionInterface();
	if (!MeshReduction || !MeshReduction->IsSupported())
	{
		UE_LOG(LogTemp, Error, TEXT("%s: no skeletal mesh reduction available. Enable the Skeletal Mesh Simplifier plugin."),
			*Mesh->GetName());
		return;
	}
	Mesh->Modify();
	// Assigning also pushes the group settings onto whatever LODs currently exist.
	if (LODSettings)
	{
		Mesh->SetLODSettings(LODSettings);
	}
	const USkeletalMeshLODSettings* Settings = Mesh->GetLODSettings();
	if (!Settings)
	{
		UE_LOG(LogTemp, Error, TEXT("%s has no LOD Settings assigned, and none was provided."), *Mesh->GetName());
		return;
	}
	const int32 DesiredLODCount = Settings->GetNumberOfSettings();
	if (DesiredLODCount <= 0)
	{
		UE_LOG(LogTemp, Error, TEXT("%s: LOD Settings '%s' has no LOD groups."),
			*Mesh->GetName(), *Settings->GetName());
		return;
	}
	const int32 CurrentLODCount = Mesh->GetLODNum();
	// Pass 1: create (or trim to) the right number of LOD slots. New LODs get default
	// reduction settings, because the group settings can't reach slots that don't exist yet.
	USkeletalMeshEditorSubsystem::RegenerateLOD(Mesh, DesiredLODCount);
	// Now the slots exist, so this reaches all of them.
	const int32 AppliedCount = Settings->SetLODSettingsToMesh(Mesh);
	// Pass 2: rebuild every LOD above 0 against the settings we just pushed in. Without
	// bRegenerateEvenIfImported, LODs the engine has flagged as imported are silently skipped.
	USkeletalMeshEditorSubsystem::RegenerateLOD(Mesh, DesiredLODCount, /*bRegenerateEvenIfImported*/ true);
	Mesh->PostEditChange();
	Mesh->MarkPackageDirty();
	UE_LOG(LogTemp, Log, TEXT("%s: LODs %d -> %d, applied %d group settings from '%s'."),
		*Mesh->GetName(), CurrentLODCount, DesiredLODCount, AppliedCount, *Settings->GetName());
}

void USkeletalMeshAction::ConvertSocketsToBones(const FAssetData& SelectedAsset)
{
	USkeletalMesh* Mesh = Cast<USkeletalMesh>(SelectedAsset.GetAsset());
	if (!Mesh)
	{
		UE_LOG(LogTemp, Error, TEXT("%s is not a Skeletal Mesh."), *SelectedAsset.AssetName.ToString());
		return;
	}
	if (Mesh->NumSockets() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: no sockets to convert."), *Mesh->GetName());
		return;
	}
	FScopedTransaction Transaction(NSLOCTEXT("WeaponCustomization", "ConvertSocketsToBones", "Convert sockets to bones"));
	USkeletonModifier* Modifier = NewObject<USkeletonModifier>();
	if (!Modifier->SetSkeletalMesh(Mesh))
	{
		UE_LOG(LogTemp, Error, TEXT("%s: SkeletonModifier refused this mesh."), *Mesh->GetName());
		return;
	}
	const TSet<FName> ExistingBones(Modifier->GetAllBoneNames());
	// NumSockets() spans mesh sockets AND skeleton sockets, so a socket present on
	// both (shown as "[Mesh]" in the skeleton tree) is enumerated twice.
	TSet<FName> SeenSockets;
	TArray<FName> BoneNames;
	TArray<FName> ParentNames;
	TArray<FTransform> Transforms;
	for (int32 Index = 0; Index < Mesh->NumSockets(); ++Index)
	{
		const USkeletalMeshSocket* Socket = Mesh->GetSocketByIndex(Index);
		if (!Socket)
		{
			continue;
		}
		const FName SocketName = Socket->SocketName;
		const FName ParentBone = Socket->BoneName;
		if (SeenSockets.Contains(SocketName))
		{
			continue;
		}
		SeenSockets.Add(SocketName);
		if (ExistingBones.Contains(SocketName))
		{
			UE_LOG(LogTemp, Warning, TEXT("%s: skipping '%s', a bone already carries that name."),
				*Mesh->GetName(), *SocketName.ToString());
			continue;
		}
		if (!ExistingBones.Contains(ParentBone))
		{
			UE_LOG(LogTemp, Warning, TEXT("%s: skipping '%s', parent bone '%s' is missing."),
				*Mesh->GetName(), *SocketName.ToString(), *ParentBone.ToString());
			continue;
		}
		// A zeroed scale on a socket means "unset"; treat it as identity.
		FVector Scale = Socket->RelativeScale;
		if (Scale.IsNearlyZero())
		{
			Scale = FVector::OneVector;
		}
		BoneNames.Add(SocketName);
		ParentNames.Add(ParentBone);
		Transforms.Emplace(Socket->RelativeRotation, Socket->RelativeLocation, Scale);
	}
	if (BoneNames.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: no convertible socket."), *Mesh->GetName());
		return;
	}
	// Free the names before the bones claim them.
	for (const FName& BoneName : BoneNames)
	{
		if (!USkeletalMeshEditorSubsystem::RemoveSocket(Mesh, BoneName))
		{
			UE_LOG(LogTemp, Warning, TEXT("%s: could not remove socket '%s'."),
				*Mesh->GetName(), *BoneName.ToString());
		}
	}
	if (!Modifier->AddBones(BoneNames, ParentNames, Transforms))
	{
		UE_LOG(LogTemp, Error, TEXT("%s: AddBones failed."), *Mesh->GetName());
		return;
	}
	if (!Modifier->CommitSkeletonToSkeletalMesh())
	{
		UE_LOG(LogTemp, Error, TEXT("%s: commit failed."), *Mesh->GetName());
		return;
	}
	UE_LOG(LogTemp, Log, TEXT("%s: converted %d socket(s) to bones."), *Mesh->GetName(), BoneNames.Num());
	if (bSaveAssets)
	{
		if (UEditorAssetSubsystem* AssetSubsystem = GEditor->GetEditorSubsystem<UEditorAssetSubsystem>())
		{
			AssetSubsystem->SaveLoadedAsset(Mesh, /*bOnlyIfIsDirty*/ false);
			if (USkeleton* Skeleton = Mesh->GetSkeleton())
			{
				AssetSubsystem->SaveLoadedAsset(Skeleton, /*bOnlyIfIsDirty*/ false);
			}
		}
	}
}

void USkeletalMeshAction::AddBoneAtBone(const FAssetData& SelectedAsset, FName SourceBone, FName NewBoneName,
	FName NewBoneParent)
{
	USkeletalMesh* Mesh = Cast<USkeletalMesh>(SelectedAsset.GetAsset());
	if (!Mesh)
	{
		UE_LOG(LogTemp, Error, TEXT("%s is not a Skeletal Mesh."), *SelectedAsset.AssetName.ToString());
		return;
	}
	if (SourceBone.IsNone() || NewBoneName.IsNone())
	{
		UE_LOG(LogTemp, Error, TEXT("%s: SourceBone and NewBoneName are both required."), *Mesh->GetName());
		return;
	}
	FScopedTransaction Transaction(NSLOCTEXT("WeaponCustomization", "AddBoneAtBone", "Add bone at bone"));
	USkeletonModifier* Modifier = NewObject<USkeletonModifier>();
	if (!Modifier->SetSkeletalMesh(Mesh))
	{
		UE_LOG(LogTemp, Error, TEXT("%s: SkeletonModifier refused this mesh."), *Mesh->GetName());
		return;
	}
	const TSet<FName> ExistingBones(Modifier->GetAllBoneNames());
	if (!ExistingBones.Contains(SourceBone))
	{
		UE_LOG(LogTemp, Error, TEXT("%s: no bone named '%s'."), *Mesh->GetName(), *SourceBone.ToString());
		return;
	}
	if (ExistingBones.Contains(NewBoneName))
	{
		// AddBone asserts on a duplicate name rather than failing gracefully.
		UE_LOG(LogTemp, Error, TEXT("%s: a bone named '%s' already exists."), *Mesh->GetName(), *NewBoneName.ToString());
		return;
	}
	// Default to SourceBone's parent, so the new bone lands as a sibling in the same place.
	const FName ParentBone = NewBoneParent.IsNone() ? Modifier->GetParentName(SourceBone) : NewBoneParent;
	if (ParentBone.IsNone())
	{
		UE_LOG(LogTemp, Error, TEXT("%s: '%s' is the root; give an explicit NewBoneParent."),
			*Mesh->GetName(), *SourceBone.ToString());
		return;
	}
	if (!ExistingBones.Contains(ParentBone))
	{
		UE_LOG(LogTemp, Error, TEXT("%s: no parent bone named '%s'."), *Mesh->GetName(), *ParentBone.ToString());
		return;
	}
	// AddBone takes a transform local to the parent, so convert from component space.
	const FTransform SourceCS = Modifier->GetBoneTransform(SourceBone, /*bGlobal*/ true);
	const FTransform ParentCS = Modifier->GetBoneTransform(ParentBone, /*bGlobal*/ true);
	const FTransform LocalTransform = SourceCS.GetRelativeTransform(ParentCS);
	if (!Modifier->AddBone(NewBoneName, ParentBone, LocalTransform))
	{
		UE_LOG(LogTemp, Error, TEXT("%s: AddBone failed."), *Mesh->GetName());
		return;
	}
	if (!Modifier->CommitSkeletonToSkeletalMesh())
	{
		UE_LOG(LogTemp, Error, TEXT("%s: commit failed."), *Mesh->GetName());
		return;
	}
	UE_LOG(LogTemp, Log, TEXT("%s: added '%s' under '%s' at '%s'."),
		*Mesh->GetName(), *NewBoneName.ToString(), *ParentBone.ToString(), *SourceBone.ToString());
	if (bSaveAssets)
	{
		if (UEditorAssetSubsystem* AssetSubsystem = GEditor->GetEditorSubsystem<UEditorAssetSubsystem>())
		{
			AssetSubsystem->SaveLoadedAsset(Mesh, /*bOnlyIfIsDirty*/ false);
			if (USkeleton* Skeleton = Mesh->GetSkeleton())
			{
				AssetSubsystem->SaveLoadedAsset(Skeleton, /*bOnlyIfIsDirty*/ false);
			}
		}
	}
}

void USkeletalMeshAction::RenameRootBone(const FAssetData& SelectedAsset, FName NewRootName)
{
	USkeletalMesh* Mesh = Cast<USkeletalMesh>(SelectedAsset.GetAsset());
	if (!Mesh)
	{
		UE_LOG(LogTemp, Error, TEXT("%s is not a Skeletal Mesh."), *SelectedAsset.AssetName.ToString());
		return;
	}
	if (NewRootName.IsNone())
	{
		UE_LOG(LogTemp, Error, TEXT("%s: NewRootName is empty."), *Mesh->GetName());
		return;
	}
	const FReferenceSkeleton& CurrentRefSkeleton = Mesh->GetRefSkeleton();
	if (CurrentRefSkeleton.GetRawBoneNum() == 0)
	{
		UE_LOG(LogTemp, Error, TEXT("%s has no bones."), *Mesh->GetName());
		return;
	}
	const FName OldRootName = CurrentRefSkeleton.GetBoneName(0);
	if (OldRootName == NewRootName)
	{
		UE_LOG(LogTemp, Log, TEXT("%s: root is already '%s'."), *Mesh->GetName(), *NewRootName.ToString());
		return;
	}
	if (CurrentRefSkeleton.FindRawBoneIndex(NewRootName) != INDEX_NONE)
	{
		UE_LOG(LogTemp, Error, TEXT("%s: another bone is already named '%s'."), *Mesh->GetName(), *NewRootName.ToString());
		return;
	}
	USkeleton* Skeleton = Mesh->GetSkeleton();
	if (!Skeleton)
	{
		UE_LOG(LogTemp, Error, TEXT("%s has no skeleton asset."), *Mesh->GetName());
		return;
	}
	// A different root can't be merged into the existing bone tree, so the skeleton asset gets
	// rebuilt from this mesh - which is only safe if no other mesh uses it.
	TArray<FString> OtherMeshes;
	{
		IAssetRegistry& AssetRegistry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get();
		TArray<FName> Referencers;
		AssetRegistry.GetReferencers(Skeleton->GetPackage()->GetFName(), Referencers);
		for (const FName& PackageName : Referencers)
		{
			if (PackageName == Mesh->GetPackage()->GetFName())
			{
				continue;
			}
			TArray<FAssetData> Assets;
			AssetRegistry.GetAssetsByPackageName(PackageName, Assets);
			for (const FAssetData& Asset : Assets)
			{
				if (Asset.IsInstanceOf(USkeletalMesh::StaticClass()))
				{
					OtherMeshes.Add(Asset.AssetName.ToString());
				}
			}
		}
	}
	if (!OtherMeshes.IsEmpty())
	{
		UE_LOG(LogTemp, Error, TEXT("%s: skeleton '%s' is shared with %s - skipped."),
			*Mesh->GetName(), *Skeleton->GetName(), *FString::Join(OtherMeshes, TEXT(", ")));
		return;
	}
	FScopedTransaction Transaction(NSLOCTEXT("WeaponCustomization", "RenameRootBone", "Rename root bone"));
	Mesh->Modify();
	Skeleton->Modify();
	// 1. The reference skeleton the mesh renders with.
	FReferenceSkeleton NewRefSkeleton = CurrentRefSkeleton;
	{
		FReferenceSkeletonModifier Modifier(NewRefSkeleton, nullptr);
		Modifier.Rename(OldRootName, NewRootName);
	}
	Mesh->SetRefSkeleton(NewRefSkeleton);
	// 2. The skeleton asset, rebuilt from the renamed mesh.
	Skeleton->RecreateBoneTree(Mesh);
	// 3. Every LOD with source data carries its own bone names; a rebuild from a stale
	//    mesh description would bring the old name back.
	for (int32 LODIndex = 0; LODIndex < Mesh->GetLODNum(); ++LODIndex)
	{
		if (!Mesh->HasMeshDescription(LODIndex))
		{
			continue;
		}
		Mesh->ModifyMeshDescription(LODIndex);
		FMeshDescription* MeshDescription = Mesh->GetMeshDescription(LODIndex);
		if (!MeshDescription)
		{
			continue;
		}
		FSkeletalMeshAttributes Attributes(*MeshDescription);
		if (!Attributes.HasBones())
		{
			continue;
		}
		FSkeletalMeshAttributes::FBoneNameAttributesRef BoneNames = Attributes.GetBoneNames();
		for (const FBoneID BoneID : Attributes.Bones().GetElementIDs())
		{
			if (BoneNames.Get(BoneID) == OldRootName)
			{
				BoneNames.Set(BoneID, NewRootName);
			}
		}
		Mesh->CommitMeshDescription(LODIndex);
	}
	// 4. Sockets parented to the old root - the static mesh converter binds every carried-over
	//    socket to the root, so converted meshes usually have some.
	auto RetargetSockets = [OldRootName, NewRootName](const TArray<USkeletalMeshSocket*>& Sockets)
	{
		for (USkeletalMeshSocket* Socket : Sockets)
		{
			if (Socket && Socket->BoneName == OldRootName)
			{
				Socket->Modify();
				Socket->BoneName = NewRootName;
			}
		}
	};
	RetargetSockets(Mesh->GetMeshOnlySocketList());
	RetargetSockets(Skeleton->Sockets);
	Mesh->RebuildSocketMap();
	Mesh->PostEditChange();
	Mesh->MarkPackageDirty();
	Skeleton->MarkPackageDirty();
	UE_LOG(LogTemp, Log, TEXT("%s: root '%s' -> '%s'."), *Mesh->GetName(), *OldRootName.ToString(), *NewRootName.ToString());
	if (bSaveAssets)
	{
		if (UEditorAssetSubsystem* AssetSubsystem = GEditor->GetEditorSubsystem<UEditorAssetSubsystem>())
		{
			AssetSubsystem->SaveLoadedAsset(Mesh, /*bOnlyIfIsDirty*/ false);
			AssetSubsystem->SaveLoadedAsset(Skeleton, /*bOnlyIfIsDirty*/ false);
		}
	}
}




