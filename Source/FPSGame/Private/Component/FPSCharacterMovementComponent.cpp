#include "Component/FPSCharacterMovementComponent.h"

#include "AbilitySystem/AttributeSets/FPSMovementSet.h"   // UFPSMovementSet attributes
#include "AbilitySystemComponent.h"                       // UAbilitySystemComponent
#include "AbilitySystemInterface.h"                       // IAbilitySystemInterface
#include "Engine/HitResult.h"                             // FHitResult
#include "GameFramework/Character.h"                      // ACharacter (bClientUpdating, GetControlRotation)
#include "Helpers/FPSGameplayTags.h"                      // tags
#include "Serialization/Archive.h"                        // FArchive

UFPSCharacterMovementComponent::UFPSCharacterMovementComponent()
{
	MovementBlockedTags.AddTag(TAG_Status_Rooted);
	MovementBlockedTags.AddTag(TAG_Status_Stunned);
	MovementBlockedTags.AddTag(TAG_Status_Dead);

	JumpBlockedTags.AddTag(TAG_Status_Rooted);
	JumpBlockedTags.AddTag(TAG_Status_Stunned);
	JumpBlockedTags.AddTag(TAG_Status_Dead);

	SetNetworkMoveDataContainer(FPSNetworkMoveDataContainer);   // our move data (grapple anchor) in every move packet
}

UAbilitySystemComponent* UFPSCharacterMovementComponent::GetOwnerAbilitySystemComponent() const
{
	const IAbilitySystemInterface* AbilitySystemInterface = Cast<IAbilitySystemInterface>(CharacterOwner.Get());
	return AbilitySystemInterface ? AbilitySystemInterface->GetAbilitySystemComponent() : nullptr;
}

bool UFPSCharacterMovementComponent::UsesWalkSpeed() const
{
	// Modes whose speed comes from the WalkSpeed attribute (the "base move speed" of anything that moves).
	return MovementMode == MOVE_Walking || MovementMode == MOVE_NavWalking
		|| MovementMode == MOVE_Falling || MovementMode == MOVE_Flying;
}

bool UFPSCharacterMovementComponent::GetOwnerAttributeValue(const FGameplayAttribute& Attribute, float& OutValue) const
{
	const UAbilitySystemComponent* ASC = GetOwnerAbilitySystemComponent();
	if (!ASC)
		return false;
	bool bFound = false;
	const float Value = ASC->GetGameplayAttributeValue(Attribute, bFound);
	if (bFound)
		OutValue = Value;
	return bFound;
}

bool UFPSCharacterMovementComponent::IsMovementBlocked() const
{
	const UAbilitySystemComponent* ASC = GetOwnerAbilitySystemComponent();
	return ASC && ASC->HasAnyMatchingGameplayTags(MovementBlockedTags);
}

bool UFPSCharacterMovementComponent::IsJumpBlocked() const
{
	const UAbilitySystemComponent* ASC = GetOwnerAbilitySystemComponent();
	return ASC && ASC->HasAnyMatchingGameplayTags(JumpBlockedTags);
}

bool UFPSCharacterMovementComponent::IsSprinting() const
{
	return bWantsToSprint && IsMovingOnGround() && !IsCrouching();
}

float UFPSCharacterMovementComponent::GetMaxSpeed() const
{
	return ComputeMaxSpeed(/*bAllowSprint=*/true);
}

float UFPSCharacterMovementComponent::GetMaxSpeedWithoutSprint() const
{
	return ComputeMaxSpeed(/*bAllowSprint=*/false);
}

float UFPSCharacterMovementComponent::ComputeMaxSpeed(bool bAllowSprint) const
{
	if (IsMovementBlocked())
		return 0.f;
	// Engine value for the current mode (MaxWalkSpeed, MaxFlySpeed…). Kept as the fallback.
	float MaxSpeed = Super::GetMaxSpeed();
	if (UsesWalkSpeed())
	{
		GetOwnerAttributeValue(UFPSMovementSet::GetWalkSpeedAttribute(), MaxSpeed);
		if (bAllowSprint && IsSprinting())
			GetOwnerAttributeValue(UFPSMovementSet::GetSprintSpeedAttribute(), MaxSpeed);
	}
	float SpeedMultiplier = 1.f;
	if (GetOwnerAttributeValue(UFPSMovementSet::GetMoveSpeedMultiplierAttribute(), SpeedMultiplier))
		MaxSpeed *= SpeedMultiplier;
	return MaxSpeed;
}

