#include "AbilitySystem/FPSAbilitySet.h"

#include "Component/FPSAbilitySystemComponent.h"   
#include "AbilitySystem/FPSGameplayAbility.h"          
#include "GameplayAbilitySpec.h"                       
#include "GameplayEffect.h"                            
#include "GameplayEffectTypes.h"                      

void FFPSAbilitySet_GrantedHandles::AddAbilitySpecHandle(const FGameplayAbilitySpecHandle& Handle)
{
	if (Handle.IsValid())
		AbilitySpecHandles.Add(Handle);
}

void FFPSAbilitySet_GrantedHandles::AddGameplayEffectHandle(const FActiveGameplayEffectHandle& Handle)
{
	if (Handle.IsValid())
		GameplayEffectHandles.Add(Handle);
}

void FFPSAbilitySet_GrantedHandles::TakeFromAbilitySystem(UFPSAbilitySystemComponent* ASC)
{
	check(ASC);
	if (!ASC->IsOwnerActorAuthoritative())
		return;   // only the server may add or remove abilities and effects

	for (const FGameplayAbilitySpecHandle& Handle : AbilitySpecHandles)
		if (Handle.IsValid())
			ASC->ClearAbility(Handle);

	for (const FActiveGameplayEffectHandle& Handle : GameplayEffectHandles)
		if (Handle.IsValid())
			ASC->RemoveActiveGameplayEffect(Handle);

	AbilitySpecHandles.Reset();
	GameplayEffectHandles.Reset();
}

void UFPSAbilitySet::GiveToAbilitySystem(UFPSAbilitySystemComponent* ASC, FFPSAbilitySet_GrantedHandles* OutGrantedHandles, UObject* SourceObject) const
{
	check(ASC);
	if (!ASC->IsOwnerActorAuthoritative())
		return;   // only the server may add or remove abilities and effects

	for (int32 Index = 0; Index < GrantedGameplayAbilities.Num(); ++Index)
	{
		const FFPSAbilitySet_GameplayAbility& ToGrant = GrantedGameplayAbilities[Index];
		if (!IsValid(ToGrant.Ability))
		{
			UE_LOG(LogTemp, Error, TEXT("AbilitySet '%s': GrantedGameplayAbilities[%d] has no ability class."), *GetNameSafe(this), Index);
			continue;
		}

		UFPSGameplayAbility* AbilityCDO = ToGrant.Ability->GetDefaultObject<UFPSGameplayAbility>();
		FGameplayAbilitySpec AbilitySpec(AbilityCDO, ToGrant.AbilityLevel, INDEX_NONE, SourceObject);
		AbilitySpec.GetDynamicSpecSourceTags().AddTag(ToGrant.InputTag);

		const FGameplayAbilitySpecHandle Handle = ASC->GiveAbility(AbilitySpec);
		if (OutGrantedHandles)
			OutGrantedHandles->AddAbilitySpecHandle(Handle);
	}

	for (int32 Index = 0; Index < GrantedGameplayEffects.Num(); ++Index)
	{
		const FFPSAbilitySet_GameplayEffect& ToApply = GrantedGameplayEffects[Index];
		if (!IsValid(ToApply.GameplayEffect))
		{
			UE_LOG(LogTemp, Error, TEXT("AbilitySet '%s': GrantedGameplayEffects[%d] has no effect class."), *GetNameSafe(this), Index);
			continue;
		}

		const UGameplayEffect* EffectCDO = ToApply.GameplayEffect->GetDefaultObject<UGameplayEffect>();
		const FActiveGameplayEffectHandle Handle = ASC->ApplyGameplayEffectToSelf(EffectCDO, ToApply.EffectLevel, ASC->MakeEffectContext());
		if (OutGrantedHandles)
			OutGrantedHandles->AddGameplayEffectHandle(Handle);
	}
}
