#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"    // UCharacterMovementComponent, FSavedMove_Character, FNetworkPredictionData_Client_Character, FSavedMovePtr
#include "GameFramework/CharacterMovementReplication.h"  // FCharacterNetworkMoveData, FCharacterNetworkMoveDataContainer
#include "Engine/NetSerialization.h"                     // FVector_NetQuantize10
#include "Engine/EngineTypes.h"                          // EMovementMode
#include "GameplayTagContainer.h"                        // FGameplayTagContainer: by-value UPROPERTY members
#include "FPSCharacterMovementComponent.generated.h"

class ACharacter;
class FArchive;
class FNetworkPredictionData_Client;
class UAbilitySystemComponent;
class UPackageMap;
struct FGameplayAttribute;
struct FHitResult;

/** How hard a grapple pulls. Owned by the grapple ability; pushed into the movement component when it activates. */
USTRUCT(BlueprintType)
struct FPSGAME_API FFPSGrappleTuning
{
	GENERATED_BODY()

	/** Acceleration toward the anchor while grappling (cm/s²). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grapple", meta = (ClampMin = "0"))
	float PullAcceleration = 4000.f;

	/** Cap on the speed ALONG the rope only: sideways speed (swing) is never capped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grapple", meta = (ClampMin = "0", Units = "cm/s"))
	float MaxPullSpeed = 1800.f;
	
	/** Pull speed cap right after attaching. The cap eases up to MaxPullSpeed over PullSpeedRampTime. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grapple", meta = (ClampMin = "0", Units = "cm/s"))
	float StartPullSpeed = 400.f;
	
	/** Seconds for the pull cap to go from StartPullSpeed to MaxPullSpeed (smooth ease). 0 = instant. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grapple", meta = (ClampMin = "0", Units = "s"))
	float PullSpeedRampTime = 0.8f;
	
	/** Sideways acceleration toward where you look, relative to the rope (cm/s²). 0 = no camera steering. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grapple", meta = (ClampMin = "0"))
	float SteerAcceleration = 2500.f;
	
	/** Steering can't push sideways speed beyond this (speed you already had is kept). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grapple", meta = (ClampMin = "0", Units = "cm/s"))
	float MaxSteerSpeed = 1000.f;

	/** One-time push toward the aim direction when the hook attaches. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grapple", meta = (ClampMin = "0", Units = "cm/s"))
	float AttachPushSpeed = 600.f;

	/** Server validation slack on top of the rope length (the character moves while the hook flies). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grapple", meta = (ClampMin = "0", Units = "cm"))
	float AnchorTolerance = 300.f;
};


/** Our extra data inside each client→server move packet: the grapple anchor (only serialized while there is one). */
struct FFPSCharacterNetworkMoveData : public FCharacterNetworkMoveData
{
	FVector_NetQuantize10 GrappleAnchor = FVector::ZeroVector;

	virtual void ClientFillNetworkMoveData(const FSavedMove_Character& ClientMove, ENetworkMoveType MoveType) override;
	virtual bool Serialize(UCharacterMovementComponent& CharacterMovement, FArchive& Ar, UPackageMap* PackageMap, ENetworkMoveType MoveType) override;
};

/** Points the engine's three move-data slots (new / pending / old move) at our struct. */
struct FFPSCharacterNetworkMoveDataContainer : public FCharacterNetworkMoveDataContainer
{
	FFPSCharacterNetworkMoveDataContainer();

private:
	FFPSCharacterNetworkMoveData FPSMoveData[3];
};

UCLASS()
class FPSGAME_API UFPSCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UFPSCharacterMovementComponent();

	virtual float GetMaxSpeed() const override;
	/** Max speed WITHOUT the sprint bonus (walk speed × MoveSpeedMultiplier, 0 when movement is blocked).
	 *  Stable reference for "how much am I moving": starting a sprint doesn't change it. */
	float GetMaxSpeedWithoutSprint() const;
	virtual bool CanAttemptJump() const override;
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;

	/** True while the owner's ASC has any of MovementBlockedTags (e.g. Rooted, Stunned). */
	bool IsMovementBlocked() const;

	/** True while the owner's ASC has any of JumpBlockedTags. Ignores crouch, unlike CanAttemptJump. */
	bool IsJumpBlocked() const;

	/** Pushes movement-mode tags (State.Airborne) to the ASC. Call when the ASC becomes available. */
	void RefreshMovementModeTags();

	// ---------- Sprint ----------
	/** Sprint intent. Set on the locally controlled machine only; reaches the server inside saved moves. */
	void SetWantsToSprint(bool bNewWantsToSprint) { bWantsToSprint = bNewWantsToSprint; }
	bool WantsToSprint() const { return bWantsToSprint; }

	/** True when sprint speed actually applies: sprint wanted, on the ground, not crouched. */
	bool IsSprinting() const;

