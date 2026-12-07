#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"   // UInterface
#include "FPSCombatInterface.generated.h"

struct FFPSAttackSpec;
struct FFPSPerRoundReloadTiming;
struct FGameplayTag;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UFPSCombatInterface : public UInterface
{
	GENERATED_BODY()
};

/** Anything that can fight: player characters, enemies, turrets…
 *  Shared abilities talk to this instead of to a concrete class. */
class FPSGAME_API IFPSCombatInterface
{
	GENERATED_BODY()

public:
	/** World-space ray shots originate from. Direction is normalized. */
	virtual void GetAimRay(FVector& OutOrigin, FVector& OutDirection) const = 0;

	/** The attack used for a slot: the player's weapon, an enemy's definition. Null = none.
 *  RoundIndex: which magazine round is being fired (INDEX_NONE = no specific round; weapons without round types ignore it). */
	virtual const FFPSAttackSpec* GetAttackSpec(const FGameplayTag& AttackSlot, int32 RoundIndex = INDEX_NONE) const { return nullptr; }
	
	/** The owning machine just committed a weapon shot (predicted, local only). Cosmetics/feel hook: recoil, camera kick.
	 *  Default: nothing (enemies, turrets…). */
	virtual void OnLocalWeaponFired() {}
	
	/** Share of the reload (0..1) after which the magazine is full: the Reload Commit notify in the reload animation.
	 *  Default 1 = at the end (no cancel window). */
	virtual float GetReloadCommitFraction() const { return 1.f; }
	
	/** Shell-by-shell reload timing from the avatar's animations (Reload Commit notifies in the start / loop sequences).
 *  False = no animation data: one round at the end of every ReloadTime. */
	virtual bool GetPerRoundReloadTiming(FFPSPerRoundReloadTiming& OutTiming) const { return false; }

	
	/** Extra spread from sustained fire, as a share of the base cone (0 = none). Default: no bloom (enemies…). */
	virtual float GetSpreadBloom() const { return 0.f; }
	
	/** Extra spread from moving / being airborne, as a share of the base cone (0 = none). Default: none (enemies…). */
	virtual float GetMovementSpread() const { return 0.f; }
	
	/** A rechamber (pump / bolt) just started and lasts Duration seconds (every machine running GA_Rebolt).
 *  Cosmetic hook: the animation stretches to it. Default: nothing (enemies…). */
	virtual void OnRechamberStarted(float Duration) {}

	
	/** A weapon shot just went off (every machine running the attack): grows the bloom. Default: nothing. */
	virtual void AddSpreadBloom() {}

};
