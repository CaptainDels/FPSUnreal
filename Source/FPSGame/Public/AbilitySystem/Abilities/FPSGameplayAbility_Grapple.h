#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/FPSGameplayAbility.h"   // UFPSGameplayAbility: base class
#include "Engine/TimerHandle.h"                 // FTimerHandle: by-value member
#include "GameplayAbilitySpecHandle.h"          // FGameplayAbilitySpecHandle
#include "Component/FPSCharacterMovementComponent.h" 
#include "FPSGameplayAbility_Grapple.generated.h"

class UFPSCharacterMovementComponent;
struct FGameplayAbilityActivationInfo;
struct FGameplayAbilityActorInfo;
struct FGameplayEventData;
struct FHitResult;

enum class EFPSGrapplePhase : uint8
{
	None,
	HookFlying,
	Pulling
};

/** Fires a hook along the aim; on hitting world geometry within MaxRopeLength, pulls the character toward it with
 *  momentum (physics in UFPSCharacterMovementComponent). Releases on: arrival, swinging past BreakAngle, MaxPullDuration,
 *  the line getting blocked, touching anything, or pressing the skill again. Miss = part of the cooldown refunded. */
UCLASS()
class FPSGAME_API UFPSGameplayAbility_Grapple : public UFPSGameplayAbility
{
	GENERATED_BODY()

public:
	UFPSGameplayAbility_Grapple();
	/** Read by the grapple GameplayCue so the visuals fly the hook exactly like the ability. */
	float GetHookSpeed() const { return HookSpeed; }
	float GetMaxRopeLength() const { return MaxRopeLength; }
	float GetHookRadius() const { return HookRadius; }

protected:
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
		FGameplayTagContainer* OptionalRelevantTags) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	/** Pressing the skill again releases. */
	virtual void InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) override;

	/** Hook range, and the max anchor distance the server accepts (pushed to the movement component). */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Grapple", meta = (ClampMin = "100", Units = "cm"))
	float MaxRopeLength = 2100.f;
	
	/** Pull physics, applied by the movement component (identical on client and server: both read this asset). */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Grapple")
	FFPSGrappleTuning PullTuning;

	UPROPERTY(EditDefaultsOnly, Category = "FPS|Grapple", meta = (ClampMin = "100", Units = "cm/s"))
	float HookSpeed = 6000.f;

	UPROPERTY(EditDefaultsOnly, Category = "FPS|Grapple", meta = (ClampMin = "0", Units = "cm"))
	float HookRadius = 10.f;

	UPROPERTY(EditDefaultsOnly, Category = "FPS|Grapple", meta = (ClampMin = "0", Units = "cm"))
	float ArriveDistance = 150.f;

	UPROPERTY(EditDefaultsOnly, Category = "FPS|Grapple", meta = (ClampMin = "0.1", Units = "s"))
	float MaxPullDuration = 5.f;

	/** Swinging this far from the rope's initial direction releases (momentum kept). */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Grapple", meta = (ClampMin = "10", ClampMax = "180", Units = "deg"))
	float BreakAngle = 90.f;

	/** Contacts during the first moments after attaching are ignored (starting from the floor). */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Grapple", meta = (ClampMin = "0", Units = "s"))
	float ContactGraceTime = 0.15f;

	UPROPERTY(EditDefaultsOnly, Category = "FPS|Grapple")
	bool bReleaseWhenLineBlocked = true;

	/** Fraction of the cooldown given back when the hook hits nothing. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Grapple", meta = (ClampMin = "0", ClampMax = "1"))
	float MissRefundFraction = 0.5f;

private:
	UFPSCharacterMovementComponent* GetFPSMovement() const;

	/** World geometry only (WorldStatic + WorldDynamic): pawns are never anchors. */
	bool SweepWorld(const FVector& Start, const FVector& End, float Radius, FHitResult& OutHit) const;

	void TickGrapple();
	void TickHookFlight(float DeltaTime);
	void TickPull(float Now);
	void Attach(const FVector& Anchor, float Now);
	void OnGrappleContact();
	void RefundCooldownIfMiss();
	void FinishGrapple();

	EFPSGrapplePhase Phase = EFPSGrapplePhase::None;
	FVector HookOrigin = FVector::ZeroVector;
	FVector HookDirection = FVector::ForwardVector;
	float HookDistance = 0.f;
	FVector InitialRopeDirection = FVector::ForwardVector;
	float AttachTime = 0.f;
	float LastTickTime = 0.f;
	FTimerHandle TickTimerHandle;
	FTimerHandle ServerSafetyTimerHandle;
	FDelegateHandle ContactHandle;
};
