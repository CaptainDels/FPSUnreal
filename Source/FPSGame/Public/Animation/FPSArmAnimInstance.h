#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"                // UAnimInstance: base class
#include "Animation/FPSWeaponAnimSettings.h"       // FFPSWeaponProceduralAnimSettings: by-value member
#include "Animation/AnimExecutionContext.h"        // FAnimUpdateContext: UFUNCTION parameter
#include "Animation/AnimNodeReference.h"           // FAnimNodeReference: UFUNCTION parameter
#include "Kismet/KismetMathLibrary.h"  
#include "FPSArmAnimInstance.generated.h"

class AFPSPlayerCharacter;
class UFPSCharacterAnimationTable;
class UFPSWeaponDefinition;
class UAnimSequenceBase;

/** What the arms are playing from the animation table (None = idle hold pose + procedural layers). */
UENUM(BlueprintType)
enum class EFPSArmAction : uint8
{
	None,
	Reload,        // whole magazine
	ReloadStart,   // shell by shell: open
	ReloadLoop,    // shell by shell: one per round
	ReloadEnd,     // shell by shell: close
	Rechamber      // pump / bolt
};

/** Game-thread snapshot: everything the worker thread needs this frame, copied, so it never touches the world. */
struct FFPSArmAnimInputs
{
	FRotator ControlRotation = FRotator::ZeroRotator;
	/** Camera in the arms' component space (rotation + position): converts view-space offsets and points. */
	FTransform ComponentFromView = FTransform::Identity;
	/** Sight frame (AimPoint + SightRotation) relative to the weapon root bone. Rigid: same every frame unless the weapon changes. */
	FTransform SightInWeaponRoot = FTransform::Identity;
	/** The weapon mesh has the AimPoint and the arms have the weapon root bone. */
	bool bHasSight = false;
	FVector Velocity = FVector::ZeroVector;
	float MaxSpeed = 0.f;
	bool bIsFalling = false;
	/** Walking on the ground (not falling, flying/hovering or grappling). */
	bool bIsOnGround = false;
	bool bIsAiming = false;
	bool bIsSprinting = false;
	/** Character's local shot counter this frame: each increase = one recoil impulse. */
	int32 ShotCount = 0;
	
	/** Ability states (State.Reloading / State.Rebolting) and their timing attributes. */
	bool bIsReloading = false;
	bool bIsRebolting = false;
	float ReloadTime = 0.f;
	/** The table's ReloadStartSequence inserts a shell (it is round 1). */
	bool bReloadStartLoadsRound = false;
	/** Duration of the running rechamber (s), straight from GA_Rebolt. 0 = unknown (falls back to the sequence length). */
	float RechamberDuration = 0.f;
	/** Play lengths (s) of the table's sequences; 0 = not set. Read on the game thread (UObjects). */
	float ReloadLength = 0.f;
	float ReloadStartLength = 0.f;
	float ReloadLoopLength = 0.f;
	float ReloadEndLength = 0.f;
	float RechamberLength = 0.f;

	/** One entry per Settings.StateOffsets: is that State.* tag active. */
	TArray<bool, TInlineAllocator<8>> ActiveStateOffsets;

	bool bValid = false;   // false in the editor preview / before the character is ready
};

