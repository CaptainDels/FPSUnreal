#include "AbilitySystem/AttributeSets/FPSHealthSet.h"

#include "Net/UnrealNetwork.h"          // DOREPLIFETIME_CONDITION_NOTIFY, FLifetimeProperty
#include "GameplayEffectTypes.h"        // EGameplayModOp, FGameplayEffectContextHandle
#include "GameplayEffectExtension.h"    // FGameplayEffectModCallbackData
#include "GameplayEffect.h"             // FGameplayEffectSpec (GetEffectContext)
#include "GameFramework/Actor.h"        // AActor (delegate params, GetNameSafe)

UFPSHealthSet::UFPSHealthSet()
{
	InitHealth(100.f);
	InitMaxHealth(100.f);
	InitShield(0.f);
	InitTemporaryShield(0.f);
	InitArmor(0.f);
	InitIncomingDamage(0.f);
}

void UFPSHealthSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UFPSHealthSet, Health,          COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UFPSHealthSet, MaxHealth,       COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UFPSHealthSet, Shield,          COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UFPSHealthSet, TemporaryShield, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UFPSHealthSet, Armor,           COND_None, REPNOTIFY_Always);
	// IncomingDamage is deliberately NOT replicated: it only lives for one execution on the server.
}

void UFPSHealthSet::ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const
{
	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxHealth());
	}
	else if (Attribute == GetMaxHealthAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.f);
	}
	else if (Attribute == GetShieldAttribute() || Attribute == GetTemporaryShieldAttribute() || Attribute == GetArmorAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.f);
	}
}

void UFPSHealthSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UFPSHealthSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UFPSHealthSet::PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue)
{
	Super::PostAttributeChange(Attribute, OldValue, NewValue);

	// MaxHealth dropped below current Health (e.g. a max-health buff expired): pull Health down with it.
	if (Attribute == GetMaxHealthAttribute() && GetHealth() > NewValue)
	{
		UAbilitySystemComponent* ASC = GetOwningAbilitySystemComponent();
		if (ASC && ASC->IsOwnerActorAuthoritative())
			ASC->ApplyModToAttribute(GetHealthAttribute(), EGameplayModOp::Override, NewValue);
	}
	// Any change that brings Health back above 0 (heal, respawn, reset) re-arms OnOutOfHealth.
	if (Attribute == GetHealthAttribute() && NewValue > 0.f)
		bOutOfHealth = false;
}

void UFPSHealthSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	if (Data.EvaluatedData.Attribute == GetIncomingDamageAttribute())
	{
		float Remaining = GetIncomingDamage();
		SetIncomingDamage(0.f);   // empty the mailbox

		// 1. Temporary shield breaks first.
		const float AbsorbedByTemporary = FMath::Min(GetTemporaryShield(), FMath::Max(Remaining, 0.f));
		if (AbsorbedByTemporary > 0.f)
		{
			SetTemporaryShield(GetTemporaryShield() - AbsorbedByTemporary);
			Remaining -= AbsorbedByTemporary;
		}

		// 2. Then the regular shield.
		const float AbsorbedByShield = FMath::Min(GetShield(), FMath::Max(Remaining, 0.f));
		if (AbsorbedByShield > 0.f)
		{
			SetShield(GetShield() - AbsorbedByShield);
			Remaining -= AbsorbedByShield;
		}

		// 3. The rest hits Health.
		if (Remaining > 0.f)
			SetHealth(FMath::Clamp(GetHealth() - Remaining, 0.f, GetMaxHealth()));
	}

	// Fire once when Health crosses to 0 (from damage or anything else that executed).
	const bool bWasOutOfHealth = bOutOfHealth;
	bOutOfHealth = GetHealth() <= 0.f;
	if (bOutOfHealth && !bWasOutOfHealth)
	{
		const FGameplayEffectContextHandle& Context = Data.EffectSpec.GetEffectContext();
		UE_LOG(LogTemp, Log, TEXT("%s is out of health."), *GetNameSafe(GetOwningActor()));
		OnOutOfHealth.Broadcast(Context.GetOriginalInstigator(), Context.GetEffectCauser(), &Data.EffectSpec, Data.EvaluatedData.Magnitude);
	}
}

void UFPSHealthSet::OnRep_Health(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFPSHealthSet, Health, OldValue);
}

void UFPSHealthSet::OnRep_MaxHealth(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFPSHealthSet, MaxHealth, OldValue);
}

void UFPSHealthSet::OnRep_Shield(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFPSHealthSet, Shield, OldValue);
}

void UFPSHealthSet::OnRep_TemporaryShield(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFPSHealthSet, TemporaryShield, OldValue);
}

void UFPSHealthSet::OnRep_Armor(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UFPSHealthSet, Armor, OldValue);
}
