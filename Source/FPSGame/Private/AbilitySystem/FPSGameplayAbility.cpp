#include "AbilitySystem/FPSGameplayAbility.h"
#include "Abilities/GameplayAbilityTypes.h"            
#include "AbilitySystemComponent.h"       
#include "AbilitySystemGlobals.h" 
#include "Component/FPSAbilitySystemComponent.h"  
#include "Character/FPSCharacterBase.h"                
#include "Interfaces/FPSCombatInterface.h"             
#include "GameplayEffectTypes.h"                       
#include "Helpers/FPSGameplayTags.h"   
#include "ActiveGameplayEffectHandle.h" 
#include "AbilitySystem/Effects/FPSGameplayEffect_Cooldown.h"   
#include "GameplayEffect.h"

UFPSGameplayAbility::UFPSGameplayAbility()
{
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
	InstancingPolicy   = EGameplayAbilityInstancingPolicy::InstancedPerActor;

	// Stun blocks and interrupts every ability by default. Subclasses add their own tags on top.
	ActivationBlockedTags.AddTag(TAG_Status_Stunned);
	CancelOnTagsAdded.AddTag(TAG_Status_Stunned);
	ActivationBlockedTags.AddTag(TAG_Status_Dead);
	CancelOnTagsAdded.AddTag(TAG_Status_Dead);
}

// ---------------------------------------------------------------------
//  Typed accessors — never the player class, so enemies can run the same abilities
// ---------------------------------------------------------------------

AFPSCharacterBase* UFPSGameplayAbility::GetFPSCharacterBaseFromActorInfo() const
{
	return Cast<AFPSCharacterBase>(GetAvatarActorFromActorInfo());
}

IFPSCombatInterface* UFPSGameplayAbility::GetCombatInterfaceFromActorInfo() const
{
	return Cast<IFPSCombatInterface>(GetAvatarActorFromActorInfo());
}

UFPSAbilitySystemComponent* UFPSGameplayAbility::GetFPSAbilitySystemComponentFromActorInfo() const
{
	return Cast<UFPSAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
}

// ---------------------------------------------------------------------
//  Activation rules
// ---------------------------------------------------------------------

bool UFPSGameplayAbility::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
		return false;

	// An ability that would be cancelled by a tag must not be able to start while that tag is present.
	const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (ASC && ASC->HasAnyMatchingGameplayTags(CancelOnTagsAdded))
		return false;

	return true;
}

void UFPSGameplayAbility::PreActivate(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, FOnGameplayAbilityEnded::FDelegate* OnGameplayAbilityEndedDelegate,
	const FGameplayEventData* TriggerEventData)
{
	Super::PreActivate(Handle, ActorInfo, ActivationInfo, OnGameplayAbilityEndedDelegate, TriggerEventData);

	BindCancelOnTags(ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr);
}

void UFPSGameplayAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (IsEndAbilityValid(Handle, ActorInfo))
		UnbindCancelOnTags();

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UFPSGameplayAbility::InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputReleased(Handle, ActorInfo, ActivationInfo);

	if (ActivationPolicy == EFPSAbilityActivationPolicy::WhileInputActive && IsActive())
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
}

bool UFPSGameplayAbility::IsCostExempt(const FGameplayAbilityActorInfo* ActorInfo) const
{
	const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	return ASC && !CostExemptTags.IsEmpty() && ASC->HasAnyMatchingGameplayTags(CostExemptTags);
}
bool UFPSGameplayAbility::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	return IsCostExempt(ActorInfo) || Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags);
}
void UFPSGameplayAbility::ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo) const
{
	if (!IsCostExempt(ActorInfo))
		Super::ApplyCost(Handle, ActorInfo, ActivationInfo);
}

// ---------------------------------------------------------------------
//  Charges
// ---------------------------------------------------------------------
bool UFPSGameplayAbility::CheckCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	const int32 Charges = GetMaxCharges();
	if (Charges <= 1)
		return Super::CheckCooldown(Handle, ActorInfo, OptionalRelevantTags);   // classic: any cooldown tag blocks
	const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!ASC || GetUsedCharges(*ASC) < Charges)
		return true;   // at least one charge ready
	// Same failure report as the engine's cooldown check (UI / debug read these).
	if (OptionalRelevantTags)
	{
		const FGameplayTag& FailCooldownTag = UAbilitySystemGlobals::Get().ActivateFailCooldownTag;
		if (FailCooldownTag.IsValid())
			OptionalRelevantTags->AddTag(FailCooldownTag);
		OptionalRelevantTags->AppendTags(CooldownTags);
	}
	return false;
}
int32 UFPSGameplayAbility::GetUsedCharges(const UAbilitySystemComponent& ASC) const
{
	int32 Used = 0;
	for (const FGameplayTag& Tag : CooldownTags)
		Used = FMath::Max(Used, ASC.GetGameplayTagCount(Tag));
	return Used;
}
float UFPSGameplayAbility::GetChargeQueueSeconds(const UAbilitySystemComponent& ASC) const
{
	const FGameplayEffectQuery Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(CooldownTags);
	float Longest = 0.f;
	for (const float Remaining : ASC.GetActiveEffectsTimeRemaining(Query))
		Longest = FMath::Max(Longest, Remaining);
	return Longest;
}
int32 UFPSGameplayAbility::GetRemainingCharges() const
{
	const UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!ASC)
		return 0;
	return FMath::Max(GetMaxCharges() - GetUsedCharges(*ASC), 0);
}

