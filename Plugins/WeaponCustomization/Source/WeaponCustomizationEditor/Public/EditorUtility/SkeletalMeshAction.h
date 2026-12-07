#pragma once
#include "CoreMinimal.h"
#include "AssetActionUtility.h"
#include "SkeletalMeshAction.generated.h"
enum class EWeaponMaterialVariant : uint8;
class USkeletalMeshLODSettings;
class UMaterialInterface;
UCLASS()
class USkeletalMeshAction : public UAssetActionUtility
{
	GENERATED_BODY()
public:
	USkeletalMeshAction();
	
	/**
	 * Assigns the given LOD Settings to the mesh, grows its LOD count to match the
	 * number of LOD groups, then regenerates the LODs using those settings.
	 * Leave LODSettings empty to use whatever is already assigned to the mesh.
	 */
	UFUNCTION(CallInEditor, Category = "Skeletal Mesh LODs")
	void ApplyLODSettingsAndGenerate(const FAssetData& SelectedAsset, USkeletalMeshLODSettings* LODSettings);
	
	UPROPERTY(EditDefaultsOnly, Category = "Sockets")
	bool bSaveAssets = true;
	/** Converts every socket on the mesh into a bone parented to the socket's bone, then removes the socket. */
	UFUNCTION(CallInEditor, Category = "Skeletal Mesh Sockets")
	void ConvertSocketsToBones(const FAssetData& SelectedAsset);
	
	UFUNCTION(CallInEditor, Category = "Skeletal Mesh Bones")
	void AddBoneAtBone(const FAssetData& SelectedAsset, FName SourceBone, FName NewBoneName, FName NewBoneParent);
	
	/**
	 * Renames the root bone of each selected mesh to NewRootName. Updates the mesh
	 * descriptions, sockets parented to the root, and the mesh's own skeleton asset.
	 */
	UFUNCTION(CallInEditor, Category = "Skeletal Mesh Bones")
	void RenameRootBone(const FAssetData& SelectedAsset, FName NewRootName);

private:
	
	
	
	
	
	
	
	
	
	
	
	
};