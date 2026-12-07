#include "AbilitySystem/Abilities/FPSGameplayAbility_Hover.h"

#include "Abilities/GameplayAbilityTypes.h"              // FGameplayAbilityActorInfo
#include "AbilitySystem/AttributeSets/FPSEnergySet.h"    // UFPSEnergySet::GetEnergyAttribute (default fuel)
#include "AbilitySystemComponent.h"                      // GetGameplayAttributeValueChangeDelegate, RemoveActiveGameplayEffect
#include "Component/FPSCharacterMovementComponent.h"     // SetWantsToHover, IsFalling
#include "GameFramework/Character.h"                     // ACharacter::GetCharacterMovement
#include "GameplayEffect.h"                              // UGameplayEffect
#include "GameplayEffectTypes.h"                         // FOnAttributeChangeData
#include "GameplayTagContainer.h"                        // FGameplayTagContainer (asset tags)
#include "Helpers/FPSGameplayTags.h"                     // tags

UFPSGameplayAbility_Hover::UFPSGameplayAbility_Hover()
{
	ActivationPolicy = EFPSAbilityActivationPolicy::OnInputTriggered;   // toggle

	FGameplayTagContainer AbilityAssetTags;
	AbilityAssetTags.AddTag(TAG_Ability_Locomotion_Movement);
	SetAssetTags(AbilityAssetTags);

	ActivationOwnedTags.AddTag(TAG_State_Hovering);   // also what pauses the fuel regen effect
	FuelAttribute = UFPSEnergySet::GetEnergyAttribute();
}

UFPSCharacterMovementComponent* UFPSGameplayAbility_Hover::GetFPSMovement(const FGameplayAbilityActorInfo* ActorInfo) const
{
	const ACharacter* Character = ActorInfo ? Cast<ACharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	return Character ? Cast<UFPSCharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr;
}

bool UFPSGameplayAbility_Hover::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	const UFPSCharacterMovementComponent* Movement = GetFPSMovement(ActorInfo);
	const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!Movement || !ASC || !FuelAttribute.IsValid())
		return false;

	if (bRequireAirborne && !Movement->IsFalling())
		return false;

	bool bFound = false;
	const float Fuel = ASC->GetGameplayAttributeValue(FuelAttribute, bFound);
	if (!bFound || Fuel < MinFuelToStart)
		return false;

	return Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

void UFPSGameplayAbility_Hover::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		return;
	}

	SetHovering(true);

	const int32 Level = GetAbilityLevel(Handle, ActorInfo);
	HoverEffectHandles.Reset();
	for (const TSubclassOf<UGameplayEffect>& EffectClass : WhileHoveringEffects)
	{
		if (EffectClass)
			HoverEffectHandles.Add(ApplyGameplayEffectToOwner(Handle, ActorInfo, ActivationInfo, EffectClass->GetDefaultObject<UGameplayEffect>(), Level));
	}

	// Server decides "out of fuel" (the drain ticks there); its end replicates to the client.
	UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();
	if (ASC && ASC->IsOwnerActorAuthoritative())
	{
		FuelChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(FuelAttribute)
			.AddUObject(this, &UFPSGameplayAbility_Hover::OnFuelChanged);
	}
}

void UFPSGameplayAbility_Hover::OnFuelChanged(const FOnAttributeChangeData& ChangeData)
{
	if (ChangeData.NewValue <= 0.f && IsActive())
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
}

void UFPSGameplayAbility_Hover::InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputPressed(Handle, ActorInfo, ActivationInfo);

	if (ActivationPolicy == EFPSAbilityActivationPolicy::OnInputTriggered && IsActive())
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
}

void UFPSGameplayAbility_Hover::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (IsEndAbilityValid(Handle, ActorInfo))
	{
		SetHovering(false);
		// Server removes the hover effects; clients rely on State.Hovering (ongoing requirement) and replication.
		for (FActiveGameplayEffectHandle& EffectHandle : HoverEffectHandles)
			RemoveEffectFromOwner(ActorInfo, EffectHandle);
		if (UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr)
		{
			if (FuelChangedHandle.IsValid())
				ASC->GetGameplayAttributeValueChangeDelegate(FuelAttribute).Remove(FuelChangedHandle);
		}
		HoverEffectHandles.Reset();
		FuelChangedHandle.Reset();
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UFPSGameplayAbility_Hover::SetHovering(bool bHovering) const
{
	// Intent is owned by the controlling machine; the server learns it from saved moves (same as Sprint).
	if (!IsLocallyControlled())
		return;

	if (UFPSCharacterMovementComponent* Movement = GetFPSMovement(GetCurrentActorInfo()))
		Movement->SetWantsToHover(bHovering);
}
