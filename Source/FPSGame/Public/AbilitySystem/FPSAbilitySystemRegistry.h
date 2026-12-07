#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"   // UWorldSubsystem: base class
#include "FPSAbilitySystemRegistry.generated.h"

class UFPSAbilitySystemComponent;

/** Every live FPS ASC in this world: players (on their PlayerState), enemies, dummies.
 *  For "all targets on the map" queries (detonations, spawn counts) without iterating every actor. */
UCLASS()
class FPSGAME_API UFPSAbilitySystemRegistry : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void Register(UFPSAbilitySystemComponent* ASC);
	void Unregister(UFPSAbilitySystemComponent* ASC);

	/** Copies the live entries (safe to apply effects / destroy while iterating the result). */
	void GetAll(TArray<UFPSAbilitySystemComponent*>& OutComponents) const;

private:
	TArray<TWeakObjectPtr<UFPSAbilitySystemComponent>> Components;
};
