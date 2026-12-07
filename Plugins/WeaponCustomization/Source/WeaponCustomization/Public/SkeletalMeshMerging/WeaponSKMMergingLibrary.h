#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SkeletalMeshMerge.h"
#include "WeaponSKMMergingLibrary.generated.h"
class USkeletalMesh;
class USkeleton;
/**
* Parameters for a weapon mesh merge. Index 0 of MeshesToMerge is the base mesh and
* defines the merged reference skeleton.
*/
USTRUCT(BlueprintType)
struct WEAPONCUSTOMIZATION_API FWeaponMeshMergeParams
{
	GENERATED_BODY()
	// The list of skeletal meshes to merge. Index 0 is the base mesh.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = WeaponMeshMerge)
	TArray<TObjectPtr<USkeletalMesh>> MeshesToMerge;
	// Per-mesh component-space offset, parallel to MeshesToMerge.
	// Entry 0 (the base mesh) is ignored. Missing entries are treated as identity.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = WeaponMeshMerge)
	TArray<FTransform> MeshTransforms;
	// An optional array to map sections from the source meshes to merged section entries.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = WeaponMeshMerge)
	TArray<FSkelMeshMergeSectionMapping> MeshSectionMappings;
	// An optional array to transform the UVs in each mesh.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = WeaponMeshMerge)
	TArray<FSkelMeshMergeMeshUVTransforms> UVTransformsPerMesh;
	// The number of high LODs to remove from input meshes.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = WeaponMeshMerge)
	int32 StripTopLODs = 0;
	// Whether the resulting mesh needs CPU access (e.g. for spawning particle effects).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = WeaponMeshMerge)
	bool bNeedsCpuAccess = false;
	// Skeleton that will be used for the merged mesh. Leave empty to use the generated one.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = WeaponMeshMerge)
	TObjectPtr<USkeleton> Skeleton = nullptr;
	// Assign the skeleton before the merge rather than after.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = WeaponMeshMerge)
	bool bSkeletonBefore = false;
};
/**
* Skeletal mesh merging for weapon parts. Each part's geometry is offset to the
* component-space position its attach bone occupies in the base mesh.
*/
UCLASS()
class WEAPONCUSTOMIZATION_API UWeaponSKMMergingLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	/**
	* Merges the given meshes into a single mesh, offsetting each source mesh's geometry by
	* the matching entry in Params.MeshTransforms.
	* @return The merged mesh, or nullptr if the merge failed.
	*/
	UFUNCTION(BlueprintCallable, Category = "Weapon Mesh Merge", meta = (UnsafeDuringActorConstruction = "true"))
	static USkeletalMesh* MergeMeshesWithOffset(const FWeaponMeshMergeParams& Params);
};