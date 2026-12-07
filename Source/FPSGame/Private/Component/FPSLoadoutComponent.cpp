#include "Component/FPSLoadoutComponent.h"

#include "AbilitySystemInterface.h"                  // IAbilitySystemInterface
#include "Component/FPSAbilitySystemComponent.h"     // UFPSAbilitySystemComponent
#include "Data/FPSClassDefinition.h"                 // UFPSClassDefinition
#include "Data/FPSRunUpgradeDefinition.h"            // UFPSRunUpgradeDefinition
#include "Data/FPSWeaponDefinition.h"                // UFPSWeaponDefinition
#include "Data/FPSWeaponModifierDefinition.h"        // UFPSWeaponModifierDefinition (attack-spec part)
#include "GameFramework/Actor.h"                     // AActor::HasAuthority
#include "GameplayAbilitySpec.h"                     // FGameplayAbilitySpec (level)
#include "GameplayEffect.h"                          // UGameplayEffect
#include "GameplayTagContainer.h"                    // FGameplayTagContainer
#include "Helpers/FPSGameplayTags.h"                 // TAG_Status, TAG_Cooldown, TAG_Status_Dead
#include "Net/UnrealNetwork.h"                       // DOREPLIFETIME
#include "AbilitySystem/AttributeSets/FPSWeaponSet.h"   // UFPSWeaponSet::GetAmmoAttribute
#include "GameplayEffectTypes.h"

UFPSLoadoutComponent::UFPSLoadoutComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UFPSLoadoutComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UFPSLoadoutComponent, ClassDefinition);
	DOREPLIFETIME(UFPSLoadoutComponent, Upgrades);

}

// ---------------------------------------------------------------------
//  Class and weapon
// ---------------------------------------------------------------------

void UFPSLoadoutComponent::SetClassDefinition(const UFPSClassDefinition* NewClassDefinition)
{
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || NewClassDefinition == ClassDefinition)
		return;

	RevokeClass();
	ClassDefinition = NewClassDefinition;
	GrantClass();
	RebuildAttackSpec();
	OnClassDefinitionChanged.Broadcast(ClassDefinition);   // OnRep never runs on the server
}

const UFPSWeaponDefinition* UFPSLoadoutComponent::GetWeaponDefinition() const
{
	return ClassDefinition ? ClassDefinition->Weapon.Get() : nullptr;
}

void UFPSLoadoutComponent::OnRep_ClassDefinition()
{
	RebuildAttackSpec();   // clients trace locally, so they need the spec too
	OnClassDefinitionChanged.Broadcast(ClassDefinition);
}

void UFPSLoadoutComponent::ResetForRespawn()
{
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
		return;

	if (UFPSAbilitySystemComponent* ASC = GetFPSAbilitySystemComponent())
	{
		FGameplayTagContainer TransientTags;
		TransientTags.AddTag(TAG_Status);     // Rooted, Stunned, Slowed, Burning…
		TransientTags.AddTag(TAG_Cooldown);   // every ability cooldown (refills charges)
		ASC->RemoveActiveEffectsWithGrantedTags(TransientTags);
		ASC->SetLooseGameplayTagCount(TAG_Status_Dead, 0, EGameplayTagReplicationState::TagOnly);
	}
	
	// A fresh body starts with a plain magazine.
	MagazineRounds.Reset();
	IncomingRoundType = nullptr;

	// Re-grant the class: fresh ability specs + its Instant init effect restores Health/Shield/speeds.
	// Upgrades are untouched: their Infinite stat effects and abilities persist on the PlayerState's ASC.
	RevokeClass();
	GrantClass();
}

UFPSAbilitySystemComponent* UFPSLoadoutComponent::GetFPSAbilitySystemComponent() const
{
	const IAbilitySystemInterface* AbilitySystemInterface = Cast<IAbilitySystemInterface>(GetOwner());
	return AbilitySystemInterface ? Cast<UFPSAbilitySystemComponent>(AbilitySystemInterface->GetAbilitySystemComponent()) : nullptr;
}

