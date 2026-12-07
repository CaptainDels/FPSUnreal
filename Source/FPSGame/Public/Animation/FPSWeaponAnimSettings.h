#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"   // FGameplayTag: by-value UPROPERTY
#include "FPSWeaponAnimSettings.generated.h"


/** How the arms hold this weapon while sprinting. */
UENUM(BlueprintType)
enum class EFPSSprintStyle : uint8
{
	/** Both hands on the weapon, muzzle pointed down. */
	Lowered,
	/** Weapon up in one hand, the free arm pumps (tactical sprint). */
	Tactical
};

/*
 * Per-weapon procedural animation tuning. Units: cm and degrees.
 * Offsets are in VIEW space: X forward, Y right, Z up (converted to the arms' bone space in the AnimInstance).
 */

/** A damped spring (Kismet spring interp): drives every procedural motion back to its target. */
USTRUCT(BlueprintType)
struct FPSGAME_API FFPSProcSpring
{
	GENERATED_BODY()

	/** Higher = snappier, returns faster. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spring", meta = (ClampMin = "0"))
	float Stiffness = 150.f;

	/** 0 = bounces forever, 1 = no overshoot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spring", meta = (ClampMin = "0", ClampMax = "2"))
	float CriticalDamping = 0.6f;

	/** Higher = heavier, reacts less to impulses. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spring", meta = (ClampMin = "0.01"))
	float Mass = 1.f;
};

/** Where this weapon rests at the hip, relative to the idle pose. */
USTRUCT(BlueprintType)
struct FPSGAME_API FFPSProcBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Base", meta = (Units = "cm"))
	FVector HipLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Base")
	FRotator HipRotation = FRotator::ZeroRotator;
};

