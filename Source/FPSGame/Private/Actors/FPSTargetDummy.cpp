#include "Actors/FPSTargetDummy.h"

#include "Component/FPSAbilitySystemComponent.h"   
#include "AbilitySystem/AttributeSets/FPSHealthSet.h"                
#include "AbilitySystemComponent.h"                    
#include "Components/StaticMeshComponent.h"            
#include "GameplayEffectTypes.h"                       
#include "Helpers/FPSTeams.h"                          

AFPSTargetDummy::AFPSTargetDummy()
{
	bReplicates = true;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	RootComponent = Mesh;

	AbilitySystemComponent = CreateDefaultSubobject<UFPSAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);

	HealthSet = CreateDefaultSubobject<UFPSHealthSet>(TEXT("HealthSet"));

	TeamId = FPSTeams::Enemies;
}

UAbilitySystemComponent* AFPSTargetDummy::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void AFPSTargetDummy::BeginPlay()
{
	Super::BeginPlay();

	AbilitySystemComponent->InitAbilityActorInfo(this, this);   // owner and avatar are both the dummy

	HealthChangedHandle = AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UFPSHealthSet::GetHealthAttribute())
		.AddUObject(this, &AFPSTargetDummy::OnHealthChanged);

	if (HasAuthority())
	{
		OutOfHealthHandle = HealthSet->OnOutOfHealth.AddUObject(this, &AFPSTargetDummy::HandleOutOfHealth);
		ResetHealth();
	}
}

void AFPSTargetDummy::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	HealthSet->OnOutOfHealth.Remove(OutOfHealthHandle);
	AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UFPSHealthSet::GetHealthAttribute()).Remove(HealthChangedHandle);
	GetWorldTimerManager().ClearTimer(ResetTimerHandle);
	Super::EndPlay(EndPlayReason);
}

void AFPSTargetDummy::ResetHealth()
{
	AbilitySystemComponent->SetNumericAttributeBase(UFPSHealthSet::GetMaxHealthAttribute(), StartingHealth);
	AbilitySystemComponent->SetNumericAttributeBase(UFPSHealthSet::GetHealthAttribute(), StartingHealth);
	AbilitySystemComponent->SetNumericAttributeBase(UFPSHealthSet::GetArmorAttribute(), StartingArmor);
}

void AFPSTargetDummy::HandleOutOfHealth(AActor* DamageInstigator, AActor* DamageCauser, const FGameplayEffectSpec* DamageEffectSpec, float DamageMagnitude)
{
	GetWorldTimerManager().SetTimer(ResetTimerHandle, this, &AFPSTargetDummy::ResetHealth, FMath::Max(ResetDelay, 0.01f), false);
}

void AFPSTargetDummy::OnHealthChanged(const FOnAttributeChangeData& ChangeData)
{
#if ENABLE_DRAW_DEBUG
	const float Delta = ChangeData.NewValue - ChangeData.OldValue;
	DrawDebugString(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 120.f),
		FString::Printf(TEXT("%.0f  (%+.0f)"), ChangeData.NewValue, Delta),
		nullptr, Delta < 0.f ? FColor::Red : FColor::Green, 1.f, true);
#endif
}
