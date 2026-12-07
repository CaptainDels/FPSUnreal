#include "Animation/FPSArmAnimInstance.h"
#include "Camera/CameraComponent.h"            
#include "Components/SkeletalMeshComponent.h" 
#include "AbilitySystemComponent.h"                    
#include "Character/FPSPlayerCharacter.h"               
#include "Component/FPSAbilitySystemComponent.h"        
#include "Data/FPSCharacterAnimationTable.h"            
#include "Data/FPSWeaponDefinition.h"                   
#include "GameFramework/CharacterMovementComponent.h"   
#include "GameFramework/Pawn.h"                        
#include "Data/FPSWeaponProceduralAnimData.h"   
#include "AbilitySystem/AttributeSets/FPSWeaponSet.h"   
#include "Animation/AnimSequenceBase.h"  
#include "LayeredBoneBlendLibrary.h"  
#include "Helpers/FPSGameplayTags.h"                    
#include "Animation/AnimSequenceBase.h"                    
#include "Animation/FPSAnimNotifyState_SpareMagazine.h"    

namespace
{
	/** Springs are integrated with at most this step: a hitch (loading, alt-tab) must not make them explode. */
	constexpr float ArmAnimMaxSpringStep = 1.f / 20.f;
	/** Look-sway tuning is expressed "per degree turned in one 60 Hz frame". */
	constexpr float ArmAnimLookSwayReferenceRate = 60.f;
	FVector RotatorToSpringVector(const FRotator& Rotator) { return FVector(Rotator.Pitch, Rotator.Yaw, Rotator.Roll); }
	FRotator SpringVectorToRotator(const FVector& Vector) { return FRotator(Vector.X, Vector.Y, Vector.Z); }
	/** 0 below Range.Min, 1 above Range.Max, smooth in between (a zero-width range acts as a threshold). */
	float AimFade(float Alpha, const FFloatInterval& Range)
	{
		return Range.Max > Range.Min ? FMath::SmoothStep(Range.Min, Range.Max, Alpha) : (Alpha >= Range.Max ? 1.f : 0.f);
	}
	/** Smooth, non-repeating noise in about [-1, 1]. Channel separates independent signals.
	 *  Two octaves at an irrational ratio: Perlin alone returns 0 at every integer (a hidden rhythm). */
	float SwayNoise(float Time, float Channel)
	{
		const float Noise = FMath::PerlinNoise1D(Time + Channel * 31.7f) * 0.67f
			+ FMath::PerlinNoise1D(Time * 2.31f + Channel * 17.3f) * 0.33f;
		return FMath::Clamp(Noise, -1.f, 1.f);
	}
	/** A hitch can't turn into a burst of recoil: at most this many shots are applied in one frame. */
	constexpr int32 ArmAnimMaxShotsPerFrame = 3;
}

void UFPSArmAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();

	OwningCharacter = Cast<AFPSPlayerCharacter>(TryGetPawnOwner());
	CharacterAnimationTable = OwningCharacter ? OwningCharacter->GetCharacterAnimationTable() : PreviewAnimationTable.Get();
	RefreshWeaponSettings(OwningCharacter ? OwningCharacter->GetWeaponDefinition() : PreviewWeapon.Get());
	RecoilRandom.GenerateNewSeed();
	NoiseSeed = RecoilRandom.FRandRange(0.f, 1000.f);   // this instance's own sway "personality"

}

void UFPSArmAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	if (!OwningCharacter)
	{
		OwningCharacter = Cast<AFPSPlayerCharacter>(TryGetPawnOwner());
		if (!OwningCharacter)
		{
			Inputs.bValid = false;   // editor preview: preview table/weapon, no live inputs
			return;
		}
	}

	// The class (table + weapon) can replicate after the arms start animating, or change.
	CharacterAnimationTable = OwningCharacter->GetCharacterAnimationTable();
	RefreshWeaponSettings(OwningCharacter->GetWeaponDefinition());

	GatherInputs();
	// Presentation (game thread): from last frame's worker result (the worker isn't running during this function).
	// AimAlignAlpha is 0 without a sight: the crosshair stays and no reticle shows.
	const FFPSProcAim& Aim = Settings.Aim;
	ReticleAlpha   = AimFade(AimAlignAlpha, Aim.ReticleFade);
	CrosshairAlpha = 1.f - AimFade(AimAlignAlpha, Aim.CrosshairFade);
	// Spare magazine: is last frame's action time inside the sequence's "Spare Magazine" window
	// (ArmAction / ActionTime come from the previous worker update, finished by now).
	bSpareMagazineVisible = UFPSAnimNotifyState_SpareMagazine::IsActiveAt(ActionSequence, ActionTime);

}

void UFPSArmAnimInstance::RefreshWeaponSettings(const UFPSWeaponDefinition* Weapon)
{
	const FFPSWeaponProceduralAnimSettings* WeaponSettings = Weapon ? Weapon->GetProceduralAnim() : nullptr;

	if (Weapon == CachedWeapon)
	{
#if WITH_EDITOR
		// Editor only: re-copy every frame so edits to the procedural asset during PIE apply immediately.
		// Game thread, before the worker update of this frame: no race with NativeThreadSafeUpdateAnimation.
		if (WeaponSettings)
		{
			Settings = *WeaponSettings;
			if (StateOffsetAlphas.Num() != Settings.StateOffsets.Num())
				StateOffsetAlphas.SetNumZeroed(Settings.StateOffsets.Num());   // state offsets added/removed live
		}
#endif
		return;
	}

	CachedWeapon = Weapon;
	Settings = WeaponSettings ? *WeaponSettings : FFPSWeaponProceduralAnimSettings();

	// New weapon, new list of class states: restart their blends from 0.
	StateOffsetAlphas.Init(0.f, Settings.StateOffsets.Num());
}


