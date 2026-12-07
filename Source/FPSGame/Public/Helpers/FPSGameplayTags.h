#pragma once

#include "NativeGameplayTags.h"   // UE_DECLARE_GAMEPLAY_TAG_EXTERN, FNativeGameplayTag

// ---------- State.* : what the character is currently doing ----------
// Granted by running abilities (ActivationOwnedTags) or as loose tags by the movement component.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State_Airborne);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State_Sprinting);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State_Aiming);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State_Dashing);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State_Reloading);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State_Reloading_Locked);

// ---------- Status.* : conditions applied by GameplayEffects; ----------
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Status);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Status_Rooted);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Status_Stunned);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Status_Silenced);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Status_Slowed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Status_Burning);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Status_Staked);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Status_Invulnerable);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State_Charging);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State_Hovering);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State_Rebolting);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State_Grappling);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Status_InfiniteAmmo);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Status_Dead);

// ---------- Event.* : gameplay events sent to abilities ----------
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Event);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Event_Movement);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Event_Movement_Landed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Event_Death);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Event_Kill);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Event_Hit);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Event_Weapon_Reload);


// ---------- SetByCaller.* : names for magnitudes set from code ----------
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_SetByCaller);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_SetByCaller_Cooldown);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_SetByCaller_Damage);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_SetByCaller_Magnitude);

// ---------- Cooldown.* : granted while an ability is on cooldown (one unique tag per ability) ----------
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Cooldown);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Cooldown_Movement_Dash);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Cooldown_Movement_Grapple);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Cooldown_Movement_Charge);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Cooldown_Movement_Haste);

UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Cooldown_Attack_Primary);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Cooldown_Action_Special);

// ---------- InputTag.* : input slots, routed to whichever ability is granted on that slot ----------
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_InputTag);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_InputTag_Primary);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_InputTag_Secondary);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_InputTag_Special);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_InputTag_Movement);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_InputTag_Jump);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_InputTag_Sprint);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_InputTag_Aim);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_InputTag_Reload);

// ---------- Ability.* : what an ability IS (asset tags); used by AI, cancel/block rules, cooldowns ----------
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Ability);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Ability_Locomotion);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Ability_Locomotion_Jump);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Ability_Locomotion_Sprint);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Ability_Locomotion_Movement);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Ability_Action);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Ability_Action_Aim);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Ability_Action_Fire);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Ability_Action_Reload);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Ability_Action_Rebolt);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Ability_Action_Special);

// ---------- Attack.* : attack slots a fighter exposes (independent of input; enemies have no keys) ----------
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Attack);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Attack_Primary);

// ---------- GameplayCue.* : cosmetic events (VFX, sound, ropes); never gameplay ----------
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_GameplayCue_Grapple);
