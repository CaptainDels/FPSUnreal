#include "AbilitySystem/Abilities/FPSGameplayAbility_Reload.h"

#include "Abilities/GameplayAbilityTypes.h"              // FGameplayAbilityActorInfo, FGameplayEventData
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"       // UAbilityTask_WaitDelay
#include "AbilitySystem/AttributeSets/FPSWeaponSet.h"    // Ammo, MagazineSize, ReloadTime
#include "AbilitySystemComponent.h"                      // ApplyModToAttribute, HandleGameplayEvent, tag events, loose tags
#include "GameplayEffectTypes.h"                         // EGameplayModOp
#include "Helpers/FPSGameplayTags.h"                     // tags
#include "Interfaces/FPSCombatInterface.h"               // GetReloadCommitFraction / GetPerRoundReloadTiming

UFPSGameplayAbility_Reload::UFPSGameplayAbility_Reload()
{
	ActivationPolicy = EFPSAbilityActivationPolicy::OnInputTriggered;

	FGameplayTagContainer AbilityAssetTags;
	AbilityAssetTags.AddTag(TAG_Ability_Action_Reload);
	SetAssetTags(AbilityAssetTags);

	ActivationOwnedTags.AddTag(TAG_State_Reloading);
	// No BlockAbilitiesWithTag(Fire): shooting is blocked by State.Reloading.Locked until the commit only (whole magazine),
	// then a shot cancels the reload (Attack: CancelAbilitiesWithTag Ability.Action.Reload).

	// These interrupt a reload and prevent starting one (Stunned and Dead come from the base).
	CancelOnTagsAdded.AddTag(TAG_State_Sprinting);
	CancelOnTagsAdded.AddTag(TAG_State_Dashing);
	CancelOnTagsAdded.AddTag(TAG_Status_Silenced);
}

float UFPSGameplayAbility_Reload::GetAttributeValue(const UAbilitySystemComponent* ASC, const FGameplayAttribute& Attribute, float DefaultValue)
{
	if (!ASC)
		return DefaultValue;

	bool bFound = false;
	const float Value = ASC->GetGameplayAttributeValue(Attribute, bFound);
	return bFound ? Value : DefaultValue;
}

bool UFPSGameplayAbility_Reload::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	const float Ammo         = GetAttributeValue(ASC, UFPSWeaponSet::GetAmmoAttribute(), 0.f);
	const float MagazineSize = GetAttributeValue(ASC, UFPSWeaponSet::GetMagazineSizeAttribute(), 0.f);
	if (Ammo >= MagazineSize)
		return false;   // full (or no weapon set): nothing to reload

	return Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

void UFPSGameplayAbility_Reload::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		return;
	}

	bSentReloadEvent = false;
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	const float ReloadTime = GetAttributeValue(ASC, UFPSWeaponSet::GetReloadTimeAttribute(), 1.5f);
	const IFPSCombatInterface* Combat = Cast<IFPSCombatInterface>(GetAvatarActorFromActorInfo());

	if (bLoadOneRoundAtATime)
	{
		// Shell timing from the animation (Reload Commit notifies in the start / loop sequences): same assets on
		// every machine, so the client and the server walk the same timeline. No notify = end of each segment.
		RoundTiming = FFPSPerRoundReloadTiming();
		if (Combat)
			Combat->GetPerRoundReloadTiming(RoundTiming);
		RoundReloadTime = ReloadTime;
		RoundIndex = 0;
		TimelinePosition = 0.f;
		StartRoundTimer();   // no lock: every shell counts as soon as it's in, a shot / aim interrupts at any time
		return;
	}

	// Whole magazine: the commit point comes from the reload animation's Reload Commit notify (same asset everywhere).
	const float CommitFraction = FMath::Clamp(Combat ? Combat->GetReloadCommitFraction() : 1.f, 0.f, 1.f);

	float CommitTime = ReloadTime * CommitFraction;
	// Remote client's reload on the server: it started ~half a ping after the client's, so commit a bit earlier.
	// (Listen server host: same machine, no latency to cover.)
	if (ASC && ASC->IsOwnerActorAuthoritative() && !IsLocallyControlled())
		CommitTime = FMath::Max(CommitTime - ServerCommitLeniency, 0.f);
	RemainingAfterCommit = FMath::Max(ReloadTime - CommitTime, 0.f);

	SetReloadLocked(true);   // no shot until the magazine is in

	UAbilityTask_WaitDelay* WaitCommit = UAbilityTask_WaitDelay::WaitDelay(this, CommitTime);
	WaitCommit->OnFinish.AddDynamic(this, &UFPSGameplayAbility_Reload::OnCommitTimer);
	WaitCommit->ReadyForActivation();
}

// ---------------------------------------------------------------------
//  Whole magazine
// ---------------------------------------------------------------------