void UFPSArmAnimInstance::GatherInputs()
{
	const UCharacterMovementComponent* Movement = OwningCharacter->GetCharacterMovement();
	const UFPSAbilitySystemComponent* ASC = OwningCharacter->GetFPSAbilitySystemComponent();

	Inputs.ControlRotation = OwningCharacter->GetControlRotation();
	// Actual view → arms relation this frame (mesh yaw, head socket…): no hard-coded axis swap.
	// Camera relative to the arms (rotation + position): view-space offsets AND points (free hand) convert with it.
	const USkeletalMeshComponent* ArmsMesh = GetSkelMeshComponent();
	const UCameraComponent* ViewCamera = OwningCharacter->GetFirstPersonCamera();
	Inputs.ComponentFromView = (ArmsMesh && ViewCamera)
		? ViewCamera->GetComponentTransform().GetRelativeTransform(ArmsMesh->GetComponentTransform())
		: FTransform::Identity;
	// Sight relative to the weapon root, from the last evaluated pose. The weapon rides rigidly on that bone,
	// so the relation doesn't depend on our offsets: no feedback loop.
	const USkeletalMeshComponent* WeaponMesh = OwningCharacter->GetFirstPersonWeapon();
	const FFPSProcAim& Aim = Settings.Aim;
	Inputs.bHasSight = ArmsMesh && WeaponMesh
		&& WeaponMesh->DoesSocketExist(Aim.AimPointBone)
		&& ArmsMesh->DoesSocketExist(WeaponRootBone);
	if (Inputs.bHasSight)
	{
		// Sight frame = AimPoint with the axis correction applied in its own space.
		const FTransform SightWorld = FTransform(Aim.SightRotation) * WeaponMesh->GetSocketTransform(Aim.AimPointBone);
		Inputs.SightInWeaponRoot = SightWorld.GetRelativeTransform(ArmsMesh->GetSocketTransform(WeaponRootBone));
	}
	Inputs.Velocity        = OwningCharacter->GetVelocity();
	Inputs.MaxSpeed        = Movement ? Movement->GetMaxSpeed() : 0.f;
	Inputs.bIsFalling      = Movement && Movement->IsFalling();
	Inputs.bIsOnGround = Movement && Movement->IsMovingOnGround();
	Inputs.bIsAiming       = ASC && ASC->HasMatchingGameplayTag(TAG_State_Aiming);
	Inputs.bIsSprinting    = ASC && ASC->HasMatchingGameplayTag(TAG_State_Sprinting);
	Inputs.ShotCount = OwningCharacter->GetLocalShotCount();

	// Reload / rebolt: the tags come from the abilities (predicted on the owning client), the timing from the weapon set.
	Inputs.bIsReloading = ASC && ASC->HasMatchingGameplayTag(TAG_State_Reloading);
	Inputs.bIsRebolting = ASC && ASC->HasMatchingGameplayTag(TAG_State_Rebolting);
	bool bFoundReloadTime = false;
	const float ReloadTimeValue = ASC ? ASC->GetGameplayAttributeValue(UFPSWeaponSet::GetReloadTimeAttribute(), bFoundReloadTime) : 0.f;
	Inputs.ReloadTime = bFoundReloadTime ? ReloadTimeValue : 0.f;
	Inputs.RechamberDuration = OwningCharacter->GetRechamberDuration();
	// Sequence lengths read here (game thread) so the worker never touches the assets.
	const UFPSCharacterAnimationTable* Table = CharacterAnimationTable;
	auto LengthOf = [](const UAnimSequenceBase* Sequence) { return Sequence ? Sequence->GetPlayLength() : 0.f; };
	Inputs.bReloadStartLoadsRound = Table && Table->bReloadStartLoadsRound;
	Inputs.ReloadLength      = Table ? LengthOf(Table->ReloadSequence) : 0.f;
	Inputs.ReloadStartLength = Table ? LengthOf(Table->ReloadStartSequence) : 0.f;
	Inputs.ReloadLoopLength  = Table ? LengthOf(Table->ReloadLoopSequence) : 0.f;
	Inputs.ReloadEndLength   = Table ? LengthOf(Table->ReloadEndSequence) : 0.f;
	Inputs.RechamberLength   = Table ? LengthOf(Table->RechamberSequence) : 0.f;
	
	Inputs.ActiveStateOffsets.SetNum(Settings.StateOffsets.Num());
	for (int32 Index = 0; Index < Settings.StateOffsets.Num(); ++Index)
	{
		const FGameplayTag& StateTag = Settings.StateOffsets[Index].StateTag;
		Inputs.ActiveStateOffsets[Index] = ASC && StateTag.IsValid() && ASC->HasMatchingGameplayTag(StateTag);
	}

	Inputs.bValid = true;
}

void UFPSArmAnimInstance::NativeThreadSafeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeThreadSafeUpdateAnimation(DeltaSeconds);
	// ---------- Worker thread: only this instance's own data (Settings, Inputs, our members) ----------
	// ---------- Pose layers: how the weapon is held at the hip (aiming replaces them) ----------
	FVector PoseLocation = Settings.Base.HipLocation;
	FRotator PoseRotation = Settings.Base.HipRotation;
	// Class states (grapple, hover, charge…). Also gives the sway scale for the motion layers.
	SwayScale = UpdateStateOffsets(DeltaSeconds, PoseLocation, PoseRotation);
	// Aim blend: every motion layer is scaled by it.
	UpdateAimAlpha(DeltaSeconds);
	ApplySprint(DeltaSeconds, PoseLocation, PoseRotation);
	// Reload / rechamber: which table sequence plays and at what time (the graph blends to it).
	UpdateArmAction(DeltaSeconds);
	// ---------- Motion layers: on top of the hip pose AND of the aimed pose ----------
	FVector MotionLocation = FVector::ZeroVector;
	FRotator MotionRotation = FRotator::ZeroRotator;
	ApplyBreathing(DeltaSeconds, MotionLocation, MotionRotation);
	ApplyLookSway(DeltaSeconds, MotionLocation, MotionRotation);
	ApplyMoveSway(DeltaSeconds, MotionLocation, MotionRotation);
	ApplyJumpLand(DeltaSeconds, MotionLocation, MotionRotation);
	ApplyRecoil(DeltaSeconds, MotionLocation, MotionRotation);
	ApplyAimDip(DeltaSeconds, MotionLocation, MotionRotation);
	// ---------- Outputs: always last ----------
	// Hip: pose + motion, view space (debug) …
	WeaponOffsetLocation = PoseLocation + MotionLocation;
	WeaponOffsetRotation = PoseRotation + MotionRotation;
	// … converted to the arms' component space for the additive node.
	// A vector: rotate it. A rotation: conjugate it (same rotation, expressed around the component's axes).
	const FQuat ComponentFromViewRotation = Inputs.ComponentFromView.GetRotation();
	ComponentOffsetLocation = ComponentFromViewRotation.RotateVector(WeaponOffsetLocation);
	ComponentOffsetRotation = (ComponentFromViewRotation * WeaponOffsetRotation.Quaternion() * ComponentFromViewRotation.Inverse()).Rotator();
	// Aimed: absolute root transform for the replace node (motion only, the hip pose doesn't apply).
	UpdateAimAlignment(MotionLocation, MotionRotation);

}

