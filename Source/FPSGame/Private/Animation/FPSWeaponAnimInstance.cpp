#include "Animation/FPSWeaponAnimInstance.h"
#include "Animation/AnimSequenceBase.h"           // UAnimSequenceBase::GetPlayLength
#include "Character/FPSPlayerCharacter.h"         // GetFirstPersonArms / GetFirstPersonWeapon / GetWeaponDefinition / GetLocalShotCount
#include "Components/SkeletalMeshComponent.h"     // USkeletalMeshComponent::GetAnimInstance
#include "Data/FPSWeaponAnimTable.h"              // UFPSWeaponAnimTable sequences
#include "Data/FPSWeaponDefinition.h"             // UFPSWeaponDefinition::GetVisual
#include "Data/FPSWeaponVisualData.h"             // UFPSWeaponVisualData::AnimTable
#include "GameFramework/Pawn.h"                   // TryGetPawnOwner

namespace
{
	/** Weapon → visual data → animation table, any link may be missing. */
	const UFPSWeaponAnimTable* GetWeaponAnimTable(const UFPSWeaponDefinition* Weapon)
	{
		const UFPSWeaponVisualData* Visual = Weapon ? Weapon->GetVisual() : nullptr;
		return Visual ? Visual->AnimTable.Get() : nullptr;
	}
}

void UFPSWeaponAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();

	OwningCharacter = Cast<AFPSPlayerCharacter>(TryGetPawnOwner());
	AnimTable = GetWeaponAnimTable(OwningCharacter ? OwningCharacter->GetWeaponDefinition() : PreviewWeapon.Get());
}

void UFPSWeaponAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	if (!OwningCharacter)
	{
		OwningCharacter = Cast<AFPSPlayerCharacter>(TryGetPawnOwner());
		if (!OwningCharacter)
			return;   // editor preview: AnimTable from PreviewWeapon, rest pose
	}

	// One pointer, re-read every frame: a class change (or a PIE edit of the visual data) applies at once.
	AnimTable = GetWeaponAnimTable(OwningCharacter->GetWeaponDefinition());

	// Only the first-person copy follows the arms (the third-person copy is driven in Phase 10).
	const bool bFirstPersonCopy = GetSkelMeshComponent() == OwningCharacter->GetFirstPersonWeapon();
	const USkeletalMeshComponent* Arms = bFirstPersonCopy ? OwningCharacter->GetFirstPersonArms() : nullptr;
	const UFPSArmAnimInstance* ArmAnim = Arms ? Cast<UFPSArmAnimInstance>(Arms->GetAnimInstance()) : nullptr;

	// ---------- Action: same state, same phase as the arms ----------
	// The arms have finished this frame's update (tick prerequisite set by the character).
	WeaponAction = ArmAnim ? ArmAnim->GetArmAction() : EFPSArmAction::None;
	ActionSequence = GetSequence(WeaponAction);
	const float WeaponLength = ActionSequence ? ActionSequence->GetPlayLength() : 0.f;
	bHasAction = ArmAnim && WeaponLength > 0.f;
	if (!bHasAction)
	{
		WeaponAction = EFPSArmAction::None;   // this weapon has nothing to play for that action: rest / fire pose
		ActionSequence = nullptr;
	}
	ActionTime = bHasAction ? ArmAnim->GetActionNormalizedTime() * WeaponLength : 0.f;
	// Same phase speed as the arms: arms rate (arms-s per s) × weapon-s per arms-s.
	const float ArmLength = ArmAnim ? ArmAnim->GetActionLength() : 0.f;
	ActionPlayRate = (bHasAction && ArmLength > 0.f) ? ArmAnim->GetActionPlayRate() * WeaponLength / ArmLength : 1.f;
	bActionLoops = WeaponAction == EFPSArmAction::ReloadLoop;

	// ---------- Fire: restart on every new local shot ----------
	const int32 ShotCount = OwningCharacter->GetLocalShotCount();
	if (!bHasShotCount)
	{
		LastShotCount = ShotCount;   // shots fired before this instance existed don't play
		bHasShotCount = true;
	}
	if (bFirstPersonCopy && ShotCount != LastShotCount)
		FireElapsed = 0.f;
	LastShotCount = ShotCount;

	FireElapsed = (FireElapsed < TNumericLimits<float>::Max()) ? FireElapsed + DeltaSeconds : FireElapsed;
	const UAnimSequenceBase* FireSequence = AnimTable ? AnimTable->FireSequence.Get() : nullptr;
	const float FireLength = FireSequence ? FireSequence->GetPlayLength() : 0.f;
	bPlayingFire = bFirstPersonCopy && FireLength > 0.f && FireElapsed < FireLength;
	FireTime = bPlayingFire ? FireElapsed : 0.f;
}

UAnimSequenceBase* UFPSWeaponAnimInstance::GetSequence(EFPSArmAction Action) const
{
	if (!AnimTable)
		return nullptr;

	switch (Action)
	{
	case EFPSArmAction::Reload:      return AnimTable->ReloadSequence;
	case EFPSArmAction::ReloadStart: return AnimTable->ReloadStartSequence;
	case EFPSArmAction::ReloadLoop:  return AnimTable->ReloadLoopSequence;
	case EFPSArmAction::ReloadEnd:   return AnimTable->ReloadEndSequence;
	case EFPSArmAction::Rechamber:   return AnimTable->RechamberSequence;
	default:                         return nullptr;
	}
}

