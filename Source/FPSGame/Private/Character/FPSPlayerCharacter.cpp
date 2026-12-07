#include "Character/FPSPlayerCharacter.h"
#include "AbilitySystem/Abilities/FPSReloadTiming.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/FPSAnimNotify_ReloadCommit.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Component/FPSAbilitySystemComponent.h"
#include "Component/FPSCameraRecoilComponent.h"
#include "Component/FPSCharacterMovementComponent.h"
#include "Component/FPSLoadoutComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/FPSCharacterAnimationTable.h"
#include "Data/FPSClassDefinition.h"
#include "Data/FPSWeaponDefinition.h"
#include "Data/FPSWeaponProceduralAnimData.h"
#include "Data/FPSWeaponVisualData.h"
#include "Engine/CollisionProfile.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Game/FPSGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameplayTagContainer.h"
#include "Helpers/FPSGameplayTags.h"
#include "Helpers/FPSTeams.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameters.h"
#include "Player/FPSPlayerController.h"
#include "Player/FPSPlayerState.h"

namespace
{
	/** Bone/socket on the first-person arms mesh that carries the camera. */
	const FName FirstPersonCameraSocket(TEXT("head"));

	/** Socket on both the first-person arms and the third-person body where the weapon sits. */
	const FName WeaponSocket(TEXT("Weapon"));
}

// =====================================================================
//  Construction and lifecycle
// =====================================================================

AFPSPlayerCharacter::AFPSPlayerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	TeamId = FPSTeams::Players;

	// ---------- View ----------
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	CameraBoom->SetupAttachment(GetCapsuleComponent());
	CameraBoom->TargetArmLength = 0.f;            // first person: the camera sits at the boom's base
	CameraBoom->bUsePawnControlRotation = true;   // the boom (and everything on it) looks where the controller looks
	CameraBoom->bDoCollisionTest = false;         // no pull-in against walls at length 0

	// ---------- First-person arms on the boom (they follow the control rotation) ----------
	FirstPersonArms = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstPersonArms"));
	FirstPersonArms->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	ConfigureFirstPersonMesh(*FirstPersonArms);

	// ---------- Camera on the arms' head: it moves with the arms' animation (bob, recoil) ----------
	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(FirstPersonArms, FirstPersonCameraSocket);
	FirstPersonCamera->bUsePawnControlRotation = false;   // the boom already rotates the whole chain

	FirstPersonLegs = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstPersonLegs"));
	FirstPersonLegs->SetupAttachment(GetCapsuleComponent());   // legs follow the body (yaw only)
	ConfigureFirstPersonMesh(*FirstPersonLegs);

	// ---------- Third-person mesh: everyone except the player whose view this is ----------
	if (USkeletalMeshComponent* ThirdPersonMesh = GetMesh())
	{
		ThirdPersonMesh->SetOwnerNoSee(true);
		// Not rendered on this machine (our own body) => its AnimBP isn't evaluated at all.
		ThirdPersonMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	}

	// ---------- Weapon, one copy per view (mesh set from the weapon's visual data at runtime) ----------
	FirstPersonWeapon = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstPersonWeaponMesh"));
	FirstPersonWeapon->SetupAttachment(FirstPersonArms, WeaponSocket);
	ConfigureFirstPersonMesh(*FirstPersonWeapon);   // owner only, no collision, no shadow, animated only if rendered

	ThirdPersonWeapon = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("ThirdPersonWeaponMesh"));
	ThirdPersonWeapon->SetupAttachment(GetMesh(), WeaponSocket);
	ThirdPersonWeapon->SetOwnerNoSee(true);
	ThirdPersonWeapon->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	ThirdPersonWeapon->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;

	// Spare magazine: owner only, purely visual, hidden until the reload's Spare Magazine window.
	// Attached to the first-person weapon: its MagazineSpare bone (set per weapon in ApplyWeaponVisuals) carries it.
	FirstPersonSpareMagazine = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FirstPersonSpareMagazine"));
	FirstPersonSpareMagazine->SetupAttachment(FirstPersonWeapon);
	FirstPersonSpareMagazine->SetOnlyOwnerSee(true);
	FirstPersonSpareMagazine->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	FirstPersonSpareMagazine->SetCastShadow(false);
	FirstPersonSpareMagazine->SetVisibility(false);
}