float UFPSArmAnimInstance::UpdateStateOffsets(float DeltaSeconds, FVector& InOutLocation, FRotator& InOutRotation)
{
	float CombinedSwayScale = 1.f;
	float CombinedBobScale = 1.f;
	float CombinedBobRate = 1.f;
	const int32 Count = FMath::Min(Settings.StateOffsets.Num(), StateOffsetAlphas.Num());
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FFPSProcStateOffset& Offset = Settings.StateOffsets[Index];
		const bool bActive = Inputs.bValid && Inputs.ActiveStateOffsets.IsValidIndex(Index) && Inputs.ActiveStateOffsets[Index];
		float& Alpha = StateOffsetAlphas[Index];
		Alpha = FMath::FInterpTo(Alpha, bActive ? 1.f : 0.f, DeltaSeconds, Offset.BlendSpeed);
		InOutLocation += Offset.Location * Alpha;
		InOutRotation += Offset.Rotation * Alpha;
		CombinedSwayScale *= FMath::Lerp(1.f, Offset.SwayMultiplier, Alpha);
		// Blended by the same alpha: entering / leaving the state never pops the bob.
		CombinedBobScale  *= FMath::Lerp(1.f, Offset.BobMultiplier, Alpha);
		CombinedBobRate   *= FMath::Lerp(1.f, Offset.BobFrequencyMultiplier, Alpha);
	}
	BobScale = CombinedBobScale;
	BobRateScale = CombinedBobRate;
	return CombinedSwayScale;
}

void UFPSArmAnimInstance::UpdateAimAlpha(float DeltaSeconds)
{
	const bool bWantsAim = Inputs.bValid && Inputs.bIsAiming;
	const float BlendSpeed = bWantsAim ? Settings.Aim.AimInSpeed : Settings.Aim.AimOutSpeed;
	AimAlpha = FMath::FInterpTo(AimAlpha, bWantsAim ? 1.f : 0.f, DeltaSeconds, BlendSpeed);
}
void UFPSArmAnimInstance::ApplyBreathing(float DeltaSeconds, FVector& InOutLocation, FRotator& InOutRotation)
{
	const FFPSProcBreathing& Breathing = Settings.Breathing;

	// Noise clock (first motion layer every frame: the move sway reads its own step clock).
	SwayNoiseTime += DeltaSeconds;
	const float NoiseTime = static_cast<float>(SwayNoiseTime);

	// Breath-to-breath variation: speed and depth wander slowly, so no two breaths are the same.
	const float RateScale  = 1.f + Breathing.FrequencyVariation * SwayNoise(NoiseTime * 0.2f,  NoiseSeed + 1.f);
	const float DepthScale = 1.f + Breathing.AmplitudeVariation * SwayNoise(NoiseTime * 0.25f, NoiseSeed + 2.f);

	// One cycle = one breath. Wrap at 4π: the half-frequency terms (sin(phase/2)) complete their cycle there too.
	// A varying rate keeps the phase continuous (only its speed changes).
	BreathingPhase = FMath::Fmod(BreathingPhase + DeltaSeconds * Breathing.Frequency * RateScale * UE_TWO_PI, 2.f * UE_TWO_PI);

	// Steadier while aiming and in class states that ask for it.
	const float Scale = FMath::Lerp(1.f, Breathing.AimMultiplier, AimAlpha) * SwayScale;
	if (Scale <= KINDA_SMALL_NUMBER)
		return;

	const float Phase = BreathingPhase;
	const float HalfPhase = 0.5f * Phase;
	// Vertical follows the breath; horizontal and yaw/roll at half frequency → a lazy figure-eight, not a piston.
	// The constant offsets de-synchronize the axes so no two peak at the same moment.
	const FVector BreathLocation(
		Breathing.AmplitudeLocation.X * FMath::Sin(HalfPhase + 1.3f),   // forward / back
		Breathing.AmplitudeLocation.Y * FMath::Sin(HalfPhase),          // left / right
		Breathing.AmplitudeLocation.Z * FMath::Sin(Phase));             // up / down
	const FRotator BreathRotation(
		Breathing.AmplitudeRotation.Pitch * FMath::Sin(Phase + 0.6f),
		Breathing.AmplitudeRotation.Yaw   * FMath::Sin(HalfPhase + 0.9f),
		Breathing.AmplitudeRotation.Roll  * FMath::Sin(HalfPhase + 2.1f));

	// Drift: slow random wander of the hands, independent on every axis (never repeats, never syncs with the breath).
	const float DriftTime = NoiseTime * Breathing.DriftSpeed;
	const FVector DriftLocation(
		Breathing.DriftLocation.X * SwayNoise(DriftTime, NoiseSeed + 3.f),
		Breathing.DriftLocation.Y * SwayNoise(DriftTime, NoiseSeed + 4.f),
		Breathing.DriftLocation.Z * SwayNoise(DriftTime, NoiseSeed + 5.f));
	const FRotator DriftRotation(
		Breathing.DriftRotation.Pitch * SwayNoise(DriftTime, NoiseSeed + 6.f),
		Breathing.DriftRotation.Yaw   * SwayNoise(DriftTime, NoiseSeed + 7.f),
		Breathing.DriftRotation.Roll  * SwayNoise(DriftTime, NoiseSeed + 8.f));

	InOutLocation += (BreathLocation * DepthScale + DriftLocation) * Scale;
	InOutRotation += (BreathRotation * DepthScale + DriftRotation) * Scale;
}


