#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/FPSGameplayAbility.h"   // UFPSGameplayAbility: base class
#include "Abilities/GameplayAbilityTypes.h"     // FGameplayEventData: BlueprintImplementableEvent parameter
#include "GameplayTagContainer.h"               // FGameplayTag: by-value UPROPERTY
#include "GameplayAbilitySpecHandle.h"          // FGameplayAbilitySpecHandle
#include "Templates/SubclassOf.h"               // TSubclassOf
#include "FPSGameplayAbility_Proc.generated.h"

class AActor;
class UAbilitySystemComponent;
class UGameplayEffect;
struct FGameplayAbilityActivationInfo;
struct FGameplayAbilityActorInfo;

/** Who a proc's effect is applied to. */
UENUM(BlueprintType)
enum class EFPSProcTarget : uint8
{
	/** The item's owner (heal on kill, speed after kill). */
	Self,
	/** The event's target (the enemy hit or killed). */
	EventTarget
};

/** "On <event>, <chance> to apply <effect>". Set the trigger in Class Defaults → Triggers (e.g. Event.Hit, Gameplay Event).
 *  Server only: hit and kill events only happen there. Level = item stacks; magnitude = MagnitudePerStack × level. */
UCLASS()
class FPSGAME_API UFPSGameplayAbility_Proc : public UFPSGameplayAbility
{
	GENERATED_BODY()

public:
	UFPSGameplayAbility_Proc();

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	/** Blueprint hook after a successful proc (VFX, sound, custom logic). */
	UFUNCTION(BlueprintImplementableEvent, Category = "FPS|Proc", meta = (DisplayName = "On Proc"))
	void K2_OnProc(const FGameplayEventData& EventData);

	/** 0..1, rolled on every trigger. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Proc", meta = (ClampMin = "0", ClampMax = "1"))
	float ProcChance = 1.f;

	UPROPERTY(EditDefaultsOnly, Category = "FPS|Proc")
	TSubclassOf<UGameplayEffect> ProcEffect;

	UPROPERTY(EditDefaultsOnly, Category = "FPS|Proc")
	EFPSProcTarget EffectTarget = EFPSProcTarget::Self;

	/** If valid, ProcEffect receives this SetByCaller = MagnitudePerStack × stacks (e.g. SetByCaller.Damage, SetByCaller.Magnitude). */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Proc", meta = (Categories = "SetByCaller"))
	FGameplayTag SetByCallerTag;

	UPROPERTY(EditDefaultsOnly, Category = "FPS|Proc")
	float MagnitudePerStack = 0.f;

private:
	UAbilitySystemComponent* ResolveTargetASC(const FGameplayEventData& EventData) const;
};