void AFPSPlayerCharacter::ConfigureFirstPersonMesh(USkeletalMeshComponent& FirstPersonMesh)
{
	FirstPersonMesh.SetOnlyOwnerSee(true);                    // invisible in every other player's view
	FirstPersonMesh.SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);   // the capsule is the body
	FirstPersonMesh.SetCastShadow(false);                     // would show floating arms in the world's shadows
	FirstPersonMesh.bCastDynamicShadow = false;
	// Other players' machines never render it => never evaluate its AnimBP.
	FirstPersonMesh.VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
}

void AFPSPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();
	// The weapon's AnimBP reads the arms' action for THIS frame: the arms (including their parallel
	// animation update, which their tick waits for) must finish before the weapon ticks.
	// Runtime only: tick prerequisites aren't saved on the component templates.
	FirstPersonWeapon->AddTickPrerequisiteComponent(FirstPersonArms);
}

void AFPSPlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindWeaponVisuals();   // the loadout (PlayerState) outlives this body: don't leave a binding behind
	Super::EndPlay(EndPlayReason);
}

// =====================================================================
//  Possession and ability system
// =====================================================================

void AFPSPlayerCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);   // sets PlayerState on the pawn — must run first
	InitAbilitySystem();
}

void AFPSPlayerCharacter::UnPossessed()
{
	UnbindHealthSet();   // the persistent ASC is about to belong to another pawn
	UnbindWeaponVisuals();
	if (UFPSAbilitySystemComponent* ASC = AbilitySystemComponent.Get())
	{
		ASC->CancelAllAbilities();
		if (ASC->GetAvatarActor() == this)
		{
			ASC->SetLooseGameplayTagCount(TAG_State_Airborne, 0);
			ASC->SetAvatarActor(nullptr);
		}
	}
	AbilitySystemComponent.Reset();
	Super::UnPossessed();
}

void AFPSPlayerCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	InitAbilitySystem();
}

void AFPSPlayerCharacter::InitAbilitySystem()
{
	AFPSPlayerState* FPSPlayerState = GetPlayerState<AFPSPlayerState>();
	if (!FPSPlayerState)
		return;   // client: PlayerState not replicated yet; OnRep_PlayerState will call us again

	UFPSAbilitySystemComponent* ASC = FPSPlayerState->GetFPSAbilitySystemComponent();
	if (!ensureMsgf(ASC, TEXT("%s: PlayerState has no AbilitySystemComponent."), *GetNameSafe(this)))
		return;

	// Owner = PlayerState (owns the ASC), Avatar = this pawn (acts in the world).
	ASC->InitAbilityActorInfo(FPSPlayerState, this);
	AbilitySystemComponent = ASC;

	OnAbilitySystemInitialized();

	BindWeaponVisuals();   // PlayerState known: show this player's weapon now and on every class change
}

UFPSAbilitySystemComponent* AFPSPlayerCharacter::GetFPSAbilitySystemComponent() const
{
	return AbilitySystemComponent.Get();
}

// =====================================================================
//  Combat (IFPSCombatInterface)
// =====================================================================

void AFPSPlayerCharacter::GetAimRay(FVector& OutOrigin, FVector& OutDirection) const
{
	// The machine that renders this player's view: shoot from the exact center of the screen.
	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	if (PlayerController && PlayerController->IsLocalController() && PlayerController->PlayerCameraManager)
	{
		OutOrigin = PlayerController->PlayerCameraManager->GetCameraLocation();
		OutDirection = PlayerController->PlayerCameraManager->GetCameraRotation().Vector();
		return;
	}
	// Server copy of a remote player (and anyone else): eyes + control rotation, close to the client's camera.
	Super::GetAimRay(OutOrigin, OutDirection);
}

const FFPSAttackSpec* AFPSPlayerCharacter::GetAttackSpec(const FGameplayTag& AttackSlot, int32 RoundIndex) const
{
	if (!AttackSlot.MatchesTagExact(TAG_Attack_Primary))
		return nullptr;
	const AFPSPlayerState* FPSPlayerState = GetPlayerState<AFPSPlayerState>();
	const UFPSLoadoutComponent* Loadout = FPSPlayerState ? FPSPlayerState->GetLoadoutComponent() : nullptr;
	return Loadout ? Loadout->GetResolvedAttackSpec(RoundIndex) : nullptr;
}