void UFPSArmAnimInstance::ApplyLookSway(float DeltaSeconds, FVector& InOutLocation, FRotator& InOutRotation)
{
	const FFPSProcLookSway& LookSway = Settings.LookSway;
	FVector TargetLocation = FVector::ZeroVector;
	FVector TargetRotation = FVector::ZeroVector;   // Pitch, Yaw, Roll
	if (Inputs.bValid && DeltaSeconds > KINDA_SMALL_NUMBER)
	{
		if (bHasLastControlRotation)
		{
			// Turn rate in °/s (FindDeltaAngleDegrees handles the 359° → 1° wrap), expressed in "degrees per 60 Hz frame".
			const float YawTurn = FMath::FindDeltaAngleDegrees(LastControlRotation.Yaw, Inputs.ControlRotation.Yaw)
				/ DeltaSeconds / ArmAnimLookSwayReferenceRate;
			const float PitchTurn = FMath::FindDeltaAngleDegrees(LastControlRotation.Pitch, Inputs.ControlRotation.Pitch)
				/ DeltaSeconds / ArmAnimLookSwayReferenceRate;
			const float Scale = FMath::Lerp(1.f, LookSway.AimMultiplier, AimAlpha) * SwayScale;
			// Positive settings: the weapon leads the turn (muzzle toward where you're turning, banks into it).
			// Negative settings: it lags behind instead. View space: +Y right, +Z up, +Yaw right, +Pitch up.
			TargetLocation = FVector(0.f, YawTurn, PitchTurn) * (LookSway.LocationPerDegree * Scale);
			TargetRotation = FVector(
				PitchTurn * LookSway.RotationPerDegree,   // pitch: muzzle up when looking up
				YawTurn   * LookSway.RotationPerDegree,   // yaw: muzzle right when turning right
				YawTurn   * LookSway.RollPerDegree)       // roll: bank into the turn
				* Scale;
			// Fast flicks saturate instead of throwing the weapon off screen.
			const FVector MaxLocation = LookSway.MaxLocation.GetAbs();
			const FVector MaxRotation = RotatorToSpringVector(LookSway.MaxRotation).GetAbs();
			TargetLocation = TargetLocation.BoundToBox(-MaxLocation, MaxLocation);
			TargetRotation = TargetRotation.BoundToBox(-MaxRotation, MaxRotation);
		}
		LastControlRotation = Inputs.ControlRotation;
		bHasLastControlRotation = true;
	}
	else
	{
		bHasLastControlRotation = false;   // no character / preview: restart cleanly (no huge first delta)
	}
	// Spring toward the target. TargetVelocityAmount 0: the target is noisy per-frame input, smooth it rather than chase it.
	const float SpringStep = FMath::Min(DeltaSeconds, ArmAnimMaxSpringStep);
	const FFPSProcSpring& Spring = LookSway.Spring;
	LookSwayLocation = UKismetMathLibrary::VectorSpringInterp(LookSwayLocation, TargetLocation, LookSwayLocationSpring,
		Spring.Stiffness, Spring.CriticalDamping, SpringStep, Spring.Mass, /*TargetVelocityAmount=*/0.f);
	LookSwayRotation = UKismetMathLibrary::VectorSpringInterp(LookSwayRotation, TargetRotation, LookSwayRotationSpring,
		Spring.Stiffness, Spring.CriticalDamping, SpringStep, Spring.Mass, /*TargetVelocityAmount=*/0.f);
	InOutLocation += LookSwayLocation;
	InOutRotation += SpringVectorToRotator(LookSwayRotation);
}

void UFPSArmAnimInstance::ApplyMoveSway(float DeltaSeconds, FVector& InOutLocation, FRotator& InOutRotation)
{
	const FFPSProcMoveSway& MoveSway = Settings.MoveSway;
	const FFPSProcBob& Run = MoveSway.Run;
	const FFPSProcBob& Sprint = MoveSway.Sprint;
	// Velocity in the view's yaw frame: X = forward, Y = right (pitch ignored: looking down doesn't change the stride).
	const FRotator ViewYaw(0.f, Inputs.ControlRotation.Yaw, 0.f);
	const FVector LocalVelocity = Inputs.bValid ? ViewYaw.UnrotateVector(Inputs.Velocity) : FVector::ZeroVector;
	const float GroundSpeed = LocalVelocity.Size2D();
	const bool bGrounded = Inputs.bValid && Inputs.bIsOnGround;   // hover / grapple / jump all count as airborne
	// Run ↔ sprint parameters, blended by the sprint (already updated this frame by ApplySprint).
	const float ReferenceSpeed = FMath::Lerp(Run.ReferenceSpeed, Sprint.ReferenceSpeed, SprintAlpha);
	const float StepFrequency  = FMath::Lerp(Run.StepFrequency, Sprint.StepFrequency, SprintAlpha);
	const FVector BobLocation  = FMath::Lerp(Run.BobLocation, Sprint.BobLocation, SprintAlpha);
	const FRotator BobRotation = Run.BobRotation + (Sprint.BobRotation - Run.BobRotation) * SprintAlpha;
	const float SpeedRatio = GroundSpeed / ReferenceSpeed;
	const float Scale = FMath::Lerp(1.f, MoveSway.AimMultiplier, AimAlpha) * SwayScale;
	// Ground: bob follows the speed. Air: a fixed share of it, so the weapon keeps floating even on a standing jump.
	AirAlpha = FMath::FInterpTo(AirAlpha, (Inputs.bValid && !bGrounded) ? 1.f : 0.f, DeltaSeconds, MoveSway.BlendSpeed);
	const float GroundTarget = bGrounded ? FMath::Clamp(SpeedRatio, 0.f, 1.f) : 0.f;
	const float AirTarget    = (Inputs.bValid && !bGrounded) ? MoveSway.AirBobMultiplier : 0.f;
	MoveAlpha = FMath::FInterpTo(MoveAlpha, FMath::Max(GroundTarget, AirTarget), DeltaSeconds, MoveSway.BlendSpeed);

	// ---------- Figure-eight bob ----------
	// π per step on the ground (cadence follows speed); a constant slow float in the air. Never reset: no jump.
	// BobRateScale: class states (hover) slow the rhythm down.
	const float PhaseRate = FMath::Lerp(StepFrequency * SpeedRatio, MoveSway.AirStepFrequency, AirAlpha) * BobRateScale;
	BobPhase = FMath::Fmod(BobPhase + DeltaSeconds * PhaseRate * UE_PI, UE_TWO_PI);
	BobCycle += DeltaSeconds * PhaseRate;   // in steps, never wrapped: the per-step variation reads noise along it

	const float BobWeight = MoveAlpha * Scale * BobScale;
	if (BobWeight > KINDA_SMALL_NUMBER)
	{
		// Step-to-step variation: each step's dip, side swing and tilt differ a little (the cadence itself stays exact).
		// 0.7 noise cycles per step: the change spreads over one to two steps, so it never pops.
		const float StepTime  = static_cast<float>(BobCycle) * 0.7f;
		const float DipScale  = 1.f + MoveSway.StepVariation * SwayNoise(StepTime, NoiseSeed + 11.f);
		const float SideScale = 1.f + MoveSway.StepVariation * SwayNoise(StepTime, NoiseSeed + 12.f);
		const float TiltScale = 1.f + MoveSway.StepVariation * SwayNoise(StepTime, NoiseSeed + 13.f);

		// Ground: -|sin| = a dip per step (sharp contact). Air: -sin² = same rhythm, but smooth (nothing to step on).
		const float SinPhase = FMath::Sin(BobPhase);
		const float StepDip  = FMath::Lerp(-FMath::Abs(SinPhase), -SinPhase * SinPhase, AirAlpha) * DipScale;
		const float StepSide = SinPhase * SideScale;   // left on one step, right on the next
		InOutLocation += FVector(0.f, BobLocation.Y * StepSide, BobLocation.Z * StepDip) * BobWeight;
		InOutRotation += FRotator(
			BobRotation.Pitch * StepDip,
			BobRotation.Yaw   * StepSide * TiltScale,
			BobRotation.Roll  * StepSide * TiltScale) * BobWeight;
	}

	// ---------- Directional lean (spring) ----------
	// Strafe → roll; forward → pull (ForwardPull < 0 = toward you). Ratios clamped to the reference speed.
	const float StrafeRatio  = Inputs.bValid ? FMath::Clamp(LocalVelocity.Y / ReferenceSpeed, -1.f, 1.f) : 0.f;
	const float ForwardRatio = Inputs.bValid ? FMath::Clamp(LocalVelocity.X / ReferenceSpeed, -1.f, 1.f) : 0.f;
	const float LeanWeight   = (bGrounded ? 1.f : 0.5f) * Scale;   // half the lean in the air
	const FVector TargetLocation(MoveSway.ForwardPull * ForwardRatio * LeanWeight, 0.f, 0.f);
	const FVector TargetRotation(0.f, 0.f, MoveSway.StrafeRoll * StrafeRatio * LeanWeight);   // Pitch, Yaw, Roll
	const float SpringStep = FMath::Min(DeltaSeconds, ArmAnimMaxSpringStep);
	const FFPSProcSpring& Spring = MoveSway.Spring;
	MoveSwayLocation = UKismetMathLibrary::VectorSpringInterp(MoveSwayLocation, TargetLocation, MoveSwayLocationSpring,
		Spring.Stiffness, Spring.CriticalDamping, SpringStep, Spring.Mass, /*TargetVelocityAmount=*/0.f);
	MoveSwayRotation = UKismetMathLibrary::VectorSpringInterp(MoveSwayRotation, TargetRotation, MoveSwayRotationSpring,
		Spring.Stiffness, Spring.CriticalDamping, SpringStep, Spring.Mass, /*TargetVelocityAmount=*/0.f);
	InOutLocation += MoveSwayLocation;
	InOutRotation += SpringVectorToRotator(MoveSwayRotation);
}