const FGameplayTagContainer* UFPSGameplayAbility::GetCooldownTags() const
{
	CombinedCooldownTags.Reset();
	if (const FGameplayTagContainer* EffectTags = Super::GetCooldownTags())
		CombinedCooldownTags.AppendTags(*EffectTags);
	CombinedCooldownTags.AppendTags(CooldownTags);
	return &CombinedCooldownTags;
}

void UFPSGameplayAbility::ApplyCooldown(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
	const UGameplayEffect* CooldownEffect = GetCooldownGameplayEffect();
	const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	const int32 Level = GetAbilityLevel(Handle, ActorInfo);
	float Duration = GetCooldownDurationSeconds(Handle, ActorInfo);
	if (!CooldownEffect || !ASC || Duration <= 0.f || CooldownTags.IsEmpty())
		return;   // this ability has no cooldown
	// Charges recharge one at a time: this one starts after those already recharging.
	if (GetMaxCharges() > 1)
		Duration += GetChargeQueueSeconds(*ASC);
	FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(Handle, ActorInfo, ActivationInfo, CooldownEffect->GetClass(), Level);
	if (FGameplayEffectSpec* Spec = SpecHandle.Data.Get())
	{
		Spec->DynamicGrantedTags.AppendTags(CooldownTags);
		Spec->SetSetByCallerMagnitude(TAG_SetByCaller_Cooldown, Duration);
		ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, SpecHandle);
	}
}

UGameplayEffect* UFPSGameplayAbility::GetCooldownGameplayEffect() const
{
	if (CooldownTags.IsEmpty())
		return nullptr;
	return UFPSGameplayEffect_Cooldown::StaticClass()->GetDefaultObject<UGameplayEffect>();
}

float UFPSGameplayAbility::GetCooldownDurationSeconds(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo) const
{
	return CooldownDuration.GetValueAtLevel(GetAbilityLevel(Handle, ActorInfo));
}

void UFPSGameplayAbility::RemoveEffectFromOwner(const FGameplayAbilityActorInfo* ActorInfo, FActiveGameplayEffectHandle& EffectHandle) const
{
	UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (ASC && ASC->IsOwnerActorAuthoritative() && EffectHandle.IsValid())
		ASC->RemoveActiveGameplayEffect(EffectHandle);
	EffectHandle.Invalidate();   // client: nothing to remove (the server's removal replicates)
}

// ---------------------------------------------------------------------
//  CancelOnTagsAdded
// ---------------------------------------------------------------------

void UFPSGameplayAbility::BindCancelOnTags(UAbilitySystemComponent* ASC)
{
	UnbindCancelOnTags();   // never double-bind if PreActivate runs again
	if (!ASC || CancelOnTagsAdded.IsEmpty())
		return;

	BoundAbilitySystemComponent = ASC;
	for (const FGameplayTag& Tag : CancelOnTagsAdded)
	{
		const FDelegateHandle DelegateHandle = ASC->RegisterGameplayTagEvent(Tag, EGameplayTagEventType::NewOrRemoved)
			.AddUObject(this, &UFPSGameplayAbility::OnCancelTagCountChanged);
		CancelTagDelegateHandles.Emplace(Tag, DelegateHandle);
	}
}

void UFPSGameplayAbility::UnbindCancelOnTags()
{
	if (UAbilitySystemComponent* ASC = BoundAbilitySystemComponent.Get())
	{
		for (const TPair<FGameplayTag, FDelegateHandle>& Pair : CancelTagDelegateHandles)
			ASC->UnregisterGameplayTagEvent(Pair.Value, Pair.Key, EGameplayTagEventType::NewOrRemoved);
	}
	CancelTagDelegateHandles.Reset();
	BoundAbilitySystemComponent.Reset();
}

void UFPSGameplayAbility::OnCancelTagCountChanged(const FGameplayTag Tag, int32 NewCount)
{
	if (NewCount <= 0 || !IsActive())
		return;   // tag removed, or we already ended

	CancelAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), /*bReplicateCancelAbility=*/true);
}