void AFPSPlayerCharacter::OnLocalWeaponFired()
{
	++LocalShotCount;   // arms recoil + weapon fire sequence (anim instances)

	// View punch: same shot, same machine (the Fire ability only calls this when locally controlled).
	const UFPSWeaponDefinition* Weapon = GetWeaponDefinition();
	const FFPSWeaponProceduralAnimSettings* ProceduralAnim = Weapon ? Weapon->GetProceduralAnim() : nullptr;
	const AFPSPlayerController* FPSController = GetController<AFPSPlayerController>();
	UFPSCameraRecoilComponent* CameraRecoil = FPSController ? FPSController->GetCameraRecoil() : nullptr;
	if (!ProceduralAnim || !CameraRecoil)
		return;

	const UFPSAbilitySystemComponent* ASC = GetFPSAbilitySystemComponent();
	const bool bAiming = ASC && ASC->HasMatchingGameplayTag(TAG_State_Aiming);
	CameraRecoil->AddKick(ProceduralAnim->CameraRecoil, bAiming);
}

float AFPSPlayerCharacter::GetSpreadBloom() const
{
	const UFPSWeaponDefinition* Weapon = GetWeaponDefinition();
	const UWorld* World = GetWorld();
	if (!Weapon || !World)
		return 0.f;

	// A function of time, no tick: the value after the last shot minus what has recovered since.
	const FFPSSpreadBloom& Bloom = Weapon->SpreadBloom;
	const double Elapsed = World->GetTimeSeconds() - LastSpreadShotTime;
	const float Recovering = static_cast<float>(FMath::Max(Elapsed - Bloom.RecoveryDelay, 0.0));
	return FMath::Max(SpreadBloomAtLastShot - Recovering * Bloom.RecoveryRate, 0.f);
}

void AFPSPlayerCharacter::AddSpreadBloom()
{
	const UFPSWeaponDefinition* Weapon = GetWeaponDefinition();
	const UWorld* World = GetWorld();
	if (!Weapon || !World)
		return;

	const FFPSSpreadBloom& Bloom = Weapon->SpreadBloom;
	const UFPSAbilitySystemComponent* ASC = GetFPSAbilitySystemComponent();
	const bool bAiming = ASC && ASC->HasMatchingGameplayTag(TAG_State_Aiming);
	const float Added = Bloom.PerShot * (bAiming ? Bloom.AimMultiplier : 1.f);

	// From the current (partly recovered) value; any shot, even aimed, restarts the recovery delay.
	SpreadBloomAtLastShot = FMath::Min(GetSpreadBloom() + Added, Bloom.Max);
	LastSpreadShotTime = World->GetTimeSeconds();
}

float AFPSPlayerCharacter::GetMovementSpread() const
{
	const UFPSWeaponDefinition* Weapon = GetWeaponDefinition();
	const UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!Weapon || !Movement)
		return 0.f;
	const FFPSSpreadBloom& Spread = Weapon->SpreadBloom;
	float Extra = 0.f;
	if (Movement->IsFalling())
	{
		Extra = Spread.AirborneSpread;   // in the air: same penalty however you got there
	}
	else
	{
		// Share of the max speed WITHOUT sprint (0..1): speed items / slows change how fast you move, not how
		// inaccurate moving makes you; starting a sprint doesn't move the reference (no dip while accelerating),
		// sprinting is above it (clamped to 1). Rooted / stunned (max speed 0) = no movement spread.
		const UFPSCharacterMovementComponent* FPSMovement = Cast<UFPSCharacterMovementComponent>(Movement);
		const float ReferenceSpeed = FPSMovement ? FPSMovement->GetMaxSpeedWithoutSprint() : Movement->GetMaxSpeed();
		const float MoveRatio = ReferenceSpeed > UE_KINDA_SMALL_NUMBER
			? FMath::Clamp(static_cast<float>(GetVelocity().Size2D()) / ReferenceSpeed, 0.f, 1.f)
			: 0.f;
		Extra = Spread.MovingSpread * MoveRatio;
	}
	const UFPSAbilitySystemComponent* ASC = GetFPSAbilitySystemComponent();
	const bool bAiming = ASC && ASC->HasMatchingGameplayTag(TAG_State_Aiming);
	return bAiming ? Extra * Spread.MovementAimMultiplier : Extra;
}

float AFPSPlayerCharacter::GetReloadCommitFraction() const
{
	// Same asset on every machine (the class's table): the server and the client compute the same moment.
	const UFPSCharacterAnimationTable* Table = GetCharacterAnimationTable();
	return UFPSAnimNotify_ReloadCommit::FindCommitFraction(Table ? Table->ReloadSequence.Get() : nullptr);
}