bool UFPSCharacterMovementComponent::CanAttemptJump() const
{
	return !IsJumpBlocked() && Super::CanAttemptJump();
}

void UFPSCharacterMovementComponent::OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PreviousMovementMode, PreviousCustomMode);
	RefreshMovementModeTags();

	// Landing while grappling = touching a solid object.
	if (bWantsToGrapple && PreviousMovementMode == MOVE_Falling && MovementMode == MOVE_Walking)
		NotifyGrappleContact();
}

void UFPSCharacterMovementComponent::RefreshMovementModeTags()
{
	if (UAbilitySystemComponent* ASC = GetOwnerAbilitySystemComponent())
		ASC->SetLooseGameplayTagCount(TAG_State_Airborne, IsFalling() ? 1 : 0);
}

void UFPSCharacterMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);
	bWantsToSprint     = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
	bWantsToHover      = (Flags & FSavedMove_Character::FLAG_Custom_1) != 0;
	bWantsToGrapple    = (Flags & FSavedMove_Character::FLAG_Custom_2) != 0;
	bPendingAttachPush = (Flags & FSavedMove_Character::FLAG_Custom_3) != 0;
}

void UFPSCharacterMovementComponent::MoveAutonomous(float ClientTimeStamp, float DeltaTime, uint8 CompressedFlags, const FVector& NewAccel)
{
	// The packet for this move carried our anchor: use it for this move's simulation.
	if (const FFPSCharacterNetworkMoveData* MoveData = static_cast<const FFPSCharacterNetworkMoveData*>(GetCurrentNetworkMoveData()))
		GrappleAnchor = MoveData->GrappleAnchor;

	Super::MoveAutonomous(ClientTimeStamp, DeltaTime, CompressedFlags, NewAccel);
}

void UFPSCharacterMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

	if (MovementMode == MOVE_None)
	{
		bPendingAttachPush = false;
		return;   // dead / disabled
	}

	// Grapple has priority over hover.
	if (bWantsToGrapple)
	{
		ApplyGrapplePull(DeltaSeconds);
		return;
	}
	bPendingAttachPush = false;

	if (bWantsToHover && MovementMode != MOVE_Flying)
	{
		SetMovementMode(MOVE_Flying);
	}
	else if (!bWantsToHover && MovementMode == MOVE_Flying && DefaultLandMovementMode != MOVE_Flying)
	{
		SetMovementMode(MOVE_Falling);   // bodies that fly by default (enemy flyers) are left alone
	}
}

void UFPSCharacterMovementComponent::SetGrappleTuning(const FFPSGrappleTuning& InTuning, float InMaxRopeLength)
{
	GrappleTuning = InTuning;
	GrappleMaxRopeLength = InMaxRopeLength;
}

void UFPSCharacterMovementComponent::ApplyGrapplePull(float DeltaSeconds)
{
	const FVector ToAnchor = GrappleAnchor - UpdatedComponent->GetComponentLocation();
	const float Distance = ToAnchor.Size();

	// No tuning yet (ability never activated here), or an anchor out of rope range (server validation): no pull.
	if (GrappleMaxRopeLength <= 0.f || Distance <= UE_KINDA_SMALL_NUMBER
		|| Distance > GrappleMaxRopeLength + GrappleTuning.AnchorTolerance)
	{
		bPendingAttachPush = false;
		return;
	}

	if (MovementMode != MOVE_Falling)
		SetMovementMode(MOVE_Falling);   // leave the ground / hover: gravity + air control apply

	const FVector ViewDirection = CharacterOwner->GetControlRotation().Vector();   // part of every move: same on the server

	// The attach move starts the ramp and gives the push (the same move on client and server).
	if (bPendingAttachPush)
	{
		GrappleElapsed = 0.f;
		Velocity += ViewDirection * GrappleTuning.AttachPushSpeed;
		bPendingAttachPush = false;
	}

	const FVector RopeDirection = ToAnchor / Distance;

	// 1. Ramped pull cap: StartPullSpeed → MaxPullSpeed, eased.
	const float RampAlpha = GrappleTuning.PullSpeedRampTime > 0.f
		? FMath::Clamp(GrappleElapsed / GrappleTuning.PullSpeedRampTime, 0.f, 1.f)
		: 1.f;
	const float CurrentMaxPullSpeed = FMath::Lerp(GrappleTuning.StartPullSpeed, GrappleTuning.MaxPullSpeed, FMath::SmoothStep(0.f, 1.f, RampAlpha));
	GrappleElapsed += DeltaSeconds;

	// 2. Pull: add speed along the rope only up to the current cap. Never removes speed (push / momentum survive).
	const float SpeedAlongRope = FVector::DotProduct(Velocity, RopeDirection);
	const float PullGain = FMath::Clamp(CurrentMaxPullSpeed - SpeedAlongRope, 0.f, GrappleTuning.PullAcceleration * DeltaSeconds);
	Velocity += RopeDirection * PullGain;

	// 3. Camera steering: the part of the view direction perpendicular to the rope.
	//    Looking at the anchor = no sideways force; looking beside it = swing that way.
	if (GrappleTuning.SteerAcceleration > 0.f)
	{
		const float AlongRope = FVector::DotProduct(Velocity, RopeDirection);
		const float SidewaysSpeedBefore = (Velocity - RopeDirection * AlongRope).Size();

		const FVector SteerDirection = ViewDirection - RopeDirection * FVector::DotProduct(ViewDirection, RopeDirection);
		Velocity += SteerDirection * GrappleTuning.SteerAcceleration * DeltaSeconds;

		// Steering may not push sideways speed past MaxSteerSpeed, but never takes away speed you already had.
		const float NewAlongRope = FVector::DotProduct(Velocity, RopeDirection);
		const FVector Sideways = Velocity - RopeDirection * NewAlongRope;
		const float SidewaysSpeed = Sideways.Size();
		const float SidewaysLimit = FMath::Max(SidewaysSpeedBefore, GrappleTuning.MaxSteerSpeed);
		if (SidewaysSpeed > SidewaysLimit)
			Velocity = RopeDirection * NewAlongRope + Sideways * (SidewaysLimit / SidewaysSpeed);
	}
}



