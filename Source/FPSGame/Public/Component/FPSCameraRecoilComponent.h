#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"            // UActorComponent: base class
#include "Animation/FPSWeaponAnimSettings.h"      // FFPSCameraRecoil: by-value member
#include "Kismet/KismetMathLibrary.h"             // FVectorSpringState: by-value member
#include "FPSCameraRecoilComponent.generated.h"

class APawn;
class APlayerController;

/**
 * Destiny-style view punch, on the local PlayerController.
 * Each shot kicks the control rotation inside a cone (RecoilDirection stat); after a delay the view springs back.
 * Pulling against the kick counts as recovery (the view never springs back past where you aimed).
 * Not ticked: AFPSPlayerController::PlayerTick calls UpdateRecoil right after the look input is applied.
 */
UCLASS(ClassGroup = (FPS))
class FPSGAME_API UFPSCameraRecoilComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSCameraRecoilComponent();

	/** One shot: kicks the view now. Call on the locally controlled machine only. */
	void AddKick(const FFPSCameraRecoil& InSettings, bool bAiming);

	/** Every frame, after the player's look input: counter-pull + recovery. */
	void UpdateRecoil(float DeltaSeconds);

	/** Drops any pending recoil (death, respawn, possession change). */
	void ResetRecoil();

	// Debug
	const FVector& GetKickOffset() const { return KickOffset; }
	int32 GetBurstShotCount() const { return BurstShotIndex; }
	bool IsRecovering() const { return bRecovering; }

protected:
	virtual void BeginPlay() override;

private:
	APlayerController* GetOwningController() const;

	/** Adds Delta (X = Pitch up, Y = Yaw right, degrees) to the control rotation, pitch clamped to the camera limits.
	 *  Returns what was really applied (less than Delta at the pitch limit). */
	FVector ApplyViewDelta(APlayerController& PC, const FVector& Delta) const;

	/** Settings of the last shot (each weapon brings its own). */
	FFPSCameraRecoil Settings;

	/** How far recoil has pushed the view this burst (X = Pitch, Y = Yaw, Z unused), after counter-pull. */
	FVector KickOffset = FVector::ZeroVector;

	/** Where recovery stops: the part of KickOffset that doesn't come back (1 - RecoveryFraction). */
	FVector RecoveryTarget = FVector::ZeroVector;

	FVectorSpringState RecoverySpring;
	bool bRecovering = false;

	/** Shots in the current burst (0 = no burst). Drives the zig-zag. */
	int32 BurstShotIndex = 0;

	/** Random start of the zig-zag, drawn on each burst's first shot (radians). */
	float BurstPhase = 0.f;

	float TimeSinceLastShot = 0.f;

	/** Control rotation right after our last write: anything different next frame is the player's own input. */
	FRotator ExpectedControlRotation = FRotator::ZeroRotator;

	/** Pawn the current recoil belongs to: a new pawn (respawn) starts clean. */
	TWeakObjectPtr<APawn> RecoilPawn;

	FRandomStream RecoilRandom;
};