void UFPSArmAnimInstance::ApplySprint(float DeltaSeconds, FVector& InOutLocation, FRotator& InOutRotation)
{
	const FFPSProcSprint& Sprint = Settings.Sprint;

	const float GroundSpeed = Inputs.bValid ? Inputs.Velocity.Size2D() : 0.f;
	const bool bWantsSprint = Inputs.bValid && Inputs.bIsSprinting && GroundSpeed >= Sprint.MinSpeed;
	SprintAlpha = FMath::FInterpTo(SprintAlpha, bWantsSprint ? 1.f : 0.f, DeltaSeconds,
		bWantsSprint ? Sprint.BlendInSpeed : Sprint.BlendOutSpeed);

	const bool bTactical = Sprint.Style == EFPSSprintStyle::Tactical;

	// Weapon hold: in both styles an offset of the weapon root (the right hand follows through IK).
	InOutLocation += (bTactical ? Sprint.TacticalLocation : Sprint.LoweredLocation) * SprintAlpha;
	InOutRotation += (bTactical ? Sprint.TacticalRotation : Sprint.LoweredRotation) * SprintAlpha;

	// Tactical: the left hand lets go of the weapon (IK off) while the left arm blends into its rest pose.
	LeftArmRestAlpha = bTactical ? SprintAlpha : 0.f;
	LeftHandIKAlpha  = 1.f - LeftArmRestAlpha;
}

void UFPSArmAnimInstance::ApplyJumpLand(float DeltaSeconds, FVector& InOutLocation, FRotator& InOutRotation)
{
	const FFPSProcJumpLand& JumpLand = Settings.JumpLand;
	// The springs run at full (hip) strength; aiming scales only what is applied at the end, separately for
	// location and rotation. Aiming mid-air fades the pitch out smoothly instead of waiting for the spring.
	const float Scale = SwayScale;
	// ---------- Impulses on take-off / landing ----------
	if (Inputs.bValid)
	{
		const bool bOnGround = Inputs.bIsOnGround;
		// Only react to a real transition (not on the first frame we see the character).
		if (bHasGroundState && bOnGround != bWasOnGround)
		{
			if (!bOnGround)
			{
				// Take-off: a real jump (going up) gets the full kick; stepping off a ledge only a fraction.
				const float JumpStrength = (Inputs.Velocity.Z > KINDA_SMALL_NUMBER ? 1.f : 0.3f) * Scale;
				JumpLandLocationSpring.Velocity += JumpLand.JumpLocationImpulse * JumpStrength;
				JumpLandRotationSpring.Velocity += RotatorToSpringVector(JumpLand.JumpRotationImpulse) * JumpStrength;
			}
			else
			{
				// Landing: proportional to the fastest fall since take-off (the landing frame's velocity is already ~0).
				const float LandStrength = (FMath::Min(AirborneFallSpeed, JumpLand.MaxLandSpeed) / 100.f) * Scale;
				JumpLandLocationSpring.Velocity += JumpLand.LandLocationImpulsePer100 * LandStrength;
				JumpLandRotationSpring.Velocity += RotatorToSpringVector(JumpLand.LandRotationImpulsePer100) * LandStrength;
			}
			AirborneFallSpeed = 0.f;   // fresh measurement for the next airborne phase
		}
		if (!bOnGround)
			AirborneFallSpeed = FMath::Max(AirborneFallSpeed, -Inputs.Velocity.Z);   // downward speed is -Z
		bWasOnGround = bOnGround;
		bHasGroundState = true;
	}
	else
	{
		bHasGroundState = false;   // preview / no character: no impulse on the first real frame
	}
	// ---------- Continuous airborne offset ----------
	// Going up: weapon held lowered (scales with the rising speed). Going down: muzzle lifts (scales with the fall speed).
	// Through the apex the vertical speed crosses 0, so the target slides from one to the other without a jump.
	FVector AirTargetLocation = FVector::ZeroVector;
	FVector AirTargetRotation = FVector::ZeroVector;
	if (Inputs.bValid && !Inputs.bIsOnGround)
	{
		const float VerticalSpeed = Inputs.Velocity.Z;
		if (VerticalSpeed > 0.f)
		{
			const float RiseStrength = (FMath::Min(VerticalSpeed, JumpLand.MaxRiseOffsetSpeed) / 100.f) * Scale;
			AirTargetLocation = JumpLand.RiseLocationPer100 * RiseStrength;
			AirTargetRotation = RotatorToSpringVector(JumpLand.RiseRotationPer100) * RiseStrength;
		}
		else
		{
			const float FallStrength = (FMath::Min(-VerticalSpeed, JumpLand.MaxFallOffsetSpeed) / 100.f) * Scale;
			AirTargetLocation = JumpLand.FallLocationPer100 * FallStrength;
			AirTargetRotation = RotatorToSpringVector(JumpLand.FallRotationPer100) * FallStrength;
		}
	}
	// The spring follows that target (smooth tilt-in, smooth return on landing); the impulses above add on top.
	const float SpringStep = FMath::Min(DeltaSeconds, ArmAnimMaxSpringStep);
	const FFPSProcSpring& Spring = JumpLand.Spring;
	JumpLandLocation = UKismetMathLibrary::VectorSpringInterp(JumpLandLocation, AirTargetLocation, JumpLandLocationSpring,
		Spring.Stiffness, Spring.CriticalDamping, SpringStep, Spring.Mass, /*TargetVelocityAmount=*/0.f);
	JumpLandRotation = UKismetMathLibrary::VectorSpringInterp(JumpLandRotation, AirTargetRotation, JumpLandRotationSpring,
		Spring.Stiffness, Spring.CriticalDamping, SpringStep, Spring.Mass, /*TargetVelocityAmount=*/0.f);

	// ---------- Apply, aim-scaled ----------
	// Rotation is what moves a red dot off centre (it shows where the barrel points); a small translation doesn't.
	const float LocationAimScale = FMath::Lerp(1.f, JumpLand.AimMultiplier, AimAlpha);
	const float RotationAimScale = FMath::Lerp(1.f, JumpLand.AimRotationMultiplier, AimAlpha);
	InOutLocation += JumpLandLocation * LocationAimScale;
	InOutRotation += SpringVectorToRotator(JumpLandRotation * RotationAimScale);
}