void UFPSLoadoutComponent::GrantClass()
{
	UFPSAbilitySystemComponent* ASC = GetFPSAbilitySystemComponent();
	if (!ASC || !ClassDefinition)
		return;

	for (const UFPSAbilitySet* AbilitySet : ClassDefinition->AbilitySets)
	{
		if (AbilitySet)
			AbilitySet->GiveToAbilitySystem(ASC, &ClassGrantedHandles, GetOwner());
	}

	if (const UFPSWeaponDefinition* Weapon = GetWeaponDefinition())
	{
		for (const UFPSAbilitySet* AbilitySet : Weapon->AbilitySets)
		{
			if (AbilitySet)
				AbilitySet->GiveToAbilitySystem(ASC, &WeaponGrantedHandles, GetOwner());
		}
	}
}

void UFPSLoadoutComponent::RevokeClass()
{
	if (UFPSAbilitySystemComponent* ASC = GetFPSAbilitySystemComponent())
	{
		WeaponGrantedHandles.TakeFromAbilitySystem(ASC);
		ClassGrantedHandles.TakeFromAbilitySystem(ASC);
	}
}

void UFPSLoadoutComponent::RebuildAttackSpec()
{
	RoundSpecCache.Reset();   // every round spec derives from this one

	const UFPSWeaponDefinition* Weapon = GetWeaponDefinition();
	if (!Weapon)
	{
		ResolvedAttackSpec = FFPSAttackSpec();
		return;
	}

	ResolvedAttackSpec = Weapon->AttackSpec;   // base: delivery pointer + base payloads + self effects
	bResolvedDeliveryOverridden = false;
	ResolvedDeliveryPriority = 0;

	for (const FFPSUpgradeEntry& Entry : Upgrades)   // replicated order = same result everywhere
	{
		const UFPSWeaponModifierDefinition* Modifier = Cast<UFPSWeaponModifierDefinition>(Entry.Definition);
		if (Modifier && Entry.StackCount > 0)
			AddModifierToSpec(ResolvedAttackSpec, *Modifier, Entry.StackCount, bResolvedDeliveryOverridden, ResolvedDeliveryPriority);
	}
}


void UFPSLoadoutComponent::AddModifierToSpec(FFPSAttackSpec& Spec, const UFPSWeaponModifierDefinition& Modifier, int32 StackCount,
	bool& bDeliveryOverridden, int32& BestPriority)
{
	for (const FFPSHitPayload& Payload : Modifier.AddedPayloads)
	{
		FFPSHitPayload& Added = Spec.Payloads.Add_GetRef(Payload);
		Added.Magnitude.Value *= StackCount;
	}

	if (Modifier.DeliveryOverride && (!bDeliveryOverridden || Modifier.DeliveryPriority > BestPriority))
	{
		Spec.Delivery = Modifier.DeliveryOverride;
		BestPriority = Modifier.DeliveryPriority;
		bDeliveryOverridden = true;
	}
}


// ---------------------------------------------------------------------
//  Run upgrades
// ---------------------------------------------------------------------

