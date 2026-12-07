#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"   // UPrimaryDataAsset: base class
#include "FPSWeaponVisualData.generated.h"

class UAnimInstance;
class UFPSWeaponAnimTable;
class USkeletalMesh;
class UStaticMesh;

/** How a weapon looks: meshes, its own AnimBP and animation table, attachment, spare magazine. Shareable between weapons. */
UCLASS(BlueprintType, Const)
class FPSGAME_API UFPSWeaponVisualData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Mesh held by the character. First person: on the arms' "Weapon" socket. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mesh")
	TObjectPtr<USkeletalMesh> WeaponMesh;

	/** Optional lighter mesh for the third-person body (others see it). Empty = WeaponMesh (its LODs do the work). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mesh")
	TObjectPtr<USkeletalMesh> ThirdPersonWeaponMesh;

	/** Fine-tuning relative to the "Weapon" socket of the first-person arms. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mesh")
	FTransform FirstPersonAttachOffset;

	/** Fine-tuning relative to the "Weapon" socket of the third-person body. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mesh")
	FTransform ThirdPersonAttachOffset;

	/** AnimBP of the weapon mesh: a child (or template) of FPSWeaponAnimInstance. Empty = no animation. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TSubclassOf<UAnimInstance> WeaponAnimClass;

	/** The weapon mesh's sequences (magazine, bolt, slide…), played by WeaponAnimClass in sync with the arms. Empty = rest pose only. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<const UFPSWeaponAnimTable> AnimTable;

	/** Spare magazine shown on the first-person weapon's spare magazine bone during the reload
	 *  (Spare Magazine window of the arms' reload sequence). Empty = none. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reload")
	TObjectPtr<UStaticMesh> SpareMagazineMesh;

	/** Bone or socket of the first-person WEAPON mesh the spare magazine follows (the weapon's reload sequence animates it). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reload")
	FName SpareMagazineSocket = TEXT("MagazineSpare");

	/** Fine-tuning relative to that bone (the bone's pivot vs the Static Mesh's). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reload")
	FTransform SpareMagazineOffset;

	const USkeletalMesh* GetThirdPersonMesh() const { return ThirdPersonWeaponMesh ? ThirdPersonWeaponMesh : WeaponMesh; }
};