void UFPSArmAnimInstance::ApplyRecoil(float DeltaSeconds, FVector& InOutLocation, FRotator& InOutRotation)
{
	const FFPSProcRecoil& Recoil = Settings.Recoil;

	if (Inputs.bValid)
	{
		// First frame: adopt the current count (shots fired before the arms existed don't kick).
		if (!bHasShotCount)
		{
			ProcessedShotCount = Inputs.ShotCount;
			bHasShotCount = true;
		}

		const int32 NewShots = FMath::Clamp(Inputs.ShotCount - ProcessedShotCount, 0, ArmAnimMaxShotsPerFrame);
		ProcessedShotCount = Inputs.ShotCount;

		const float KickScale = FMath::Lerp(1.f, Recoil.AimMultiplier, AimAlpha) * Recoil.Snappiness;
		for (int32 Shot = 0; Shot < NewShots; ++Shot)
		{
			// Kick back (toward you = -X), up (+Z), sideways (±Y); muzzle up (+Pitch), random yaw / roll.
			const FVector LocationKick(
				-RecoilRandom.FRandRange(Recoil.KickBack.Min, Recoil.KickBack.Max),
				 RecoilRandom.FRandRange(Recoil.KickSide.Min, Recoil.KickSide.Max),
				 RecoilRandom.FRandRange(Recoil.KickUp.Min, Recoil.KickUp.Max));
			const FVector RotationKick(
				RecoilRandom.FRandRange(Recoil.Pitch.Min, Recoil.Pitch.Max),
				RecoilRandom.FRandRange(Recoil.Yaw.Min, Recoil.Yaw.Max),
				RecoilRandom.FRandRange(Recoil.Roll.Min, Recoil.Roll.Max));

			// Impulse = velocity: the spring snaps the weapon out, then pulls it back to rest.
			RecoilLocationSpring.Velocity += LocationKick * KickScale;
			RecoilRotationSpring.Velocity += RotationKick * KickScale;
		}
	}
	else
	{
		bHasShotCount = false;
	}

	// Target is rest; the spring's own clamp caps full-auto build-up (and kills the velocity at the limit).
	const float SpringStep = FMath::Min(DeltaSeconds, ArmAnimMaxSpringStep);
	const FFPSProcSpring& Spring = Recoil.Spring;
	const FVector MaxLocation = Recoil.MaxLocation.GetAbs();
	const FVector MaxRotation = RotatorToSpringVector(Recoil.MaxRotation).GetAbs();

	RecoilLocation = UKismetMathLibrary::VectorSpringInterp(RecoilLocation, FVector::ZeroVector, RecoilLocationSpring,
		Spring.Stiffness, Spring.CriticalDamping, SpringStep, Spring.Mass, /*TargetVelocityAmount=*/0.f,
		/*bClamp=*/true, -MaxLocation, MaxLocation);
	RecoilRotation = UKismetMathLibrary::VectorSpringInterp(RecoilRotation, FVector::ZeroVector, RecoilRotationSpring,
		Spring.Stiffness, Spring.CriticalDamping, SpringStep, Spring.Mass, /*TargetVelocityAmount=*/0.f,
		/*bClamp=*/true, -MaxRotation, MaxRotation);

	InOutLocation += RecoilLocation;
	InOutRotation += SpringVectorToRotator(RecoilRotation);
}

void UFPSArmAnimInstance::ApplyAimDip(float DeltaSeconds, FVector& InOutLocation, FRotator& InOutRotation)
{
	const FFPSProcAim& Aim = Settings.Aim;
	const bool bAiming = Inputs.bValid && Inputs.bIsAiming;

	// Aim-in: one velocity impulse, the spring does the dip and the settle.
	if (bAiming && !bWasAiming)
	{
		AimDipLocationSpring.Velocity += Aim.AimInDipLocation;
		AimDipRotationSpring.Velocity += RotatorToSpringVector(Aim.AimInDipRotation);
	}
	bWasAiming = bAiming;

	const float SpringStep = FMath::Min(DeltaSeconds, ArmAnimMaxSpringStep);
	const FFPSProcSpring& Spring = Aim.DipSpring;
	AimDipLocation = UKismetMathLibrary::VectorSpringInterp(AimDipLocation, FVector::ZeroVector, AimDipLocationSpring,
		Spring.Stiffness, Spring.CriticalDamping, SpringStep, Spring.Mass, /*TargetVelocityAmount=*/0.f);
	AimDipRotation = UKismetMathLibrary::VectorSpringInterp(AimDipRotation, FVector::ZeroVector, AimDipRotationSpring,
		Spring.Stiffness, Spring.CriticalDamping, SpringStep, Spring.Mass, /*TargetVelocityAmount=*/0.f);

	InOutLocation += AimDipLocation;
	InOutRotation += SpringVectorToRotator(AimDipRotation);
}

