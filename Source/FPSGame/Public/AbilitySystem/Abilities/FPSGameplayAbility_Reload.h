#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/FPSGameplayAbility.h"              // UFPSGameplayAbility: base class
#include "AbilitySystem/Abilities/FPSReloadTiming.h"       // FFPSPerRoundReloadTiming: by-value member
#include "GameplayAbilitySpecHandle.h"                     // FGameplayAbilitySpecHandle
#include "GameplayAbilitySpec.h"                           // FGameplayAbilityActivationInfo
#include "GameplayTagContainer.h"                          // FGameplayTagContainer: by-value UPROPERTY, FGameplayTag
#include "FPSGameplayAbility_Reload.generated.h"

class UAbilitySystemComponent;
struct FGameplayAbilityActorInfo;
struct FGameplayAttribute;
struct FGameplayEventData;

/** Magazine reload (default): locked until the Reload Commit point of the reload animation (ammo full, server),
 *  then a shot or aiming cancels it; otherwise it ends with the animation (ReloadTime).
 *  Round-by-round (bLoadOneRoundAtATime): one round per ReloadTime segment, inserted at the Reload Commit point of the
 *  start / loop animation; a shot or aiming interrupts it at any time.
 *  Sends Event.Weapon.Reload (server) when the first new ammo goes in. */
UCLASS()
class FPSGAME_API UFPSGameplayAbility_Reload : public UFPSGameplayAbility
{
	GENERATED_BODY()

public:
	UFPSGameplayAbility_Reload();

protected:
	//~ UGameplayAbility interface
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
		FGameplayTagContainer* OptionalRelevantTags) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
	//~ End UGameplayAbility interface

	/** Shotgun style: one round per ReloadTime segment. Off: the whole magazine at the Reload Commit point. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Reload")
	bool bLoadOneRoundAtATime = false;
	
	/** Server only (remote clients): the magazine goes in this much earlier than on the owning client, so a shot or aim
	 *  the client starts right at its own commit never reaches a server that is still locked (~2× this in round-trip ping). */
	UPROPERTY(EditDefaultsOnly, Category = "FPS|Reload", meta = (ClampMin = "0", Units = "s"))
	float ServerCommitLeniency = 0.15f;

private:
	// ---------- Round by round ----------
	/** Waits for the commit point of round RoundIndex on the timeline. */
	void StartRoundTimer();

	/** A round's commit point: the server adds it; when full, waits for the end of that shell's animation segment. */
	UFUNCTION()
	void OnReloadTimer();

	// ---------- Whole magazine ----------
	/** Magazine in: ammo (server), unlock shooting, aiming now cancels. */
	UFUNCTION()
	void OnCommitTimer();

	/** End of the animation: the server ends the reload (the client waits for it). Also used by round-by-round. */
	UFUNCTION()
	void OnFinishTimer();

	/** State.Aiming changed after the commit: aiming cancels the reload. */
	void OnAimingTagChanged(const FGameplayTag Tag, int32 NewCount);

	/** State.Reloading.Locked on/off (loose tag: set the same way by the client's and the server's own timers). */
	void SetReloadLocked(bool bLocked);

	void CancelReload();

	/** Server: ends the reload, then starts the follow-ups. */
	void FinishReload();

	/** Server: Event.Weapon.Reload, once per reload, when the first new ammo goes in. */
	void SendReloadEventOnce(UAbilitySystemComponent& ASC);

	static float GetAttributeValue(const UAbilitySystemComponent* ASC, const FGameplayAttribute& Attribute, float DefaultValue);

	bool bSentReloadEvent = false;

	// Whole magazine
	/** Time from the commit to the end of the animation (s). */
	float RemainingAfterCommit = 0.f;
	FDelegateHandle AimingTagHandle;
	TWeakObjectPtr<UAbilitySystemComponent> AimWatchedASC;

	// Round by round
	/** Shell timing from the animation, read at activation. */
	FFPSPerRoundReloadTiming RoundTiming;
	/** ReloadTime frozen at activation: the whole timeline uses it. */
	float RoundReloadTime = 1.5f;
	/** Next round to go in (0 = first of this reload). */
	int32 RoundIndex = 0;
	/** Where the timers have brought us on the reload timeline (s since activation). */
	float TimelinePosition = 0.f;
};