void UFPSCharacterMovementComponent::HandleImpact(const FHitResult& Hit, float TimeSlice, const FVector& MoveDelta)
{
	Super::HandleImpact(Hit, TimeSlice, MoveDelta);

	if (bWantsToGrapple)
		NotifyGrappleContact();   // a wall, an enemy capsule, a ceiling…
}

void UFPSCharacterMovementComponent::NotifyGrappleContact()
{
	// Replays re-simulate moves already decided: never trigger gameplay from them.
	if (CharacterOwner && CharacterOwner->bClientUpdating)
		return;

	OnGrappleContact.Broadcast();
}

void UFPSCharacterMovementComponent::StartGrapple(const FVector& Anchor)
{
	GrappleElapsed = 0.f;
	GrappleAnchor = Anchor;
	bWantsToGrapple = true;
	bPendingAttachPush = true;
}

void UFPSCharacterMovementComponent::StopGrapple()
{
	bWantsToGrapple = false;
	bPendingAttachPush = false;
	GrappleAnchor = FVector::ZeroVector;   // stops sending the anchor in move packets
}

void UFPSCharacterMovementComponent::RestoreGrappleState(bool bGrappling, bool bAttachPush, const FVector& Anchor, float Elapsed)
{
	bWantsToGrapple = bGrappling;
	bPendingAttachPush = bAttachPush;
	GrappleAnchor = Anchor;
	GrappleElapsed = Elapsed;
}


FNetworkPredictionData_Client* UFPSCharacterMovementComponent::GetPredictionData_Client() const
{
	if (!ClientPredictionData)
	{
		// Engine pattern: the prediction data is created lazily from a const getter.
		UFPSCharacterMovementComponent* MutableThis = const_cast<UFPSCharacterMovementComponent*>(this);
		MutableThis->ClientPredictionData = new FNetworkPredictionData_Client_FPSCharacter(*this);
	}
	return ClientPredictionData;
}

// =====================================================================
//  Network move data
// =====================================================================

void FFPSCharacterNetworkMoveData::ClientFillNetworkMoveData(const FSavedMove_Character& ClientMove, ENetworkMoveType MoveType)
{
	FCharacterNetworkMoveData::ClientFillNetworkMoveData(ClientMove, MoveType);

	// Every saved move is ours (FNetworkPredictionData_Client_FPSCharacter allocates them).
	GrappleAnchor = static_cast<const FSavedMove_FPSCharacter&>(ClientMove).GetSavedGrappleAnchor();
}