void UFPSArmAnimInstance::UpdateAimAlignment(const FVector& MotionLocation, const FRotator& MotionRotation)
{
	const bool bCanAlign = Inputs.bValid && Inputs.bHasSight;
	// During a reload / rechamber the authored animation owns the gun: the sight alignment fades out.
	AimAlignAlpha = bCanAlign ? AimAlpha * (1.f - ActionAlpha) : 0.f;

	if (!bCanAlign)
		return;   // alpha 0: the replace node ignores the (stale) transform

	// Target: the sight centred on the view axis, EyeToSightDistance ahead, looking straight down the view (X fwd, Z up).
	const FTransform SightInView(FQuat::Identity, FVector(Settings.Aim.EyeToSightDistance, 0.f, 0.f));

	// Root that puts the sight there. UE order: Child * Parent = child in the parent's space.
	// SightInView = SightInWeaponRoot * RootInView  →  RootInView = SightInWeaponRoot⁻¹ * SightInView.
	FTransform RootInView = Inputs.SightInWeaponRoot.Inverse() * SightInView;

	// Motion on top, same convention as the hip path: rotate about the root, then translate in view space.
	RootInView.SetRotation(MotionRotation.Quaternion() * RootInView.GetRotation());
	RootInView.AddToTranslation(MotionLocation);

	// View space → arms' component space (camera relative to the arms).
	const FTransform RootInComponent = RootInView * Inputs.ComponentFromView;
	AimGunLocation = RootInComponent.GetLocation();
	AimGunRotation = RootInComponent.Rotator();
}

void UFPSArmAnimInstance::UpdateArmAction(float DeltaSeconds)
{
	const bool bReloading = Inputs.bValid && Inputs.bIsReloading;
	const bool bRebolting = Inputs.bValid && Inputs.bIsRebolting;
	// The table decides the reload style: a loop sequence = shell by shell (match the class's GA_Reload).
	const bool bPerRound = Inputs.ReloadLoopLength > 0.f;
	// Each branch sets the speed its ActionTime advances at: the Blend Stack plays at that rate,
	// ActionTime stays the truth (MaxAnimationDeltaTime re-syncs the node if it drifts).
	ActionPlayRate = 1.f;

	if (bRebolting && Inputs.RechamberLength > 0.f)
	{
		// Pump / bolt: stretched over the duration GA_Rebolt actually runs (it publishes it when it starts).
		if (!bWasRebolting)
			ActionElapsed = 0.f;
		ActionElapsed += DeltaSeconds;
		const float Duration = Inputs.RechamberDuration > 0.f ? Inputs.RechamberDuration : Inputs.RechamberLength;
		ArmAction = EFPSArmAction::Rechamber;
		ActionTime = FMath::Clamp(ActionElapsed / Duration, 0.f, 1.f) * Inputs.RechamberLength;
		ActionPlayRate = Inputs.RechamberLength / Duration;
	}
	else if (bReloading)
	{
		// New reload: the tag just appeared, OR a shot happened since this one started. A shot always cancels a reload,
		// so a shot "during" a reload means it was cancelled and a NEW one started on the same frame (auto-reload when the
		// shot emptied the magazine): the tag never dropped, but the animation must restart from the beginning.
		if (!bWasReloading || Inputs.ShotCount != ReloadStartShotCount)
		{
			ActionElapsed = 0.f;
			ReloadStartShotCount = Inputs.ShotCount;
		}
		ActionElapsed += DeltaSeconds;
		const float ReloadDuration = FMath::Max(Inputs.ReloadTime, 0.05f);

		if (!bPerRound)
		{
			// Whole magazine: the sequence ends exactly when GA_Reload refills the ammo.
			ArmAction = Inputs.ReloadLength > 0.f ? EFPSArmAction::Reload : EFPSArmAction::None;
			ActionTime = FMath::Clamp(ActionElapsed / ReloadDuration, 0.f, 1.f) * Inputs.ReloadLength;
			ActionPlayRate = Inputs.ReloadLength / ReloadDuration;
		}
		else
		{
			// GA_Reload loads round N at N × ReloadTime: every animation segment lasts one ReloadTime,
			// so each shell goes in exactly when the server adds the ammo.
			const bool bStartIsRound = Inputs.bReloadStartLoadsRound && Inputs.ReloadStartLength > 0.f;
			if (bStartIsRound)
			{
				// The start inserts a shell: it IS round 1 (one full ReloadTime), then one loop per round.
				if (ActionElapsed < ReloadDuration)
				{
					ArmAction = EFPSArmAction::ReloadStart;
					ActionTime = ActionElapsed / ReloadDuration * Inputs.ReloadStartLength;
					ActionPlayRate = Inputs.ReloadStartLength / ReloadDuration;
				}
				else
				{
					ArmAction = EFPSArmAction::ReloadLoop;
					ActionTime = FMath::Fmod(ActionElapsed - ReloadDuration, ReloadDuration) / ReloadDuration * Inputs.ReloadLoopLength;
					ActionPlayRate = Inputs.ReloadLoopLength / ReloadDuration;
				}
			}
			else
			{
				// The start is only the opening: it takes the beginning of the first round (at most half of it),
				// the first loop fills the rest of that round, then one loop per ReloadTime.
				const float StartDuration = FMath::Min(Inputs.ReloadStartLength, 0.5f * ReloadDuration);
				if (ActionElapsed < StartDuration)
				{
					ArmAction = EFPSArmAction::ReloadStart;
					ActionTime = ActionElapsed / StartDuration * Inputs.ReloadStartLength;
					ActionPlayRate = Inputs.ReloadStartLength / StartDuration;
				}
				else
				{
					// The first loop is squeezed into what the start left of round 1: it runs faster than the next ones.
					const bool bFirstLoop = ActionElapsed < ReloadDuration;
					const float LoopDuration = bFirstLoop ? ReloadDuration - StartDuration : ReloadDuration;
					const float LoopFraction = bFirstLoop
						? (ActionElapsed - StartDuration) / LoopDuration
						: FMath::Fmod(ActionElapsed - ReloadDuration, ReloadDuration) / ReloadDuration;
					ArmAction = EFPSArmAction::ReloadLoop;
					ActionTime = LoopFraction * Inputs.ReloadLoopLength;
					ActionPlayRate = Inputs.ReloadLoopLength / FMath::Max(LoopDuration, KINDA_SMALL_NUMBER);
				}
			}
		}
	}
	else if (bWasReloading && bPerRound && Inputs.ReloadEndLength > 0.f && !Inputs.bIsSprinting
		&& Inputs.ShotCount == ReloadStartShotCount)
	{
		// Shell-by-shell reload COMPLETED (no shot ended it, no sprint): close it, at the loop's speed
		// (loop length / ReloadTime) so the End doesn't slow down after sped-up start and loops.
		// A reload interrupted by a shot gets no End: the shot itself is the way out.
		const float ReloadDuration = FMath::Max(Inputs.ReloadTime, 0.05f);
		const float RhythmLength = Inputs.ReloadLoopLength > 0.f ? Inputs.ReloadLoopLength : Inputs.ReloadStartLength;
		EndPlayRate = RhythmLength > 0.f ? RhythmLength / ReloadDuration : 1.f;   // frozen for the whole End

		ArmAction = EFPSArmAction::ReloadEnd;
		ActionElapsed = 0.f;
		ActionTime = 0.f;
		ActionPlayRate = EndPlayRate;
		EndShotCount = Inputs.ShotCount;
	}
	else if (ArmAction == EFPSArmAction::ReloadEnd && Inputs.bValid && Inputs.ShotCount == EndShotCount)
	{
		// The ability is already over: the End plays out at the reload's rhythm; a new shot cuts it.
		ActionElapsed += DeltaSeconds;
		ActionTime = FMath::Min(ActionElapsed * EndPlayRate, Inputs.ReloadEndLength);
		ActionPlayRate = EndPlayRate;
		if (ActionTime >= Inputs.ReloadEndLength)
			ArmAction = EFPSArmAction::None;
	}
	else
	{
		ArmAction = EFPSArmAction::None;
	}

	bWasReloading = bReloading;
	bWasRebolting = bRebolting;
	ActionAlpha = FMath::FInterpTo(ActionAlpha, ArmAction != EFPSArmAction::None ? 1.f : 0.f, DeltaSeconds, 12.f);

	// Phase of the current action (0..1): the weapon mesh plays its own sequence at the same phase,
	// so the magazine / bolt stays in sync even if the two sequences don't have the same length.
	float CurrentLength = 0.f;
	switch (ArmAction)
	{
	case EFPSArmAction::Reload:      CurrentLength = Inputs.ReloadLength;      break;
	case EFPSArmAction::ReloadStart: CurrentLength = Inputs.ReloadStartLength; break;
	case EFPSArmAction::ReloadLoop:  CurrentLength = Inputs.ReloadLoopLength;  break;
	case EFPSArmAction::ReloadEnd:   CurrentLength = Inputs.ReloadEndLength;   break;
	case EFPSArmAction::Rechamber:   CurrentLength = Inputs.RechamberLength;   break;
	default: break;
	}
	ActionLength = CurrentLength;
	ActionNormalizedTime = CurrentLength > 0.f ? FMath::Clamp(ActionTime / CurrentLength, 0.f, 1.f) : 0.f;

	// ---------- Blend Stack inputs ----------
	ActionSequence = GetActionSequence(ArmAction);
	bHasAction = ActionSequence != nullptr && ActionLength > 0.f;
	bActionLoops = ArmAction == EFPSArmAction::ReloadLoop;
	// Blend mask: only updated while an action plays. With no action the masked branch isn't relevant,
	// and the next action compares against the last applied mask.
	if (bHasAction)
		ActionBlendMask = GetActionBlendMask(ArmAction);
}