bool AFPSPlayerCharacter::GetPerRoundReloadTiming(FFPSPerRoundReloadTiming& OutTiming) const
{
	// Same assets on every machine (the class's table): the server and the client compute the same shell times.
	const UFPSCharacterAnimationTable* Table = GetCharacterAnimationTable();
	if (!Table)
		return false;

	const UAnimSequenceBase* StartSequence = Table->ReloadStartSequence.Get();
	OutTiming.bStartLoadsRound = Table->bReloadStartLoadsRound;
	OutTiming.StartLength = StartSequence ? StartSequence->GetPlayLength() : 0.f;
	OutTiming.StartCommitFraction = UFPSAnimNotify_ReloadCommit::FindCommitFraction(StartSequence);
	OutTiming.LoopCommitFraction = UFPSAnimNotify_ReloadCommit::FindCommitFraction(Table->ReloadLoopSequence.Get());
	return true;
}

void AFPSPlayerCharacter::OnRechamberStarted(float Duration)
{
	RechamberDuration = FMath::Max(Duration, 0.f);   // cosmetic: the arms read it in their snapshot
}

// =====================================================================
//  Movement and death
// =====================================================================

void AFPSPlayerCharacter::Move(const FVector2D& MoveInput)
{
	if (MoveInput.IsNearlyZero())
		return;

	const FRotator YawRotation(0.f, GetControlRotation().Yaw, 0.f);
	const FRotationMatrix YawMatrix(YawRotation);
	AddMovementInput(YawMatrix.GetUnitAxis(EAxis::X), MoveInput.Y);
	AddMovementInput(YawMatrix.GetUnitAxis(EAxis::Y), MoveInput.X);
}

void AFPSPlayerCharacter::OnDeathFinished()
{
	AController* OwningController = GetController();
	AFPSGameMode* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<AFPSGameMode>() : nullptr;
	if (OwningController && GameMode)
		GameMode->RespawnPlayer(OwningController);   // destroys this body and spawns a new one
	else
		Super::OnDeathFinished();
}

// =====================================================================
//  Weapon visuals
// =====================================================================

void AFPSPlayerCharacter::BindWeaponVisuals()
{
	const AFPSPlayerState* FPSPlayerState = GetPlayerState<AFPSPlayerState>();
	UFPSLoadoutComponent* Loadout = FPSPlayerState ? FPSPlayerState->GetLoadoutComponent() : nullptr;
	if (!Loadout)
		return;

	UnbindWeaponVisuals();   // InitAbilitySystem can run twice (PossessedBy, then OnRep_PlayerState)
	WatchedLoadout = Loadout;
	ClassChangedHandle = Loadout->OnClassDefinitionChanged.AddUObject(this, &AFPSPlayerCharacter::OnClassDefinitionChanged);
	// Current state right away: on the server the class is already set; on clients it may replicate later (delegate).
	ApplyWeaponVisuals(Loadout->GetWeaponDefinition());
}

void AFPSPlayerCharacter::UnbindWeaponVisuals()
{
	if (UFPSLoadoutComponent* Loadout = WatchedLoadout.Get())
		Loadout->OnClassDefinitionChanged.Remove(ClassChangedHandle);
	WatchedLoadout.Reset();
	ClassChangedHandle.Reset();
}

void AFPSPlayerCharacter::OnClassDefinitionChanged(const UFPSClassDefinition* NewClassDefinition)
{
	ApplyWeaponVisuals(NewClassDefinition ? NewClassDefinition->Weapon.Get() : nullptr);
}

void AFPSPlayerCharacter::ApplyWeaponVisuals(const UFPSWeaponDefinition* Weapon)
{
	// Runs on every machine (server, owner, other clients): cosmetic only, each one builds its own copy.
	const UFPSWeaponVisualData* Visual = Weapon ? Weapon->GetVisual() : nullptr;

	USkeletalMesh* FirstPersonMesh = Visual ? Visual->WeaponMesh.Get() : nullptr;
	USkeletalMesh* ThirdPersonMesh = Visual ? const_cast<USkeletalMesh*>(Visual->GetThirdPersonMesh()) : nullptr;
	FirstPersonWeapon->EmptyOverrideMaterials();   // the previous weapon's dynamic instances must not stick to the new mesh's slots
	FirstPersonWeapon->SetSkeletalMeshAsset(FirstPersonMesh);
	FirstPersonWeapon->SetRelativeTransform(Visual ? Visual->FirstPersonAttachOffset : FTransform::Identity);
	FirstPersonWeapon->SetVisibility(FirstPersonMesh != nullptr);
	ThirdPersonWeapon->SetSkeletalMeshAsset(ThirdPersonMesh);
	ThirdPersonWeapon->SetRelativeTransform(Visual ? Visual->ThirdPersonAttachOffset : FTransform::Identity);
	ThirdPersonWeapon->SetVisibility(ThirdPersonMesh != nullptr);

	// The weapon's own AnimBP on both copies (each gets its own instance). Set after the mesh: the class targets its skeleton.
	UClass* WeaponAnimClass = Visual ? Visual->WeaponAnimClass.Get() : nullptr;
	FirstPersonWeapon->SetAnimInstanceClass(WeaponAnimClass);
	ThirdPersonWeapon->SetAnimInstanceClass(WeaponAnimClass);

	// Spare magazine of this weapon, on the weapon mesh's spare magazine bone; hidden until the reload shows it.
	// After SetSkeletalMeshAsset: the bone only exists once the weapon's mesh is set.
	FirstPersonSpareMagazine->SetStaticMesh(Visual ? Visual->SpareMagazineMesh.Get() : nullptr);
	FirstPersonSpareMagazine->AttachToComponent(FirstPersonWeapon, FAttachmentTransformRules::SnapToTargetNotIncludingScale,
		Visual ? Visual->SpareMagazineSocket : NAME_None);
	FirstPersonSpareMagazine->SetRelativeTransform(Visual ? Visual->SpareMagazineOffset : FTransform::Identity);
	FirstPersonSpareMagazine->SetVisibility(false);

	CacheReticleMaterials(Weapon);
}