bool FFPSCharacterNetworkMoveData::Serialize(UCharacterMovementComponent& CharacterMovement, FArchive& Ar, UPackageMap* PackageMap, ENetworkMoveType MoveType)
{
	FCharacterNetworkMoveData::Serialize(CharacterMovement, Ar, PackageMap, MoveType);

	// One bit when not grappling; the quantized anchor only when there is one.
	uint8 bHasAnchor = GrappleAnchor.IsZero() ? 0 : 1;
	Ar.SerializeBits(&bHasAnchor, 1);
	if (bHasAnchor)
	{
		bool bOutSuccess = true;
		GrappleAnchor.NetSerialize(Ar, PackageMap, bOutSuccess);
	}
	else if (Ar.IsLoading())
	{
		GrappleAnchor = FVector::ZeroVector;
	}

	return !Ar.IsError();
}

FFPSCharacterNetworkMoveDataContainer::FFPSCharacterNetworkMoveDataContainer()
{
	NewMoveData     = &FPSMoveData[0];
	PendingMoveData = &FPSMoveData[1];
	OldMoveData     = &FPSMoveData[2];
}

// =====================================================================
//  FSavedMove_FPSCharacter
// =====================================================================

void FSavedMove_FPSCharacter::Clear()
{
	FSavedMove_Character::Clear();
	SavedGrappleElapsed = 0.f;
	bSavedWantsToSprint = false;
	bSavedWantsToHover = false;
	bSavedWantsToGrapple = false;
	bSavedAttachPush = false;
	SavedGrappleAnchor = FVector::ZeroVector;
}

void FSavedMove_FPSCharacter::SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData)
{
	FSavedMove_Character::SetMoveFor(C, InDeltaTime, NewAccel, ClientData);

	if (const UFPSCharacterMovementComponent* Movement = Cast<UFPSCharacterMovementComponent>(C->GetCharacterMovement()))
	{
		bSavedWantsToSprint  = Movement->WantsToSprint();
		bSavedWantsToHover   = Movement->WantsToHover();
		bSavedWantsToGrapple = Movement->IsGrappling();
		bSavedAttachPush     = Movement->HasPendingAttachPush();   // captured before this move consumes it
		SavedGrappleAnchor   = Movement->GetGrappleAnchor();
		SavedGrappleElapsed  = Movement->GetGrappleElapsed();   // value at the START of this move
	}
}

void FSavedMove_FPSCharacter::PrepMoveFor(ACharacter* C)
{
	FSavedMove_Character::PrepMoveFor(C);

	if (UFPSCharacterMovementComponent* Movement = Cast<UFPSCharacterMovementComponent>(C->GetCharacterMovement()))
	{
		Movement->SetWantsToSprint(bSavedWantsToSprint);
		Movement->SetWantsToHover(bSavedWantsToHover);
		Movement->RestoreGrappleState(bSavedWantsToGrapple, bSavedAttachPush, SavedGrappleAnchor, SavedGrappleElapsed);
	}
}

bool FSavedMove_FPSCharacter::CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const
{
	const FSavedMove_FPSCharacter* Other = static_cast<const FSavedMove_FPSCharacter*>(NewMove.Get());
	if (bSavedWantsToSprint != Other->bSavedWantsToSprint
		|| bSavedWantsToHover != Other->bSavedWantsToHover
		|| bSavedWantsToGrapple != Other->bSavedWantsToGrapple
		|| bSavedAttachPush || Other->bSavedAttachPush           // never merge the push move
		|| !SavedGrappleAnchor.Equals(Other->SavedGrappleAnchor))
	{
		return false;
	}

	return FSavedMove_Character::CanCombineWith(NewMove, InCharacter, MaxDelta);
}

uint8 FSavedMove_FPSCharacter::GetCompressedFlags() const
{
	uint8 Result = FSavedMove_Character::GetCompressedFlags();
	if (bSavedWantsToSprint)
		Result |= FLAG_Custom_0;
	if (bSavedWantsToHover)
		Result |= FLAG_Custom_1;
	if (bSavedWantsToGrapple)
		Result |= FLAG_Custom_2;
	if (bSavedAttachPush)
		Result |= FLAG_Custom_3;
	return Result;
}

// =====================================================================
//  FNetworkPredictionData_Client_FPSCharacter
// =====================================================================

FNetworkPredictionData_Client_FPSCharacter::FNetworkPredictionData_Client_FPSCharacter(const UCharacterMovementComponent& ClientMovement)
	: FNetworkPredictionData_Client_Character(ClientMovement)
{
}

FSavedMovePtr FNetworkPredictionData_Client_FPSCharacter::AllocateNewMove()
{
	return FSavedMovePtr(new FSavedMove_FPSCharacter());
}
