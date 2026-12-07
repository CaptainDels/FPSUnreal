#include "Character/FPSCharacterBase.h"

#include "AbilitySystemComponent.h"                   
#include "Component/FPSAbilitySystemComponent.h"   
#include "AbilitySystem/AttributeSets/FPSHealthSet.h"                
#include "Abilities/GameplayAbilityTypes.h"            
#include "Component/FPSCharacterMovementComponent.h"   
#include "Components/CapsuleComponent.h"               
#include "GameplayEffectTypes.h"                       
#include "Helpers/FPSGameplayTags.h"                   
#include "Net/UnrealNetwork.h"                         


AFPSCharacterBase::AFPSCharacterBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UFPSCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
}

void AFPSCharacterBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPSCharacterBase, bIsDead);
}

void AFPSCharacterBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindHealthSet();
	GetWorldTimerManager().ClearTimer(DeathTimerHandle);
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------
//  Ability system
// ---------------------------------------------------------------------

UAbilitySystemComponent* AFPSCharacterBase::GetAbilitySystemComponent() const
{
	return GetFPSAbilitySystemComponent();
}

void AFPSCharacterBase::OnAbilitySystemInitialized()
{
	if (UFPSCharacterMovementComponent* FPSCharacterMovementComp = GetFPSCharacterMovementComponent())
		FPSCharacterMovementComp->RefreshMovementModeTags();

	BindHealthSet();
}

void AFPSCharacterBase::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);

	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!ASC)
		return;   // e.g. a client whose PlayerState hasn't replicated yet

	FGameplayEventData Payload;
	Payload.EventTag   = TAG_Event_Movement_Landed;
	Payload.Instigator = this;
	Payload.Target     = this;
	ASC->HandleGameplayEvent(TAG_Event_Movement_Landed, &Payload);
}

// ---------------------------------------------------------------------
//  Health → death
// ---------------------------------------------------------------------

void AFPSCharacterBase::BindHealthSet()
{
	UnbindHealthSet();
	if (!HasAuthority())
		return;   // OnOutOfHealth only fires on the server

	const UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	const UFPSHealthSet* HealthSet = ASC ? ASC->GetSet<UFPSHealthSet>() : nullptr;
	if (!HealthSet)
		return;

	OutOfHealthHandle = HealthSet->OnOutOfHealth.AddUObject(this, &AFPSCharacterBase::HandleOutOfHealth);
	BoundHealthSet = HealthSet;
}

void AFPSCharacterBase::UnbindHealthSet()
{
	if (const UFPSHealthSet* HealthSet = BoundHealthSet.Get())
		HealthSet->OnOutOfHealth.Remove(OutOfHealthHandle);

	BoundHealthSet.Reset();
	OutOfHealthHandle.Reset();
}

void AFPSCharacterBase::HandleOutOfHealth(AActor* DamageInstigator, AActor* DamageCauser, const FGameplayEffectSpec* DamageEffectSpec, float DamageMagnitude)
{
	if (bIsDead || !HasAuthority())
		return;

	bIsDead = true;   // replicates: clients run OnDeathStarted from OnRep_IsDead

	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		ASC->SetLooseGameplayTagCount(TAG_Status_Dead, 1, EGameplayTagReplicationState::TagOnly);   // block first…
		ASC->CancelAllAbilities();                                                                // …then stop what runs
		SendDeathEvents(*ASC, DamageInstigator);
	}

	OnDeathStarted();
	GetWorldTimerManager().SetTimer(DeathTimerHandle, this, &AFPSCharacterBase::OnDeathFinished, FMath::Max(DeathDuration, 0.01f), false);
}

void AFPSCharacterBase::SendDeathEvents(UAbilitySystemComponent& ASC, AActor* DamageInstigator)
{
	FGameplayEventData Payload;
	Payload.Instigator = DamageInstigator;
	Payload.Target     = this;

	Payload.EventTag = TAG_Event_Death;
	ASC.HandleGameplayEvent(TAG_Event_Death, &Payload);

	const IAbilitySystemInterface* KillerAbilitySystem = Cast<IAbilitySystemInterface>(DamageInstigator);
	UAbilitySystemComponent* KillerASC = KillerAbilitySystem ? KillerAbilitySystem->GetAbilitySystemComponent() : nullptr;
	if (KillerASC && KillerASC != &ASC)   // no "kill" credit for killing yourself
	{
		Payload.EventTag = TAG_Event_Kill;
		KillerASC->HandleGameplayEvent(TAG_Event_Kill, &Payload);
	}
}

void AFPSCharacterBase::OnRep_IsDead()
{
	if (bIsDead)
		OnDeathStarted();
}

void AFPSCharacterBase::OnDeathStarted()
{
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}

	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
		Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// The body no longer turns with its controller (player look input or AI focus).
	bUseControllerRotationYaw   = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll  = false;
	
	K2_OnDeathStarted();
}

void AFPSCharacterBase::OnDeathFinished()
{
	Destroy();
}

// ---------------------------------------------------------------------
//  Combat / team
// ---------------------------------------------------------------------

void AFPSCharacterBase::GetAimRay(FVector& OutOrigin, FVector& OutDirection) const
{
	FRotator EyesRotation;
	GetActorEyesViewPoint(OutOrigin, EyesRotation);
	OutDirection = EyesRotation.Vector();
}

void AFPSCharacterBase::SetGenericTeamId(const FGenericTeamId& NewTeamID)
{
	TeamId = NewTeamID;
}

FGenericTeamId AFPSCharacterBase::GetGenericTeamId() const
{
	return TeamId;
}

UFPSCharacterMovementComponent* AFPSCharacterBase::GetFPSCharacterMovementComponent() const
{
	return Cast<UFPSCharacterMovementComponent>(GetCharacterMovement());
}
