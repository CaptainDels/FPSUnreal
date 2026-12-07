#include "Room/FPSRoomHelpers.h"
#include "AbilitySystemComponent.h"                      // HasMatchingGameplayTag
#include "AbilitySystemGlobals.h"                        // GetAbilitySystemComponentFromActor
#include "GameFramework/Character.h"                     // ACharacter::GetCharacterMovement
#include "GameFramework/CharacterMovementComponent.h"    // StopMovementImmediately
#include "GameFramework/Pawn.h"                          // APawn::TeleportTo, GetController
#include "GameFramework/PlayerController.h"              // SetControlRotation, ClientSetRotation
#include "Helpers/FPSGameplayTags.h"                     // TAG_Status_Dead

namespace FPSRoom
{
	bool IsLivingPawn(const APawn* Pawn)
	{
		if (!Pawn)
			return false;
		const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn);
		return !(ASC && ASC->HasMatchingGameplayTag(TAG_Status_Dead));
	}

	void TeleportPlayerPawn(APawn& Pawn, const FVector& Location, float Yaw)
	{
		const FRotator Rotation(0.f, Yaw, 0.f);   // yaw only: never arrive looking at the floor
		if (!Pawn.TeleportTo(Location, Rotation))
			Pawn.TeleportTo(Location, Rotation, /*bIsATest=*/false, /*bNoCheck=*/true);   // spot blocked: place it anyway

		if (const ACharacter* Character = Cast<ACharacter>(&Pawn))
		{
			if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
				Movement->StopMovementImmediately();
		}
		if (APlayerController* PlayerController = Cast<APlayerController>(Pawn.GetController()))
		{
			PlayerController->SetControlRotation(Rotation);
			PlayerController->ClientSetRotation(Rotation);   // the owning client's view follows
		}
	}
}