USTRUCT(BlueprintType)
struct FPSGAME_API FFPSProcBreathing
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Breathing", meta = (Units = "cm"))
	FVector AmplitudeLocation = FVector(0.f, 0.08f, 0.15f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Breathing")
	FRotator AmplitudeRotation = FRotator(0.25f, 0.15f, 0.1f);

	/** Breaths per second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Breathing", meta = (ClampMin = "0", Units = "Hz"))
	float Frequency = 0.35f;

	/** Scale while aiming (0 = perfectly still sights). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Breathing", meta = (ClampMin = "0"))
	float AimMultiplier = 0.3f;
	
	/** Breath-to-breath change of speed (0.15 = ±15 %, wandering slowly). 0 = metronome. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Breathing|Variation", meta = (ClampMin = "0", ClampMax = "1"))
	float FrequencyVariation = 0.15f;
	
	/** Breath-to-breath change of depth (0.3 = ±30 %). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Breathing|Variation", meta = (ClampMin = "0", ClampMax = "1"))
	float AmplitudeVariation = 0.3f;
	
	/** Slow random wander of the hands, per axis (never repeats). Added on top of the breath. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Breathing|Drift", meta = (Units = "cm"))
	FVector DriftLocation = FVector(0.04f, 0.08f, 0.06f);
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Breathing|Drift")
	FRotator DriftRotation = FRotator(0.25f, 0.35f, 0.3f);
	
	/** How fast the drift wanders (noise cycles per second, roughly). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Breathing|Drift", meta = (ClampMin = "0"))
	float DriftSpeed = 0.35f;
};

/** Weapon lags behind the view when turning. */
USTRUCT(BlueprintType)
struct FPSGAME_API FFPSProcLookSway
{
	GENERATED_BODY()

	/** cm of offset per degree turned in one 60 Hz frame (= per 60 °/s of turn speed).
	 *  Positive = the weapon moves toward the turn; negative = it lags behind. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look Sway")
	float LocationPerDegree = 0.02f;
	/** Degrees of weapon yaw/pitch per degree turned in one 60 Hz frame.
	 *  Positive = the muzzle turns toward where you're turning; negative = it lags behind. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look Sway")
	float RotationPerDegree = 0.5f;
	/** Degrees of roll per degree of yaw turned in one 60 Hz frame. Positive = banks into the turn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look Sway")
	float RollPerDegree = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look Sway", meta = (Units = "cm"))
	FVector MaxLocation = FVector(0.f, 1.5f, 1.5f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look Sway")
	FRotator MaxRotation = FRotator(3.f, 3.f, 4.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look Sway", meta = (ClampMin = "0"))
	float AimMultiplier = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look Sway")
	FFPSProcSpring Spring;
};

/** One bob set (walk or run): step cadence and figure-eight amplitude. */
USTRUCT(BlueprintType)
struct FPSGAME_API FFPSProcBob
{
	GENERATED_BODY()
	/** Ground speed (cm/s) at which StepFrequency and full amplitude apply. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bob", meta = (ClampMin = "1", Units = "CentimetersPerSecond"))
	float ReferenceSpeed = 650.f;
	
	/** Steps per second at ReferenceSpeed (scales with the actual speed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bob", meta = (ClampMin = "0", Units = "Hz"))
	float StepFrequency = 1.8f;
	
	/** Side sway (Y) and step dip (Z), in cm. X unused. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bob", meta = (Units = "cm"))
	FVector BobLocation = FVector(0.f, 0.4f, 0.6f);
	
	/** Pitch on the dip, yaw/roll on the sway. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bob")
	FRotator BobRotation = FRotator(0.5f, 0.5f, 1.f);
};

/** One bob set (run or sprint): step cadence and figure-eight amplitude. */
USTRUCT(BlueprintType)
struct FPSGAME_API FFPSProcMoveSway
{
	GENERATED_BODY()
	/** Normal movement (running, no sprint). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move Sway")
	FFPSProcBob Run;
	/** Sprint: blended in from Run by the sprint alpha. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move Sway")
	FFPSProcBob Sprint = { 880.f, 2.6f, FVector(0.f, 0.9f, 1.2f), FRotator(1.5f, 1.2f, 2.5f) };
	/** Roll (degrees) at full strafe speed (signed: flip to bank the other way). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move Sway")
	float StrafeRoll = 2.5f;
	/** Weapon pull (cm) at full forward speed: negative = toward you, positive = pushed out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move Sway", meta = (Units = "cm"))
	float ForwardPull = -1.f;
	/** How fast the bob fades in/out when starting, stopping, taking off, landing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move Sway", meta = (ClampMin = "0"))
	float BlendSpeed = 8.f;
	/** Share of the bob kept while airborne (jump, hover, grapple), as a smooth float: the weapon never freezes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move Sway|Air", meta = (ClampMin = "0", ClampMax = "1"))
	float AirBobMultiplier = 0.35f;
	/** Float cycles per second while airborne (constant: no steps in the air). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move Sway|Air", meta = (ClampMin = "0", Units = "Hz"))
	float AirStepFrequency = 1.2f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move Sway", meta = (ClampMin = "0"))
	float AimMultiplier = 0.25f;
	/** Step-to-step change of the bob (0.3 = each step's dip / swing / tilt varies by up to ±30 %). The cadence stays locked to speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move Sway|Variation", meta = (ClampMin = "0", ClampMax = "1"))
	float StepVariation = 0.3f;
	/** Spring of the directional lean (strafe roll, forward pull). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move Sway")
	FFPSProcSpring Spring;
};

USTRUCT(BlueprintType)
struct FPSGAME_API FFPSProcSprint
{
	GENERATED_BODY()

	/** Lowered = both hands, muzzle down. Tactical = weapon up in the right hand, left arm pumping. Both procedural. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sprint")
	EFPSSprintStyle Style = EFPSSprintStyle::Lowered;

	// ---------- Lowered ----------
	/** Weapon root offset at full sprint (view space). Muzzle down and across the body. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sprint|Lowered", meta = (Units = "cm"))
	FVector LoweredLocation = FVector(-4.f, 2.f, -6.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sprint|Lowered")
	FRotator LoweredRotation = FRotator(-35.f, -25.f, 20.f);

	// ---------- Tactical ----------
	/** Weapon root offset at full sprint (view space): raised, pulled in, held in the right hand. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sprint|Tactical", meta = (Units = "cm"))
	FVector TacticalLocation = FVector(-2.f, -1.f, 3.f);

	/** Muzzle up and canted. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sprint|Tactical")
	FRotator TacticalRotation = FRotator(40.f, -10.f, -35.f);
	
	// ---------- Both ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sprint", meta = (ClampMin = "0"))
	float BlendInSpeed = 8.f;

	/** Faster out than in: getting the weapon back up must feel responsive. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sprint", meta = (ClampMin = "0"))
	float BlendOutSpeed = 12.f;

	/** Below this ground speed the sprint hold isn't applied (sprint held against a wall). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sprint", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float MinSpeed = 150.f;
};



/** Impulses on take-off and landing. */
USTRUCT(BlueprintType)
struct FPSGAME_API FFPSProcJumpLand
{
	GENERATED_BODY()

	/** Velocity impulse when leaving the ground (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jump / Land")
	FVector JumpLocationImpulse = FVector(0.f, 0.f, -25.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jump / Land")
	FRotator JumpRotationImpulse = FRotator(-60.f, 0.f, 0.f);

	/** Landing impulse per 100 cm/s of fall speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jump / Land")
	FVector LandLocationImpulsePer100 = FVector(0.f, 0.f, -12.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jump / Land")
	FRotator LandRotationImpulsePer100 = FRotator(-30.f, 0.f, 0.f);

	/** Fall speed counted at most (a huge drop doesn't fling the weapon off screen). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jump / Land", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float MaxLandSpeed = 1500.f;
	
	/** While airborne and going down: weapon offset per 100 cm/s of fall speed (muzzle lifts as you fall). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jump / Land|Fall", meta = (Units = "cm"))
	FVector FallLocationPer100 = FVector(0.f, 0.f, 0.3f);
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jump / Land|Fall")
	FRotator FallRotationPer100 = FRotator(1.5f, 0.f, 0.f);
	
	/** Fall speed counted at most for the fall offset (cm/s): long drops don't keep tilting the weapon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jump / Land|Fall", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float MaxFallOffsetSpeed = 1000.f;
	
	/** While airborne and going UP: weapon offset per 100 cm/s of rising speed (held lowered for the whole ascent). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jump / Land|Rise", meta = (Units = "cm"))
	FVector RiseLocationPer100 = FVector(0.f, 0.f, -0.6f);
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jump / Land|Rise")
	FRotator RiseRotationPer100 = FRotator(-2.f, 0.f, 0.f);
	
	/** Rising speed counted at most (cm/s): a strong launch (grapple, jump pad) doesn't bury the weapon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jump / Land|Rise", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float MaxRiseOffsetSpeed = 700.f;
	
	/** Location share kept while aiming (rise / fall offsets and impulses). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jump Land", meta = (ClampMin = "0"))
	float AimMultiplier = 0.4f;   // keep your current value

	/** Rotation share kept while aiming. 0 = the sight stays level in the air (the red dot stays centred). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jump Land", meta = (ClampMin = "0"))
	float AimRotationMultiplier = 0.f;


	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jump / Land")
	FFPSProcSpring Spring;
};

/** Visual weapon kick per shot (arms only; the view's kick is FFPSCameraRecoil). Each value is drawn in [Min, Max]. */
USTRUCT(BlueprintType)
struct FPSGAME_API FFPSProcRecoil
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil|Location", meta = (Units = "cm"))
	FFloatInterval KickBack = FFloatInterval(1.f, 1.6f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil|Location", meta = (Units = "cm"))
	FFloatInterval KickUp = FFloatInterval(0.1f, 0.3f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil|Location", meta = (Units = "cm"))
	FFloatInterval KickSide = FFloatInterval(-0.15f, 0.15f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil|Rotation")
	FFloatInterval Pitch = FFloatInterval(1.5f, 2.5f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil|Rotation")
	FFloatInterval Yaw = FFloatInterval(-0.8f, 0.8f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil|Rotation")
	FFloatInterval Roll = FFloatInterval(-1.5f, 1.5f);

	/** Kick → spring velocity. Higher = sharper snap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil", meta = (ClampMin = "0"))
	float Snappiness = 25.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil", meta = (ClampMin = "0"))
	float AimMultiplier = 0.5f;

	/** Accumulated kick never exceeds this (full-auto stays readable). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil", meta = (Units = "cm"))
	FVector MaxLocation = FVector(4.f, 1.f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil")
	FRotator MaxRotation = FRotator(8.f, 3.f, 5.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil")
	FFPSProcSpring Spring = { 250.f, 0.5f, 1.f };
};

/** Aim down sights: brings the weapon's AimPoint bone in front of the camera. */
USTRUCT(BlueprintType)
struct FPSGAME_API FFPSProcAim
{
	GENERATED_BODY()

	/** Bone on the WEAPON mesh that must line up with the eye. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim")
	FName AimPointBone = TEXT("AimPoint");
	
	/** Turns the AimPoint's axes into the sight's: X down the barrel, Z up.
	 *  Weapon meshes built Y-forward need Yaw 90 (or -90 if the sight ends up facing you). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim")
	FRotator SightRotation = FRotator::ZeroRotator;

	/** How far in front of the eye the AimPoint sits when fully aimed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim", meta = (Units = "cm"))
	float EyeToSightDistance = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim", meta = (ClampMin = "0"))
	float AimInSpeed = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim", meta = (ClampMin = "0"))
	float AimOutSpeed = 10.f;

	/** Velocity impulse given when the weapon comes up (cm/s). -15 → about 1 cm dip with the default spring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim")
	FVector AimInDipLocation = FVector(0.f, 0.f, -15.f);
	
	/** Rotation impulse at aim-in (°/s, Pitch / Yaw / Roll). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim")
	FRotator AimInDipRotation = FRotator(-20.f, 0.f, 10.f);
	
	/** Scalar parameter on the weapon's materials that shows the sight reticle (0 = hidden, 1 = shown). None = no reticle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim|Presentation")
	FName ReticleVisibilityParameter = TEXT("ReticleVisibility");
	
	/** AimAlpha range over which the reticle fades in: it only lights up once the sight is almost aligned. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim|Presentation")
	FFloatInterval ReticleFade = FFloatInterval(0.7f, 0.95f);
	
	/** AimAlpha range over which the HUD crosshair fades out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim|Presentation")
	FFloatInterval CrosshairFade = FFloatInterval(0.f, 0.4f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim")
	FFPSProcSpring DipSpring;
};

/** View kick per shot (gameplay), Destiny-style: a 0-100 direction stat, then recovery. */
USTRUCT(BlueprintType)
struct FPSGAME_API FFPSCameraRecoil
{
	GENERATED_BODY()

	/** 100 = straight up. Lower = shots zig-zag left/right inside a wider cone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera Recoil", meta = (ClampMin = "0", ClampMax = "100"))
	float RecoilDirection = 80.f;

	/** Cone half-angle at RecoilDirection 0 (degrees from vertical). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera Recoil", meta = (ClampMin = "0", ClampMax = "90"))
	float MaxHorizontalAngle = 45.f;

	/** Size of one kick, degrees of view. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera Recoil")
	FFloatInterval Kick = FFloatInterval(0.4f, 0.6f);

	/** Share of the kick that comes back (1 = view returns exactly to where you aimed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera Recoil", meta = (ClampMin = "0", ClampMax = "1"))
	float RecoveryFraction = 1.f;

	/** Recovery starts this long after the last shot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera Recoil", meta = (ClampMin = "0", Units = "s"))
	float RecoveryDelay = 0.08f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera Recoil")
	FFPSProcSpring RecoverySpring = { 60.f, 1.f, 1.f };

	/** How far recoil can push the view from where you aimed (degrees). At the cap, shots stop kicking until you pull down or it recovers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera Recoil", meta = (ClampMin = "0"))
	float MaxAccumulatedKick = 6.f;
	
	/** How fast shots swing left/right inside the cone (radians per shot). ~1.3 = changes side almost every shot, 0.4 = slow drift. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera Recoil", meta = (ClampMin = "0"))
	float ZigZagFrequency = 1.3f;
	
	/** Random jitter on top of the zig-zag (0 = perfectly regular pattern, 1 = mostly random inside the cone). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera Recoil", meta = (ClampMin = "0", ClampMax = "1"))
	float DirectionNoise = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera Recoil", meta = (ClampMin = "0"))
	float AimMultiplier = 0.7f;
};

/** Class-specific pose while a State.* tag is active (grappling, hovering, charging…). */
USTRUCT(BlueprintType)
struct FPSGAME_API FFPSProcStateOffset
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "State Offset", meta = (Categories = "State"))
	FGameplayTag StateTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "State Offset", meta = (Units = "cm"))
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "State Offset")
	FRotator Rotation = FRotator::ZeroRotator;

	/** How fast the offset blends in / out (FInterpTo speed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "State Offset", meta = (ClampMin = "0"))
	float BlendSpeed = 8.f;

	/** Scale applied to sway / bob / breathing while this state is active (0.3 = steadier). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "State Offset", meta = (ClampMin = "0"))
	float SwayMultiplier = 1.f;
	
	/** Extra scale on the move / air bob only (the step rhythm), on top of SwayMultiplier.
	 *  Long airborne states (hover) want a faint float, not the jump's bob. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "State Offset", meta = (ClampMin = "0"))
	float BobMultiplier = 1.f;
	
	/** Scale on the bob cadence (0.35 = a slow float instead of steps). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "State Offset", meta = (ClampMin = "0"))
	float BobFrequencyMultiplier = 1.f;
};

/** Everything that makes this weapon move differently from the others. */
USTRUCT(BlueprintType)
struct FPSGAME_API FFPSWeaponProceduralAnimSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Procedural")
	FFPSProcBase Base;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Procedural")
	FFPSProcBreathing Breathing;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Procedural")
	FFPSProcLookSway LookSway;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Procedural")
	FFPSProcMoveSway MoveSway;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Procedural")
	FFPSProcSprint Sprint;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Procedural")
	FFPSProcJumpLand JumpLand;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Procedural")
	FFPSProcRecoil Recoil;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Procedural")
	FFPSProcAim Aim;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Procedural")
	FFPSCameraRecoil CameraRecoil;

	/** Class-specific poses (grapple, hover, charge…), first match blends in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Procedural", meta = (TitleProperty = "StateTag"))
	TArray<FFPSProcStateOffset> StateOffsets;
};