bool UFPSLoadoutComponent::AddUpgrade(const UFPSRunUpgradeDefinition* Upgrade)
{
	const AActor* Owner = GetOwner();
	UFPSAbilitySystemComponent* ASC = GetFPSAbilitySystemComponent();
	if (!Upgrade || !Owner || !Owner->HasAuthority() || !ASC)
		return false;

	FFPSUpgradeEntry* Entry = Upgrades.FindByPredicate(
		[Upgrade](const FFPSUpgradeEntry& Existing) { return Existing.Definition == Upgrade; });
	if (Entry && Entry->StackCount >= Upgrade->MaxStacks)
		return false;   // already maxed: the pickup should not be consumed

	FFPSAbilitySet_GrantedHandles& Receipt = UpgradeGrantedHandles.FindOrAdd(Upgrade);
	if (!Entry)
	{
		Entry = &Upgrades.AddDefaulted_GetRef();
		Entry->Definition = Upgrade;
		if (Upgrade->AbilitySet)
			Upgrade->AbilitySet->GiveToAbilitySystem(ASC, &Receipt, GetOwner());   // abilities: once
	}

	++Entry->StackCount;
	ApplyUpgradeStack(*Upgrade, Receipt);               // stats: once per stack
	SetUpgradeAbilityLevel(Receipt, Entry->StackCount);   // abilities: level = stacks

	RebuildAttackSpec();
	OnUpgradesChanged.Broadcast();   // OnRep never runs on the server
	return true;
}

void UFPSLoadoutComponent::RemoveUpgrade(const UFPSRunUpgradeDefinition* Upgrade)
{
	const AActor* Owner = GetOwner();
	if (!Upgrade || !Owner || !Owner->HasAuthority())
		return;

	const int32 Index = Upgrades.IndexOfByPredicate(
		[Upgrade](const FFPSUpgradeEntry& Existing) { return Existing.Definition == Upgrade; });
	if (Index == INDEX_NONE)
		return;

	if (UFPSAbilitySystemComponent* ASC = GetFPSAbilitySystemComponent())
	{
		if (FFPSAbilitySet_GrantedHandles* Receipt = UpgradeGrantedHandles.Find(Upgrade))
			Receipt->TakeFromAbilitySystem(ASC);
	}
	UpgradeGrantedHandles.Remove(Upgrade);
	Upgrades.RemoveAt(Index);

	RebuildAttackSpec();
	OnUpgradesChanged.Broadcast();
}

int32 UFPSLoadoutComponent::GetUpgradeStacks(const UFPSRunUpgradeDefinition* Upgrade) const
{
	const FFPSUpgradeEntry* Entry = Upgrades.FindByPredicate(
		[Upgrade](const FFPSUpgradeEntry& Existing) { return Existing.Definition == Upgrade; });
	return Entry ? Entry->StackCount : 0;
}

void UFPSLoadoutComponent::OnRep_Upgrades()
{
	RebuildAttackSpec();   // clients trace with the resolved delivery, so they must resolve too
	OnUpgradesChanged.Broadcast();
}

void UFPSLoadoutComponent::ApplyUpgradeStack(const UFPSRunUpgradeDefinition& Upgrade, FFPSAbilitySet_GrantedHandles& Receipt)
{
	UFPSAbilitySystemComponent* ASC = GetFPSAbilitySystemComponent();
	if (!ASC)
		return;

	for (const TSubclassOf<UGameplayEffect>& EffectClass : Upgrade.StatEffects)
	{
		if (!EffectClass)
			continue;
		const UGameplayEffect* EffectCDO = EffectClass->GetDefaultObject<UGameplayEffect>();
		Receipt.AddGameplayEffectHandle(ASC->ApplyGameplayEffectToSelf(EffectCDO, 1.f, ASC->MakeEffectContext()));
	}
}

void UFPSLoadoutComponent::SetUpgradeAbilityLevel(const FFPSAbilitySet_GrantedHandles& Receipt, int32 Level)
{
	UFPSAbilitySystemComponent* ASC = GetFPSAbilitySystemComponent();
	if (!ASC)
		return;

	for (const FGameplayAbilitySpecHandle& Handle : Receipt.GetAbilitySpecHandles())
	{
		FGameplayAbilitySpec* Spec = ASC->FindAbilitySpecFromHandle(Handle);
		if (Spec && Spec->Level != Level)
		{
			Spec->Level = Level;
			ASC->MarkAbilitySpecDirty(*Spec);   // replicate the new level to the owning client
		}
	}
}

// ---------------------------------------------------------------------

