#include "AbilitySystem/FPSEconomy.h"
#include "AbilitySystem/AttributeSets/FPSEconomySet.h"   // ETF / ETFGainMultiplier attributes
#include "AbilitySystemComponent.h"                      // GetNumericAttribute, ApplyModToAttribute
#include "AbilitySystemGlobals.h"                        // GetAbilitySystemComponentFromActor
#include "Engine/World.h"                                // UWorld::GetGameState
#include "GameFramework/GameStateBase.h"                 // AGameStateBase::PlayerArray
#include "GameFramework/PlayerState.h"                   // APlayerState
#include "GameFramework/Pawn.h"          // APlayerState::GetPawn result
#include "Helpers/FPSGameplayTags.h" 
#include "GameplayEffectTypes.h"                         // EGameplayModOp

namespace FPSEconomy
{
	float GetETF(const UAbilitySystemComponent* ASC)
	{
		return ASC ? ASC->GetNumericAttribute(UFPSEconomySet::GetETFAttribute()) : 0.f;
	}

	void GrantETF(UAbilitySystemComponent* ASC, float BaseAmount)
	{
		if (!ASC || !ASC->IsOwnerActorAuthoritative() || BaseAmount <= 0.f)
			return;
		bool bFound = false;
		const float Multiplier = ASC->GetGameplayAttributeValue(UFPSEconomySet::GetETFGainMultiplierAttribute(), bFound);
		const float Amount = BaseAmount * (bFound ? FMath::Max(Multiplier, 0.f) : 1.f);
		ASC->ApplyModToAttribute(UFPSEconomySet::GetETFAttribute(), EGameplayModOp::AddBase, Amount);
	}

	void GrantETFToTeam(const UWorld* World, float BaseAmount, bool bLivingOnly)
	{
		const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
		if (!GameState || BaseAmount <= 0.f)
			return;
		for (const TObjectPtr<APlayerState>& TeamPlayerState : GameState->PlayerArray)
		{
			if (!TeamPlayerState)
				continue;
			// Through the interface: works for any PlayerState that carries an ASC, no cast to our class.
			UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(TeamPlayerState.Get());
			if (!ASC)
				continue;
			if (bLivingOnly)
			{
				// Dead = the body is down (Status.Dead on the player's ASC) or already gone (waiting to respawn).
				const bool bDead = !TeamPlayerState->GetPawn() || ASC->HasMatchingGameplayTag(TAG_Status_Dead);
				if (bDead)
					continue;
			}
			GrantETF(ASC, BaseAmount);
		}
	}

	bool TrySpendETF(UAbilitySystemComponent* ASC, float Cost)
	{
		if (!ASC || !ASC->IsOwnerActorAuthoritative() || Cost < 0.f)
			return false;
		if (GetETF(ASC) + KINDA_SMALL_NUMBER < Cost)
			return false;
		ASC->ApplyModToAttribute(UFPSEconomySet::GetETFAttribute(), EGameplayModOp::AddBase, -Cost);
		return true;
	}
	
	void AddETFRaw(UAbilitySystemComponent* ASC, float Amount)
	{
		if (!ASC || !ASC->IsOwnerActorAuthoritative() || Amount <= 0.f)
			return;
		ASC->ApplyModToAttribute(UFPSEconomySet::GetETFAttribute(), EGameplayModOp::AddBase, Amount);
	}

}