/** First-person arms AnimBP base: snapshot on the game thread, all procedural math on the worker thread. No montages. */
UCLASS()
class FPSGAME_API UFPSArmAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	// Read-only access for debug tools (values from the last update).
	const FVector& GetWeaponOffsetLocation() const { return WeaponOffsetLocation; }
	const FRotator& GetWeaponOffsetRotation() const { return WeaponOffsetRotation; }
	float GetAimAlpha() const { return AimAlpha; }
	float GetSwayScale() const { return SwayScale; }
	const FFPSArmAnimInputs& GetInputs() const { return Inputs; }
	const TArray<float>& GetStateOffsetAlphas() const { return StateOffsetAlphas; }
	const UFPSWeaponDefinition* GetCachedWeapon() const { return CachedWeapon; }
	const FVector& GetComponentOffsetLocation() const { return ComponentOffsetLocation; }
	const FRotator& GetComponentOffsetRotation() const { return ComponentOffsetRotation; }
	const FVector& GetLookSwayLocation() const { return LookSwayLocation; }
	const FVector& GetLookSwayRotation() const { return LookSwayRotation; }
	float GetMoveAlpha() const { return MoveAlpha; }
	float GetSprintAlpha() const { return SprintAlpha; }
	float GetLeftHandIKAlpha() const { return LeftHandIKAlpha; }
	const FVector& GetJumpLandLocation() const { return JumpLandLocation; }
	bool IsOnGroundForAnim() const { return bWasOnGround; }
	const FVector& GetRecoilLocation() const { return RecoilLocation; }
	const FVector& GetRecoilRotation() const { return RecoilRotation; }
	float GetAimAlignAlpha() const { return AimAlignAlpha; }
	const FVector& GetAimGunLocation() const { return AimGunLocation; }
	const FVector& GetAimDipLocation() const { return AimDipLocation; }
	float GetEndPlayRate() const { return EndPlayRate; }
	/** Sight reticle visibility (0..1). Game thread. */
	float GetReticleAlpha() const { return ReticleAlpha; }
	/** HUD crosshair opacity (0..1). Game thread. */
	float GetCrosshairAlpha() const { return CrosshairAlpha; }
	
	EFPSArmAction GetArmAction() const { return ArmAction; }
	float GetActionTime() const { return ActionTime; }
	float GetActionAlpha() const { return ActionAlpha; }
	
	/** Progress of the current action (0..1). The weapon mesh plays its own sequence at this phase. */
	float GetActionNormalizedTime() const { return ActionNormalizedTime; }
	/** Playback speed of the current action (s of sequence per s). The weapon converts it through the phase. */
	float GetActionPlayRate() const { return ActionPlayRate; }
	/** Length (s) of the current action's arms sequence; 0 = none. */
	float GetActionLength() const { return ActionLength; }
	
	/** The spare magazine is in the hand at the current point of the current action (game thread). */
	bool IsSpareMagazineVisible() const { return bSpareMagazineVisible; }
	
	/** AnimGraph node function: bind it to the "ActionMask" Layered Blend per Bone's On Become Relevant AND On Update.
 *  Switches the node's blend mask (pose 0) to ActionBlendMask when it changed. The node must use Blend Mode = Blend Mask,
 *  and the name must be a skeleton Blend Profile in Blend Mask mode. Worker thread. */
	UFUNCTION(BlueprintCallable, Category = "FPS|Animation|Action", meta = (BlueprintThreadSafe))
	void ApplyActionBlendMask(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);