const FFPSAttackSpec* UFPSLoadoutComponent::GetResolvedAttackSpec(int32 RoundIndex) const
{
	if (!ResolvedAttackSpec.Delivery)
		return nullptr;
	const UFPSWeaponModifierDefinition* RoundType = GetRoundType(RoundIndex);
	if (!RoundType)
		return &ResolvedAttackSpec;   // basic round
	if (const TSharedPtr<FFPSAttackSpec>* Cached = RoundSpecCache.Find(RoundType))
		return Cached->Get();
	// Weapon + upgrades + this round's payloads / delivery override (same priority rules as upgrades).
	TSharedPtr<FFPSAttackSpec> RoundSpec = MakeShared<FFPSAttackSpec>(ResolvedAttackSpec);
	bool bOverridden = bResolvedDeliveryOverridden;
	int32 Priority = ResolvedDeliveryPriority;
	AddModifierToSpec(*RoundSpec, *RoundType, /*StackCount=*/1, bOverridden, Priority);
	RoundSpecCache.Add(RoundType, RoundSpec);
	return RoundSpec.Get();
}
const UFPSWeaponModifierDefinition* UFPSLoadoutComponent::GetRoundType(int32 RoundIndex) const
{
	return MagazineRounds.IsValidIndex(RoundIndex) ? MagazineRounds[RoundIndex].Get() : nullptr;
}
void UFPSLoadoutComponent::BeginPlay()
{
	Super::BeginPlay();
	const AActor* Owner = GetOwner();
	if (UFPSAbilitySystemComponent* ASC = (Owner && Owner->HasAuthority()) ? GetFPSAbilitySystemComponent() : nullptr)
	{
		AmmoChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(UFPSWeaponSet::GetAmmoAttribute())
			.AddUObject(this, &UFPSLoadoutComponent::OnAmmoChanged);
	}
}
void UFPSLoadoutComponent::OnAmmoChanged(const FOnAttributeChangeData& ChangeData)
{
	const int32 OldAmmo = FMath::Max(FMath::RoundToInt(ChangeData.OldValue), 0);
	const int32 NewAmmo = FMath::Max(FMath::RoundToInt(ChangeData.NewValue), 0);
	if (NewAmmo <= OldAmmo)
		return;   // a shot: nothing to do, the next round is simply MagazineRounds[Ammo - 1]
	// 1. Rounds above the old ammo were fired: drop them.
	if (MagazineRounds.Num() > OldAmmo)
		MagazineRounds.SetNum(OldAmmo);
	// 2. New rounds go to the bottom (index 0): the older rounds above them are fired first.
	for (int32 Added = 0; Added < NewAmmo - OldAmmo; ++Added)
		MagazineRounds.Insert(IncomingRoundType, 0);
	OnUpgradesChanged.Broadcast();   // HUD / panel
}
void UFPSLoadoutComponent::OnRep_MagazineRounds()
{
	OnUpgradesChanged.Broadcast();   // round specs are built on demand: nothing to rebuild
}

void UFPSLoadoutComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RevokeClass();
	if (UFPSAbilitySystemComponent* ASC = GetFPSAbilitySystemComponent())
	{
		// Run upgrades: take back everything each one granted.
		for (TPair<const UFPSRunUpgradeDefinition*, FFPSAbilitySet_GrantedHandles>& Pair : UpgradeGrantedHandles)
			Pair.Value.TakeFromAbilitySystem(ASC);
		// Magazine rounds: stop listening to Ammo (bound in BeginPlay, server only; removing an unbound handle is harmless).
		ASC->GetGameplayAttributeValueChangeDelegate(UFPSWeaponSet::GetAmmoAttribute()).Remove(AmmoChangedHandle);
	}
	UpgradeGrantedHandles.Reset();
	AmmoChangedHandle.Reset();
	MagazineRounds.Reset();
	RoundSpecCache.Reset();
	Super::EndPlay(EndPlayReason);
}