void UFPSGameplayAbility_Reload::OnCommitTimer()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!ASC)
		return;

	// The magazine is in: only the server touches the ammo (it replicates to the client).
	if (ASC->IsOwnerActorAuthoritative())
	{
		SendReloadEventOnce(*ASC);
		const float MagazineSize = GetAttributeValue(ASC, UFPSWeaponSet::GetMagazineSizeAttribute(), 0.f);
		ASC->ApplyModToAttribute(UFPSWeaponSet::GetAmmoAttribute(), EGameplayModOp::Override, MagazineSize);
	}

	// Shooting allowed again: a shot now cancels this reload (Attack's CancelAbilitiesWithTag).
	SetReloadLocked(false);

	// Aiming now cancels too: already aiming = stop right here, otherwise as soon as aiming starts.
	if (ASC->HasMatchingGameplayTag(TAG_State_Aiming))
	{
		CancelReload();
		return;
	}
	AimWatchedASC = ASC;
	AimingTagHandle = ASC->RegisterGameplayTagEvent(TAG_State_Aiming, EGameplayTagEventType::NewOrRemoved)
		.AddUObject(this, &UFPSGameplayAbility_Reload::OnAimingTagChanged);

	// The rest of the animation plays out unless cancelled.
	UAbilityTask_WaitDelay* WaitEnd = UAbilityTask_WaitDelay::WaitDelay(this, RemainingAfterCommit);
	WaitEnd->OnFinish.AddDynamic(this, &UFPSGameplayAbility_Reload::OnFinishTimer);
	WaitEnd->ReadyForActivation();
}

void UFPSGameplayAbility_Reload::OnFinishTimer()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	// Only the server ends a completed reload (and starts the follow-ups); the client waits for that end.
	if (ASC && ASC->IsOwnerActorAuthoritative())
		FinishReload();
}

void UFPSGameplayAbility_Reload::OnAimingTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	if (NewCount > 0 && IsActive())
		CancelReload();
}

void UFPSGameplayAbility_Reload::CancelReload()
{
	// Each machine cancels on its own aim / shot; the replicated cancel reaches a server that has already
	// committed (ServerCommitLeniency), so the ammo is never lost.
	CancelAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), /*bReplicateCancelAbility=*/true);
}

void UFPSGameplayAbility_Reload::SetReloadLocked(bool bLocked)
{
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		ASC->SetLooseGameplayTagCount(TAG_State_Reloading_Locked, bLocked ? 1 : 0);   // idempotent: never leaks a count
}

void UFPSGameplayAbility_Reload::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (IsEndAbilityValid(Handle, ActorInfo))
	{
		SetReloadLocked(false);   // cancelled before the commit (sprint, stun…): never leave shooting blocked
		if (UAbilitySystemComponent* ASC = AimWatchedASC.Get())
			ASC->UnregisterGameplayTagEvent(AimingTagHandle, TAG_State_Aiming, EGameplayTagEventType::NewOrRemoved);
		AimWatchedASC.Reset();
		AimingTagHandle.Reset();
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

// ---------------------------------------------------------------------
//  Round by round
// ---------------------------------------------------------------------

void UFPSGameplayAbility_Reload::StartRoundTimer()
{
	// Absolute times on the reload timeline: no drift, whatever the frame rate.
	const float CommitTime = RoundTiming.GetRoundCommitTime(RoundIndex, RoundReloadTime);
	const float Delay = FMath::Max(CommitTime - TimelinePosition, 0.f);
	TimelinePosition = CommitTime;

	UAbilityTask_WaitDelay* WaitRound = UAbilityTask_WaitDelay::WaitDelay(this, Delay);
	WaitRound->OnFinish.AddDynamic(this, &UFPSGameplayAbility_Reload::OnReloadTimer);
	WaitRound->ReadyForActivation();
}

void UFPSGameplayAbility_Reload::OnReloadTimer()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!ASC)
		return;

	const int32 CommittedRound = RoundIndex++;

	// Client: walks the same timeline; only the server loads ammo and ends the reload (its end replicates).
	if (!ASC->IsOwnerActorAuthoritative())
	{
		StartRoundTimer();
		return;
	}

	SendReloadEventOnce(*ASC);   // the first new round: new shells (random effect) for the whole magazine
	ASC->ApplyModToAttribute(UFPSWeaponSet::GetAmmoAttribute(), EGameplayModOp::AddBase, 1.f);

	const float MagazineSize = GetAttributeValue(ASC, UFPSWeaponSet::GetMagazineSizeAttribute(), 0.f);
	if (GetAttributeValue(ASC, UFPSWeaponSet::GetAmmoAttribute(), 0.f) < MagazineSize)
	{
		StartRoundTimer();   // next shell
		return;
	}

	// Full: let this shell's animation segment finish (hand back), then end; the arms then play the End.
	const float SegmentEnd = FFPSPerRoundReloadTiming::GetRoundSegmentEnd(CommittedRound, RoundReloadTime);
	const float Delay = FMath::Max(SegmentEnd - TimelinePosition, 0.f);
	TimelinePosition = SegmentEnd;

	UAbilityTask_WaitDelay* WaitSegmentEnd = UAbilityTask_WaitDelay::WaitDelay(this, Delay);
	WaitSegmentEnd->OnFinish.AddDynamic(this, &UFPSGameplayAbility_Reload::OnFinishTimer);
	WaitSegmentEnd->ReadyForActivation();
}

// ---------------------------------------------------------------------
//  Shared
// ---------------------------------------------------------------------

void UFPSGameplayAbility_Reload::SendReloadEventOnce(UAbilitySystemComponent& ASC)
{
	if (bSentReloadEvent)
		return;
	bSentReloadEvent = true;

	FGameplayEventData Payload;
	Payload.EventTag   = TAG_Event_Weapon_Reload;
	Payload.Instigator = GetAvatarActorFromActorInfo();
	Payload.Target     = GetAvatarActorFromActorInfo();
	ASC.HandleGameplayEvent(TAG_Event_Weapon_Reload, &Payload);
}

void UFPSGameplayAbility_Reload::FinishReload()
{
	// A completed reload leaves a round ready to fire: no follow-up (rechamber only happens after a shot, GA_Fire).
	EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(),
		/*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
}
