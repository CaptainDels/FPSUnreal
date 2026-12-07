#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Actor.h"   // AGameplayCueNotify_Actor: base class
#include "GameplayEffectTypes.h"       // FGameplayCueParameters (BlueprintNativeEvent parameter)
#include "FPSGameplayCue_Grapple.generated.h"

class AActor;
class FObjectInitializer;
class UCableComponent;
class UStaticMeshComponent;
struct FHitResult;

enum class EFPSGrappleCuePhase : uint8
{
	Idle,
	Flying,
	Attached,
	Retracting
};

/** Hook + rope for UFPSGameplayAbility_Grapple. Simulates the hook flight itself from the activation parameters
 *  (same world-only sweep as the ability), so every machine shows the same anchor without extra replication.
 *  Purely cosmetic: nothing here affects gameplay. */
UCLASS()
class FPSGAME_API AFPSGameplayCue_Grapple : public AGameplayCueNotify_Actor
{
	GENERATED_BODY()

public:
	AFPSGameplayCue_Grapple(const FObjectInitializer& ObjectInitializer);

	virtual void Tick(float DeltaSeconds) override;
	virtual bool Recycle() override;

	virtual bool OnActive_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) override;
	virtual bool OnRemove_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) override;

protected:
	/** The hook's mesh (set it on the Blueprint). Moves in world space. */
	UPROPERTY(VisibleAnywhere, Category = "Grapple")
	TObjectPtr<UStaticMeshComponent> HookMesh;

	/** Rope from this actor (placed at the rope start every frame) to the hook. Material/width on the Blueprint. */
	UPROPERTY(VisibleAnywhere, Category = "Grapple")
	TObjectPtr<UCableComponent> Rope;

	/** Where the rope leaves the character, in VIEW space (forward, right, up) from the eyes. */
	UPROPERTY(EditDefaultsOnly, Category = "Grapple")
	FVector RopeStartOffset = FVector(30.f, 20.f, -25.f);

	/** Reel-back speed after a miss or a release. */
	UPROPERTY(EditDefaultsOnly, Category = "Grapple", meta = (ClampMin = "100", Units = "cm/s"))
	float RetractSpeed = 9000.f;

	/** Rope length × this while flying/retracting (slight sag); taut (×1) once attached. */
	UPROPERTY(EditDefaultsOnly, Category = "Grapple", meta = (ClampMin = "1"))
	float SlackFactor = 1.08f;

	/** Used only if the cue was triggered without the grapple ability as source. */
	UPROPERTY(EditDefaultsOnly, Category = "Grapple|Fallback", meta = (Units = "cm/s"))
	float FallbackHookSpeed = 6000.f;

	UPROPERTY(EditDefaultsOnly, Category = "Grapple|Fallback", meta = (Units = "cm"))
	float FallbackMaxRopeLength = 2100.f;

	UPROPERTY(EditDefaultsOnly, Category = "Grapple|Fallback", meta = (Units = "cm"))
	float FallbackHookRadius = 10.f;

private:
	FVector GetRopeStart() const;
	bool SweepWorld(const FVector& Start, const FVector& End, FHitResult& OutHit) const;
	void SetHookVisible(bool bVisible);

	TWeakObjectPtr<AActor> RopeOwner;
	EFPSGrappleCuePhase Phase = EFPSGrappleCuePhase::Idle;

	FVector HookOrigin = FVector::ZeroVector;
	FVector HookDirection = FVector::ForwardVector;
	FVector TipLocation = FVector::ZeroVector;
	float HookDistance = 0.f;
	float HookSpeed = 6000.f;
	float MaxRopeLength = 2100.f;
	float HookRadius = 10.f;
};