protected:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual void NativeThreadSafeUpdateAnimation(float DeltaSeconds) override;

	/** The character these arms belong to. Null in the AnimBP editor preview. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Animation")
	TObjectPtr<AFPSPlayerCharacter> OwningCharacter;

	/** Current class's animation table. Can be null for a few frames on clients: use IsValid / property access. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Animation")
	TObjectPtr<const UFPSCharacterAnimationTable> CharacterAnimationTable;

	/** Used when there is no character (AnimBP editor preview). */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Animation|Preview")
	TObjectPtr<const UFPSCharacterAnimationTable> PreviewAnimationTable;

	/** Weapon settings used in the editor preview. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Animation|Preview")
	TObjectPtr<const UFPSWeaponDefinition> PreviewWeapon;
	
	/** Arms bone the procedural offsets move (the weapon root). Aim alignment is computed for this bone. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Animation")
	FName WeaponRootBone = TEXT("ik_hand_gun");

	// ---------- Outputs for the AnimGraph (direct members: fast path) ----------
	
	/** Sum of every procedural layer, applied to ik_hand_gun (view space; converted in Phase 2). */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Animation|Procedural")
	FVector WeaponOffsetLocation = FVector::ZeroVector;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Animation|Procedural")
	FRotator WeaponOffsetRotation = FRotator::ZeroRotator;

	/** 0 = hip, 1 = fully aimed (Phase 8). */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Animation|Procedural")
	float AimAlpha = 0.f;
	
	/** 0 = normal hold, 1 = full sprint (both styles). */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Animation|Sprint")
	float SprintAlpha = 0.f;
	
	/** Left arm IK strength: 1 = left hand on the weapon, 0 = left arm left in the authored pose (tactical sprint). */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Animation|Sprint")
	float LeftHandIKAlpha = 1.f;
	
	/** Weight of TacticalFreeArmPose on the left arm (0 = idle arm, 1 = resting arm). Inverse of LeftHandIKAlpha. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Animation|Sprint")
	float LeftArmRestAlpha = 0.f;
	
	/** WeaponOffset converted to the arms' component space: wire into "Transform (Modify) Bone" on ik_hand_gun. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Animation|Procedural")
	FVector ComponentOffsetLocation = FVector::ZeroVector;
	
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Animation|Procedural")
	FRotator ComponentOffsetRotation = FRotator::ZeroRotator;
	
	/** Aimed weapon root, absolute, arms' component space: the second "Transform (Modify) Bone" (Replace) on ik_hand_gun. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Animation|Aim")
	FVector AimGunLocation = FVector::ZeroVector;
	
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Animation|Aim")
	FRotator AimGunRotation = FRotator::ZeroRotator;
	
	/** Alpha of that node: AimAlpha when the weapon has a sight, otherwise 0 (no alignment possible). */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Animation|Aim")
	float AimAlignAlpha = 0.f;
	
	/** Which sequence the graph shows ("Blend Poses by EFPSArmAction" → Active Enum Value). */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Animation|Action")
	EFPSArmAction ArmAction = EFPSArmAction::None;
	/** Explicit time of that sequence (s): every Sequence Evaluator's Explicit Time reads it. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Animation|Action")
	float ActionTime = 0.f;
	/** Blend Stack → Animation Asset: the table's sequence for ArmAction (null = no action). */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Animation|Action")
	TObjectPtr<UAnimSequenceBase> ActionSequence;
	/** Blend Stack → Wanted Play Rate: seconds of sequence per second, the speed ActionTime advances at. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Animation|Action")
	float ActionPlayRate = 1.f;
	/** Blend Stack → Loop: only the shell-by-shell loop repeats. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Animation|Action")
	bool bActionLoops = false;
	/** "Blend Poses by bool" → Active Value: an action is playing (otherwise the base pose). */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Animation|Action")
	bool bHasAction = false;
	
	/** Blend mask of the current action (skeleton Blend Profile name). The graph's "ActionMask" Layered Blend per Bone
	 *  switches to it (SetBlendMask) when it changes. Kept from the last action while none plays. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FPS|Animation|Action")
	FName ActionBlendMask = NAME_None;

private:
	/** Game thread: copies settings when the weapon changes. */
	void RefreshWeaponSettings(const UFPSWeaponDefinition* Weapon);

	/** Game thread: fills Inputs from the character. */
	void GatherInputs();

	/** Worker thread: class state poses (grapple, hover…). Adds into the offset, returns the sway scale. */
	float UpdateStateOffsets(float DeltaSeconds, FVector& InOutLocation, FRotator& InOutRotation);
	
	/** Worker thread: AimAlpha toward 1 while State.Aiming, at the weapon's aim-in / aim-out speeds. */
	void UpdateAimAlpha(float DeltaSeconds);
	
	/** Worker thread: slow figure-eight breathing, reduced while aiming and by class states. */
	void ApplyBreathing(float DeltaSeconds, FVector& InOutLocation, FRotator& InOutRotation);
	
	/** Worker thread: weapon lags behind view turns (turn rate → clamped target → spring). */
	void ApplyLookSway(float DeltaSeconds, FVector& InOutLocation, FRotator& InOutRotation);
	
	/** Worker thread: walk/run figure-eight bob (blended by SprintAlpha), strafe roll, forward pull. */
	void ApplyMoveSway(float DeltaSeconds, FVector& InOutLocation, FRotator& InOutRotation);
	
	/** Worker thread: take-off kick and landing dip (scaled by fall speed), through a spring. */
	void ApplyJumpLand(float DeltaSeconds, FVector& InOutLocation, FRotator& InOutRotation);
	
	/** Worker thread: one randomized kick per new shot, into clamped springs. */
	void ApplyRecoil(float DeltaSeconds, FVector& InOutLocation, FRotator& InOutRotation);
	
	/** Worker thread: sprint weight; lowered style adds its offset, tactical style drives the pose blend + left hand IK. */
	void ApplySprint(float DeltaSeconds, FVector& InOutLocation, FRotator& InOutRotation);
	
	/** Worker thread: spring dip when the weapon comes up to the eye. */
	void ApplyAimDip(float DeltaSeconds, FVector& InOutLocation, FRotator& InOutRotation);
	
	/** Worker thread: absolute weapon root that puts the sight in front of the eye, with the motion layers on top. */
	void UpdateAimAlignment(const FVector& MotionLocation, const FRotator& MotionRotation);
	
	/** Worker thread: picks the action sequence and its time from the reload / rebolt states. */
	void UpdateArmAction(float DeltaSeconds);

	/** Weapon these settings come from (GC-safe; only compared on the game thread). */
	UPROPERTY(Transient)
	TObjectPtr<const UFPSWeaponDefinition> CachedWeapon;

	/** Copy of the weapon's settings: the worker thread reads only this. */
	FFPSWeaponProceduralAnimSettings Settings;

	FFPSArmAnimInputs Inputs;

	/** Blend of each Settings.StateOffsets entry (0..1). */
	TArray<float> StateOffsetAlphas;

	/** Combined sway multiplier from the active state offsets (later phases scale sway/bob/breathing by it). */
	float SwayScale = 1.f;
	
	/** Combined bob amplitude / cadence multipliers from the active state offsets (move sway only). */
	float BobScale = 1.f;
	
	float BobRateScale = 1.f;
	
	/** Breathing cycle position (radians, wraps every 4π so the half-frequency axes stay continuous). */
	float BreathingPhase = 0.f;
	
	/** Previous frame's control rotation, to measure the turn rate. */
	FRotator LastControlRotation = FRotator::ZeroRotator;
	bool bHasLastControlRotation = false;
	
	/** Look sway current offset (rotation stored as Pitch/Yaw/Roll in X/Y/Z) and its springs. */
	FVector LookSwayLocation = FVector::ZeroVector;
	FVector LookSwayRotation = FVector::ZeroVector;
	
	FVectorSpringState LookSwayLocationSpring;
	FVectorSpringState LookSwayRotationSpring;
	
	/** Step cycle (radians): π = one step. */
	float BobPhase = 0.f;
	/** Clock of the sway noise (s). Double: stays precise for hours without wrapping (a wrap would jump). */
	double SwayNoiseTime = 0.0;
	/** Steps taken since the start (continuous, never wrapped): the bob's per-step variation reads noise along it. */
	double BobCycle = 0.0;
	/** Per-instance noise offset: two players (or two respawns) never sway identically. */
	float NoiseSeed = 0.f;
	/** 0 = idle or airborne, 1 = full speed on the ground (smoothed). */
	float MoveAlpha = 0.f;
	/** 0 = on the ground, 1 = airborne (smoothed): blends the bob from steps to a smooth float. */
	float AirAlpha = 0.f;
	/** Directional lean (strafe roll, forward pull) and its springs. Rotation stored as Pitch/Yaw/Roll. */
	FVector MoveSwayLocation = FVector::ZeroVector;
	FVector MoveSwayRotation = FVector::ZeroVector;
	FVectorSpringState MoveSwayLocationSpring;
	FVectorSpringState MoveSwayRotationSpring;
	
	/** Previous frame's ground state, to detect take-off / landing. */
	bool bWasOnGround = true;
	bool bHasGroundState = false;
	/** Highest downward speed reached since leaving the ground (cm/s): the landing impulse scales with it. */
	float AirborneFallSpeed = 0.f;
	/** Jump / land offset and its springs (impulses are added to the spring velocities). Rotation stored as Pitch/Yaw/Roll. */
	FVector JumpLandLocation = FVector::ZeroVector;
	FVector JumpLandRotation = FVector::ZeroVector;
	FVectorSpringState JumpLandLocationSpring;
	FVectorSpringState JumpLandRotationSpring;
	
	/** Shot counter already turned into impulses. */
	int32 ProcessedShotCount = 0;
	bool bHasShotCount = false;
	/** Recoil offset and its springs (rotation stored as Pitch/Yaw/Roll). */
	FVector RecoilLocation = FVector::ZeroVector;
	FVector RecoilRotation = FVector::ZeroVector;
	FVectorSpringState RecoilLocationSpring;
	FVectorSpringState RecoilRotationSpring;
	/** Per-instance random stream: FMath::FRand's global state isn't safe on a worker thread. */
	FRandomStream RecoilRandom;
	
	/** Aim-in dip offset and its springs (rotation stored as Pitch/Yaw/Roll). */
	FVector AimDipLocation = FVector::ZeroVector;
	FVector AimDipRotation = FVector::ZeroVector;
	FVectorSpringState AimDipLocationSpring;
	FVectorSpringState AimDipRotationSpring;
	
	/** Presentation values from the aim blend, computed on the game thread (HUD + weapon material read them). */
	float ReticleAlpha = 0.f;
	float CrosshairAlpha = 1.f;
	/** Previous frame's aim input, to detect aim-in. */
	bool bWasAiming = false;
	
	/** Time since the current reload / rebolt started (s). */
	float ActionElapsed = 0.f;
	/** 0 = no action, 1 = an action is playing (smoothed): fades the sight alignment out during actions. */
	float ActionAlpha = 0.f;
	
	float ActionNormalizedTime = 0.f;
	
	/** Length of the current action's sequence (s), computed with the phase. */
	float ActionLength = 0.f;
	/** Previous frame's ability states, to detect starts / ends. */
	bool bWasReloading = false;
	bool bWasRebolting = false;
	/** Shot counter when ReloadEnd started: a new shot cuts it. */
	int32 EndShotCount = 0;
	
	/** Shot counter when the current reload started: if it changed by the reload's end, a shot interrupted it (no End). */
	int32 ReloadStartShotCount = 0;
	
	/** Playback speed of ReloadEnd: the loop's (LoopLength / ReloadTime), frozen when the End starts, so the
	 *  whole shell-by-shell reload keeps one rhythm. */
	float EndPlayRate = 1.f;
	
	/** The table's arms sequence for an action. Plain pointer read: the table is never modified at runtime,
	 *  so the worker thread may call it too. */
	UAnimSequenceBase* GetActionSequence(EFPSArmAction Action) const;
	
	/** The table's blend mask for an action (DefaultActionBlendMask when the action has none). Worker-thread safe:
	 *  plain reads of a table that never changes at runtime. */
	FName GetActionBlendMask(EFPSArmAction Action) const;
	/** Game thread: from last frame's action and time. */
	bool bSpareMagazineVisible = false;
	
	/** Mask last pushed to the ActionMask node (SetBlendMask rebuilds per-bone weights: only call it on a change).
 *  Written by ApplyActionBlendMask during the graph update. */
	FName AppliedActionBlendMask = NAME_None;

};
