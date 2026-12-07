#include "Component/FPSCameraRecoilComponent.h"
#include "GameFramework/PlayerController.h"   // APlayerController: GetControlRotation / SetControlRotation / GetPawn
#include "GameFramework/Pawn.h"               // APawn::FaceRotation
#include "Camera/PlayerCameraManager.h"       // APlayerCameraManager::LimitViewPitch, ViewPitchMin / ViewPitchMax

namespace
{
	/** Largest spring step (s): keeps the recovery spring stable at low frame rates. */
	constexpr float CameraRecoilMaxSpringStep = 1.f / 60.f;
	constexpr int32 CameraRecoilMaxSubsteps = 8;
}

UFPSCameraRecoilComponent::UFPSCameraRecoilComponent()
{
	PrimaryComponentTick.bCanEverTick = false;   // driven by AFPSPlayerController::PlayerTick
}

void UFPSCameraRecoilComponent::BeginPlay()
{
	Super::BeginPlay();
	RecoilRandom.GenerateNewSeed();
}

APlayerController* UFPSCameraRecoilComponent::GetOwningController() const
{
	return Cast<APlayerController>(GetOwner());
}

void UFPSCameraRecoilComponent::AddKick(const FFPSCameraRecoil& InSettings, bool bAiming)
{
	APlayerController* PC = GetOwningController();
	if (!PC || !PC->IsLocalController())
		return;

	Settings = InSettings;
	if (BurstShotIndex == 0)
		BurstPhase = RecoilRandom.FRandRange(-UE_PI, UE_PI);   // each burst starts its zig-zag on a different side

	// Size: random in [Min, Max], smaller while aiming, capped so the view never drifts too far from the aim point.
	const float AimScale = bAiming ? Settings.AimMultiplier : 1.f;
	const float Room = FMath::Max(Settings.MaxAccumulatedKick - KickOffset.Size(), 0.f);
	const float Kick = FMath::Min(RecoilRandom.FRandRange(Settings.Kick.Min, Settings.Kick.Max) * AimScale, Room);

	// Direction: 100 = straight up; a lower stat widens the cone, swept left/right by the zig-zag + noise.
	const float HalfCone = Settings.MaxHorizontalAngle * (1.f - Settings.RecoilDirection / 100.f);
	const float Sweep = FMath::Sin(BurstShotIndex * Settings.ZigZagFrequency + BurstPhase)
		+ RecoilRandom.FRandRange(-1.f, 1.f) * Settings.DirectionNoise;
	const float Angle = FMath::DegreesToRadians(HalfCone * FMath::Clamp(Sweep, -1.f, 1.f));

	const FVector Wanted(Kick * FMath::Cos(Angle), Kick * FMath::Sin(Angle), 0.f);   // X = Pitch up, Y = Yaw right
	KickOffset += ApplyViewDelta(*PC, Wanted);

	// A shot during recovery: recovery waits for the next delay, then restarts from the new offset.
	bRecovering = false;
	RecoverySpring.Reset();
	TimeSinceLastShot = 0.f;
	++BurstShotIndex;
	ExpectedControlRotation = PC->GetControlRotation();
}

void UFPSCameraRecoilComponent::UpdateRecoil(float DeltaSeconds)
{
	APlayerController* PC = GetOwningController();
	APawn* CurrentPawn = PC ? PC->GetPawn() : nullptr;
	if (!CurrentPawn || CurrentPawn != RecoilPawn.Get())
	{
		ResetRecoil();   // died / respawned / unpossessed: never carry recoil into another body
		RecoilPawn = CurrentPawn;
		return;
	}
	if (BurstShotIndex == 0)
		return;   // no burst: nothing to recover

	// 1) Counter-pull: whatever the player moved since our last write. Moving against the kick uses it up.
	const FRotator Current = PC->GetControlRotation();
	const FVector PlayerDelta(
		FRotator::NormalizeAxis(Current.Pitch - ExpectedControlRotation.Pitch),
		FRotator::NormalizeAxis(Current.Yaw - ExpectedControlRotation.Yaw),
		0.f);

	for (int32 Axis = 0; Axis < 2; ++Axis)
	{
		const float Offset = KickOffset[Axis];
		if (Offset * PlayerDelta[Axis] < 0.f)   // opposite signs = pulling against the kick
		{
			const float Absorbed = FMath::Min(FMath::Abs(PlayerDelta[Axis]), FMath::Abs(Offset));
			KickOffset[Axis] -= FMath::Sign(Offset) * Absorbed;

			// The target can't be further out than the offset itself (it would push the view away again).
			if (FMath::Abs(RecoveryTarget[Axis]) > FMath::Abs(KickOffset[Axis]))
				RecoveryTarget[Axis] = KickOffset[Axis];
		}
	}

	// 2) Recovery: after the delay, spring the offset back to the part that doesn't recover.
	TimeSinceLastShot += DeltaSeconds;
	if (TimeSinceLastShot >= Settings.RecoveryDelay)
	{
		if (!bRecovering)
		{
			bRecovering = true;
			RecoveryTarget = KickOffset * (1.f - Settings.RecoveryFraction);
		}

		FVector Next = KickOffset;
		float Remaining = DeltaSeconds;
		for (int32 Step = 0; Step < CameraRecoilMaxSubsteps && Remaining > UE_KINDA_SMALL_NUMBER; ++Step)
		{
			const float StepTime = FMath::Min(Remaining, CameraRecoilMaxSpringStep);
			Next = UKismetMathLibrary::VectorSpringInterp(Next, RecoveryTarget, RecoverySpring,
				Settings.RecoverySpring.Stiffness, Settings.RecoverySpring.CriticalDamping, StepTime,
				Settings.RecoverySpring.Mass);
			Remaining -= StepTime;
		}
		KickOffset += ApplyViewDelta(*PC, Next - KickOffset);

		// Settled: the burst is over. The non-recovered part simply stays in the view.
		if ((KickOffset - RecoveryTarget).IsNearlyZero(0.01f) && RecoverySpring.Velocity.IsNearlyZero(0.1f))
		{
			ResetRecoil();
			return;
		}
	}

	ExpectedControlRotation = PC->GetControlRotation();
}

void UFPSCameraRecoilComponent::ResetRecoil()
{
	KickOffset = FVector::ZeroVector;
	RecoveryTarget = FVector::ZeroVector;
	RecoverySpring.Reset();
	bRecovering = false;
	BurstShotIndex = 0;
	TimeSinceLastShot = 0.f;
}

FVector UFPSCameraRecoilComponent::ApplyViewDelta(APlayerController& PC, const FVector& Delta) const
{
	const FRotator Old = PC.GetControlRotation();
	FRotator New = Old;
	New.Pitch = FRotator::NormalizeAxis(Old.Pitch + Delta.X);   // -180..180 before the clamp
	New.Yaw = FRotator::ClampAxis(Old.Yaw + Delta.Y);
	if (APlayerCameraManager* CameraManager = PC.PlayerCameraManager)
		CameraManager->LimitViewPitch(New, CameraManager->ViewPitchMin, CameraManager->ViewPitchMax);

	PC.SetControlRotation(New);
	if (APawn* ControlledPawn = PC.GetPawn())
		ControlledPawn->FaceRotation(New, 0.f);   // same as UpdateRotation: the pawn's yaw follows the same frame

	return FVector(FRotator::NormalizeAxis(New.Pitch - Old.Pitch), FRotator::NormalizeAxis(New.Yaw - Old.Yaw), 0.f);
}
