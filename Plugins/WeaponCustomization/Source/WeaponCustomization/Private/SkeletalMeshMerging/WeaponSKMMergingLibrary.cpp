#include "SkeletalMeshMerging/WeaponSKMMergingLibrary.h"
#include "SkeletalMeshMerging/WeaponSkeletalMeshMerge.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/Skeleton.h"
DEFINE_LOG_CATEGORY_STATIC(LogWeaponMeshMerge, Log, All);
USkeletalMesh* UWeaponSKMMergingLibrary::MergeMeshesWithOffset(const FWeaponMeshMergeParams& Params)
{
	// Filter nulls out of both lists together so they stay index-aligned.
	TArray<USkeletalMesh*> MeshesToMergeCopy;
	TArray<FTransform> TransformsCopy;
	MeshesToMergeCopy.Reserve(Params.MeshesToMerge.Num());
	TransformsCopy.Reserve(Params.MeshesToMerge.Num());
	for (int32 MeshIdx = 0; MeshIdx < Params.MeshesToMerge.Num(); ++MeshIdx)
	{
		USkeletalMesh* Mesh = Params.MeshesToMerge[MeshIdx];
		if (!Mesh)
		{
			continue;
		}
		MeshesToMergeCopy.Add(Mesh);
		TransformsCopy.Add(Params.MeshTransforms.IsValidIndex(MeshIdx)
			? Params.MeshTransforms[MeshIdx]
			: FTransform::Identity);
	}
	if (MeshesToMergeCopy.Num() <= 1)
	{
		UE_LOG(LogWeaponMeshMerge, Warning,
			TEXT("Must provide multiple valid Skeletal Meshes in order to perform a merge."));
		return nullptr;
	}
	// The first mesh defines the merged reference skeleton, so it is never offset.
	TransformsCopy[0] = FTransform::Identity;
	const EMeshBufferAccess BufferAccess = Params.bNeedsCpuAccess
		? EMeshBufferAccess::ForceCPUAndGPU
		: EMeshBufferAccess::Default;
	USkeletalMesh* MergedMesh = NewObject<USkeletalMesh>();
	if (Params.Skeleton && Params.bSkeletonBefore)
	{
		MergedMesh->SetSkeleton(Params.Skeleton);
	}
	FSkelMeshMergeUVTransformMapping Mapping;
	Mapping.UVTransformsPerMesh = Params.UVTransformsPerMesh;
	FWeaponSkeletalMeshMerge Merger(
		MergedMesh,
		MeshesToMergeCopy,
		Params.MeshSectionMappings,
		Params.StripTopLODs,
		BufferAccess,
		&Mapping,
		&TransformsCopy);
	if (!Merger.DoMerge())
	{
		UE_LOG(LogWeaponMeshMerge, Warning, TEXT("Weapon mesh merge failed."));
		return nullptr;
	}
	if (Params.Skeleton && !Params.bSkeletonBefore)
	{
		MergedMesh->SetSkeleton(Params.Skeleton);
	}
	return MergedMesh;
}