	// ---------- Hover ----------
	/** Hover intent (jetpack). Set on the locally controlled machine only; reaches the server inside saved moves. */
	void SetWantsToHover(bool bNewWantsToHover) { bWantsToHover = bNewWantsToHover; }
	bool WantsToHover() const { return bWantsToHover; }

	// ---------- Grapple ----------
	/** Locally controlled machine: the hook attached. The pull (and the one-move attach push) starts next move. */
	void StartGrapple(const FVector& Anchor);

	/** Locally controlled machine: release. Velocity is kept (momentum). */
	void StopGrapple();

	bool IsGrappling() const { return bWantsToGrapple; }
	bool HasPendingAttachPush() const { return bPendingAttachPush; }
	const FVector& GetGrappleAnchor() const { return GrappleAnchor; }
	float GetGrappleElapsed() const { return GrappleElapsed; }
	
	/** Every machine, on grapple activation: the ability's tuning and rope length (also the server's anchor validation). */
	void SetGrappleTuning(const FFPSGrappleTuning& InTuning, float InMaxRopeLength);

	/** Saved-move replay only: restores the grapple state recorded with a move. */
	void RestoreGrappleState(bool bGrappling, bool bAttachPush, const FVector& Anchor, float Elapsed);

	/** Locally controlled machine: the grappling character touched something (wall, enemy, floor). Not fired during replays. */
	FSimpleMulticastDelegate OnGrappleContact;

protected:
	virtual void OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode) override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;

	/** Hover and grapple state changes + grapple pull, on client and server, at the same move. */
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;

	/** Server: reads our extra move data (grapple anchor) before the move is simulated. */
	virtual void MoveAutonomous(float ClientTimeStamp, float DeltaTime, uint8 CompressedFlags, const FVector& NewAccel) override;

	/** Blocked by something while moving: a grapple contact. */
	virtual void HandleImpact(const FHitResult& Hit, float TimeSlice = 0.f, const FVector& MoveDelta = FVector::ZeroVector) override;

private:
	UAbilitySystemComponent* GetOwnerAbilitySystemComponent() const;

	/** True in the modes that use the WalkSpeed attribute (walking, nav-walking, falling, flying). */
	bool UsesWalkSpeed() const;

	/** Reads an attribute from the owner's ASC; returns false if the ASC or the attribute set isn't there (yet). */
	bool GetOwnerAttributeValue(const FGameplayAttribute& Attribute, float& OutValue) const;
	
	/** Shared body of GetMaxSpeed / GetMaxSpeedWithoutSprint. */
	float ComputeMaxSpeed(bool bAllowSprint) const;

	void ApplyGrapplePull(float DeltaSeconds);
	void NotifyGrappleContact();

	/** Any of these tags on the ASC sets max speed to 0. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Gameplay Tags")
	FGameplayTagContainer MovementBlockedTags;

	/** Any of these tags on the ASC prevents jumping. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Gameplay Tags")
	FGameplayTagContainer JumpBlockedTags;
	
	/** Not UPROPERTYs and not replicated on their own: they travel inside saved moves. */
	bool bWantsToSprint = false;
	bool bWantsToHover = false;
	bool bWantsToGrapple = false;
	bool bPendingAttachPush = false;
	FVector GrappleAnchor = FVector::ZeroVector;
	
	/** Seconds since the attach move. Drives the pull-speed ramp; recorded in saved moves for replays. */
	float GrappleElapsed = 0.f;
	
	/** Set by the grapple ability on activation. MaxRopeLength 0 = never configured: no pull. */
	FFPSGrappleTuning GrappleTuning;
	
	float GrappleMaxRopeLength = 0.f;

	FFPSCharacterNetworkMoveDataContainer FPSNetworkMoveDataContainer;
};

/** One recorded client move, extended with our flags and the grapple anchor. */
class FSavedMove_FPSCharacter : public FSavedMove_Character
{
public:
	virtual void Clear() override;
	virtual void SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override;
	virtual void PrepMoveFor(ACharacter* C) override;
	virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override;
	virtual uint8 GetCompressedFlags() const override;

	const FVector& GetSavedGrappleAnchor() const { return SavedGrappleAnchor; }

private:
	bool bSavedWantsToSprint = false;
	bool bSavedWantsToHover = false;
	bool bSavedWantsToGrapple = false;
	bool bSavedAttachPush = false;
	FVector SavedGrappleAnchor = FVector::ZeroVector;
	float SavedGrappleElapsed = 0.f;
};

/** Tells the client prediction system to allocate OUR saved move type. */
class FNetworkPredictionData_Client_FPSCharacter : public FNetworkPredictionData_Client_Character
{
public:
	explicit FNetworkPredictionData_Client_FPSCharacter(const UCharacterMovementComponent& ClientMovement);
	virtual FSavedMovePtr AllocateNewMove() override;
};
