#pragma once


#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "GameFramework/Actor.h"
#include "Data/WeaponPartSlot.h"
#include "WeaponMaster.generated.h"

class UWeaponAttachmentData;
class UWeaponBaseIdentity;
class UWeaponPartData;

UCLASS(PrioritizeCategories = ("Customization"), HideCategories = ("Replication","Rendering","ActorTick","Actor","Input","Physics","Events","WorldPartition","LevelInstance","DataLayers","Cooking","Collision","HLOD"))
class AWeaponMaster : public AActor
{
	GENERATED_BODY()
	
public:	
	
	AWeaponMaster();
	
	virtual void Tick(float DeltaSeconds) override;
	
	/** Merged-mesh component space. Identity until a merged mesh provides the bone. */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	FTransform GetLeftHandIKTransform() const { return LeftHandIKTransform; }
	UFUNCTION(BlueprintPure, Category = "Weapon")
	FTransform GetMuzzleEndPointTransform() const { return MuzzleEndPointTransform; }

protected:
	
	virtual void BeginPlay() override;
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite)
	TObjectPtr<USkeletalMeshComponent> WeaponMesh;

private:
	
	
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	/** Clears CurrentParts and recreates one empty slot per BaseIdentity necessary-part tag. */
	void RebuildCurrentPartsFromIdentity();
	/** Rebuilds CurrentAttachments from attachment-named bones on the base mesh and every assigned part mesh. */
	void RebuildCurrentAttachmentsFromMeshes();
#endif
	
	UPROPERTY(EditDefaultsOnly, Category = "Customization", meta = (AssetViewSettingsName = "WeaponBaseIdentityPicker"))
	TObjectPtr<UWeaponBaseIdentity> BaseIdentity;
	
	UPROPERTY(EditDefaultsOnly, EditFixedSize, Category = "Customization", meta = (Categories = "Weapon.Part", ForceInlineRow))
	TMap<FGameplayTag, FWeaponPartSlot> CurrentParts;
	
	UPROPERTY(EditDefaultsOnly, EditFixedSize, Category = "Customization", meta = (Categories = "Weapon.Attachment", ForceInlineRow))
	TMap<FGameplayTag, FWeaponAttachmentSlot> CurrentAttachments;
	
	float CurrentAmmo;
	float MaxAmmo;
	float CurrentAimFOV;
	float FinalReloadSpeed;
	float FinalRechamberSpeed;
	float FinalHolsterTime;
	float FinalFireRate;
	
	FGameplayTag CurrentFireMode;
	
	FTransform MuzzleEndPointTransform;
	FTransform LeftHandIKTransform;
	
	bool bHasLightAttachment;
	bool bHasLaserAttachment;
	
	void MergeMeshes();
	
	FTransform GetPartOffset(const USkeletalMesh* BaseSkeletalMesh, const USkeletalMesh* PartMesh) const;
	
	/**
	 * Records the merge-relevant bones of one source mesh, moved into merged space with the
	 * same transform its vertices are merged with. Later meshes overwrite earlier ones.
	 */
	void RecordMeshBones(const USkeletalMesh* Mesh, const FTransform& MeshToMerged,
		const FGameplayTagContainer& AttachmentTags, TMap<FGameplayTag, FTransform>& InOutAttachPoints);
	
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMesh> CachedMergedMesh;
	
	int32 DebugLODIndex = 0;
	
	void DrawLODBones() const;
	bool bDrawLODBones = false;
	bool bDebugUsePredictedLOD = true;
	
	
};