void AFPSPlayerCharacter::CacheReticleMaterials(const UFPSWeaponDefinition* Weapon)
{
	ReticleMaterials.Reset();
	CurrentReticleVisibility = -1.f;   // new materials: the next SetReticleVisibility must write
	const FFPSWeaponProceduralAnimSettings* ProceduralAnim = Weapon ? Weapon->GetProceduralAnim() : nullptr;
	ReticleParameter = ProceduralAnim ? ProceduralAnim->Aim.ReticleVisibilityParameter : NAME_None;
	if (ReticleParameter.IsNone())
		return;

	// Only the slots whose material has the parameter (the sight glass) get a dynamic instance; the rest stay shared.
	for (int32 MaterialIndex = 0; MaterialIndex < FirstPersonWeapon->GetNumMaterials(); ++MaterialIndex)
	{
		const UMaterialInterface* Material = FirstPersonWeapon->GetMaterial(MaterialIndex);
		float DefaultValue = 0.f;
		if (Material && Material->GetScalarParameterValue(ReticleParameter, DefaultValue))
		{
			if (UMaterialInstanceDynamic* Dynamic = FirstPersonWeapon->CreateAndSetMaterialInstanceDynamic(MaterialIndex))
				ReticleMaterials.Add(Dynamic);
		}
	}
}

// =====================================================================
//  Presentation
// =====================================================================

void AFPSPlayerCharacter::SetReticleVisibility(float Visibility)
{
	const float Clamped = FMath::Clamp(Visibility, 0.f, 1.f);
	if (FMath::IsNearlyEqual(Clamped, CurrentReticleVisibility, 1.e-3f))
		return;   // unchanged: don't touch the material every frame
	CurrentReticleVisibility = Clamped;
	for (UMaterialInstanceDynamic* Material : ReticleMaterials)
	{
		if (Material)
			Material->SetScalarParameterValue(ReticleParameter, Clamped);
	}
}

void AFPSPlayerCharacter::SetSpareMagazineVisible(bool bVisible)
{
	const bool bShow = bVisible && FirstPersonSpareMagazine->GetStaticMesh() != nullptr;
	if (FirstPersonSpareMagazine->IsVisible() != bShow)
		FirstPersonSpareMagazine->SetVisibility(bShow);   // only on change: no render state update every frame
}

// =====================================================================
//  Data access
// =====================================================================

const UFPSCharacterAnimationTable* AFPSPlayerCharacter::GetCharacterAnimationTable() const
{
	const AFPSPlayerState* FPSPlayerState = GetPlayerState<AFPSPlayerState>();
	const UFPSLoadoutComponent* Loadout = FPSPlayerState ? FPSPlayerState->GetLoadoutComponent() : nullptr;
	const UFPSClassDefinition* ClassDefinition = Loadout ? Loadout->GetClassDefinition() : nullptr;
	return ClassDefinition ? ClassDefinition->FPSAnimationTable.Get() : nullptr;
}

const UFPSWeaponDefinition* AFPSPlayerCharacter::GetWeaponDefinition() const
{
	const AFPSPlayerState* FPSPlayerState = GetPlayerState<AFPSPlayerState>();
	const UFPSLoadoutComponent* Loadout = FPSPlayerState ? FPSPlayerState->GetLoadoutComponent() : nullptr;
	return Loadout ? Loadout->GetWeaponDefinition() : nullptr;
}