UAnimSequenceBase* UFPSArmAnimInstance::GetActionSequence(EFPSArmAction Action) const
{
	const UFPSCharacterAnimationTable* Table = CharacterAnimationTable;
	if (!Table)
		return nullptr;

	switch (Action)
	{
	case EFPSArmAction::Reload:      return Table->ReloadSequence;
	case EFPSArmAction::ReloadStart: return Table->ReloadStartSequence;
	case EFPSArmAction::ReloadLoop:  return Table->ReloadLoopSequence;
	case EFPSArmAction::ReloadEnd:   return Table->ReloadEndSequence;
	case EFPSArmAction::Rechamber:   return Table->RechamberSequence;
	default:                         return nullptr;
	}
}

FName UFPSArmAnimInstance::GetActionBlendMask(EFPSArmAction Action) const
{
	const UFPSCharacterAnimationTable* Table = CharacterAnimationTable;
	if (!Table)
		return NAME_None;

	FName Mask = NAME_None;
	switch (Action)
	{
	case EFPSArmAction::Reload:      Mask = Table->ReloadBlendMask;      break;
	case EFPSArmAction::ReloadStart: Mask = Table->ReloadStartBlendMask; break;
	case EFPSArmAction::ReloadLoop:  Mask = Table->ReloadLoopBlendMask;  break;
	case EFPSArmAction::ReloadEnd:   Mask = Table->ReloadEndBlendMask;   break;
	case EFPSArmAction::Rechamber:   Mask = Table->RechamberBlendMask;   break;
	default: break;
	}
	return Mask.IsNone() ? Table->DefaultActionBlendMask : Mask;
}

void UFPSArmAnimInstance::ApplyActionBlendMask(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	// Nothing to switch to, or already applied. SetBlendMask invalidates the node's per-bone weights
	// (rebuilt on its next update), so it only runs when the action's mask actually changes.
	if (ActionBlendMask.IsNone() || ActionBlendMask == AppliedActionBlendMask)
		return;

	EAnimNodeReferenceConversionResult Result = EAnimNodeReferenceConversionResult::Failed;
	const FLayeredBoneBlendReference LayeredBoneBlend = ULayeredBoneBlendLibrary::ConvertToLayeredBoneBlend(Node, Result);
	if (Result != EAnimNodeReferenceConversionResult::Succeeded)
		return;   // bound to a node that isn't a Layered Blend per Bone

	// Looks the name up on the skeleton's blend profiles. On a bad name, or a node not in Blend Mask mode,
	// it logs a warning and leaves the mask unchanged.
	ULayeredBoneBlendLibrary::SetBlendMask(Context, LayeredBoneBlend, 0, ActionBlendMask);

	// Recorded even if the engine refused it: a wrong name warns once instead of every frame.
	AppliedActionBlendMask = ActionBlendMask;
}







