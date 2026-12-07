#include "Helpers/FPSGameplayTags.h"

// ---------- State.* ----------
UE_DEFINE_GAMEPLAY_TAG(TAG_State, "State");
UE_DEFINE_GAMEPLAY_TAG(TAG_State_Airborne, "State.Airborne");
UE_DEFINE_GAMEPLAY_TAG(TAG_State_Sprinting, "State.Sprinting");
UE_DEFINE_GAMEPLAY_TAG(TAG_State_Aiming, "State.Aiming");
UE_DEFINE_GAMEPLAY_TAG(TAG_State_Dashing, "State.Dashing");
UE_DEFINE_GAMEPLAY_TAG(TAG_State_Hovering, "State.Hovering");
UE_DEFINE_GAMEPLAY_TAG(TAG_State_Rebolting, "State.Rebolting");
UE_DEFINE_GAMEPLAY_TAG(TAG_State_Grappling, "State.Grappling");
UE_DEFINE_GAMEPLAY_TAG(TAG_State_Reloading, "State.Reloading");
UE_DEFINE_GAMEPLAY_TAG(TAG_State_Reloading_Locked, "State.Reloading.Locked");


// ---------- Status.* ----------
UE_DEFINE_GAMEPLAY_TAG(TAG_Status, "Status");
UE_DEFINE_GAMEPLAY_TAG(TAG_Status_Rooted, "Status.Rooted");
UE_DEFINE_GAMEPLAY_TAG(TAG_Status_Stunned, "Status.Stunned");
UE_DEFINE_GAMEPLAY_TAG(TAG_Status_Silenced, "Status.Silenced");
UE_DEFINE_GAMEPLAY_TAG(TAG_Status_Slowed, "Status.Slowed");
UE_DEFINE_GAMEPLAY_TAG(TAG_Status_Burning, "Status.Burning");
UE_DEFINE_GAMEPLAY_TAG(TAG_Status_Staked, "Status.Staked");
UE_DEFINE_GAMEPLAY_TAG(TAG_Status_Invulnerable, "Status.Invulnerable");
UE_DEFINE_GAMEPLAY_TAG(TAG_State_Charging, "State.Charging");
UE_DEFINE_GAMEPLAY_TAG(TAG_Status_InfiniteAmmo, "Status.InfiniteAmmo");

UE_DEFINE_GAMEPLAY_TAG(TAG_Status_Dead, "Status.Dead");

// ---------- Event.* ----------
UE_DEFINE_GAMEPLAY_TAG(TAG_Event, "Event");
UE_DEFINE_GAMEPLAY_TAG(TAG_Event_Movement, "Event.Movement");
UE_DEFINE_GAMEPLAY_TAG(TAG_Event_Movement_Landed, "Event.Movement.Landed");
UE_DEFINE_GAMEPLAY_TAG(TAG_Event_Death, "Event.Death");
UE_DEFINE_GAMEPLAY_TAG(TAG_Event_Kill, "Event.Kill");
UE_DEFINE_GAMEPLAY_TAG(TAG_Event_Hit, "Event.Hit");
UE_DEFINE_GAMEPLAY_TAG(TAG_Event_Weapon_Reload, "Event.Weapon.Reload");


// ---------- SetByCaller.* ----------
UE_DEFINE_GAMEPLAY_TAG(TAG_SetByCaller, "SetByCaller");
UE_DEFINE_GAMEPLAY_TAG(TAG_SetByCaller_Cooldown, "SetByCaller.Cooldown");
UE_DEFINE_GAMEPLAY_TAG(TAG_SetByCaller_Damage, "SetByCaller.Damage");
UE_DEFINE_GAMEPLAY_TAG(TAG_SetByCaller_Magnitude, "SetByCaller.Magnitude");

// ---------- Cooldown.* ----------
UE_DEFINE_GAMEPLAY_TAG(TAG_Cooldown, "Cooldown");
UE_DEFINE_GAMEPLAY_TAG(TAG_Cooldown_Movement_Dash, "Cooldown.Movement.Dash");
UE_DEFINE_GAMEPLAY_TAG(TAG_Cooldown_Movement_Grapple, "Cooldown.Movement.Grapple");
UE_DEFINE_GAMEPLAY_TAG(TAG_Cooldown_Movement_Charge, "Cooldown.Movement.Charge");
UE_DEFINE_GAMEPLAY_TAG(TAG_Cooldown_Movement_Haste, "Cooldown.Movement.Haste");

UE_DEFINE_GAMEPLAY_TAG(TAG_Cooldown_Attack_Primary, "Cooldown.Attack.Primary");
UE_DEFINE_GAMEPLAY_TAG(TAG_Cooldown_Action_Special, "Cooldown.Action.Special");

// ---------- InputTag.* ----------
UE_DEFINE_GAMEPLAY_TAG(TAG_InputTag, "InputTag");
UE_DEFINE_GAMEPLAY_TAG(TAG_InputTag_Primary, "InputTag.Primary");
UE_DEFINE_GAMEPLAY_TAG(TAG_InputTag_Secondary, "InputTag.Secondary");
UE_DEFINE_GAMEPLAY_TAG(TAG_InputTag_Special, "InputTag.Special");
UE_DEFINE_GAMEPLAY_TAG(TAG_InputTag_Movement, "InputTag.Movement");
UE_DEFINE_GAMEPLAY_TAG(TAG_InputTag_Jump, "InputTag.Jump");
UE_DEFINE_GAMEPLAY_TAG(TAG_InputTag_Sprint, "InputTag.Sprint");
UE_DEFINE_GAMEPLAY_TAG(TAG_InputTag_Aim, "InputTag.Aim");
UE_DEFINE_GAMEPLAY_TAG(TAG_InputTag_Reload, "InputTag.Reload");

// ---------- Ability.* ----------
UE_DEFINE_GAMEPLAY_TAG(TAG_Ability, "Ability");
UE_DEFINE_GAMEPLAY_TAG(TAG_Ability_Locomotion, "Ability.Locomotion");
UE_DEFINE_GAMEPLAY_TAG(TAG_Ability_Locomotion_Jump, "Ability.Locomotion.Jump");
UE_DEFINE_GAMEPLAY_TAG(TAG_Ability_Locomotion_Sprint, "Ability.Locomotion.Sprint");
UE_DEFINE_GAMEPLAY_TAG(TAG_Ability_Locomotion_Movement, "Ability.Locomotion.Movement");
UE_DEFINE_GAMEPLAY_TAG(TAG_Ability_Action, "Ability.Action");
UE_DEFINE_GAMEPLAY_TAG(TAG_Ability_Action_Aim, "Ability.Action.Aim");
UE_DEFINE_GAMEPLAY_TAG(TAG_Ability_Action_Fire, "Ability.Action.Fire");
UE_DEFINE_GAMEPLAY_TAG(TAG_Ability_Action_Reload, "Ability.Action.Reload");
UE_DEFINE_GAMEPLAY_TAG(TAG_Ability_Action_Rebolt, "Ability.Action.Rebolt");
UE_DEFINE_GAMEPLAY_TAG(TAG_Ability_Action_Special, "Ability.Action.Special");

// ---------- Attack.* ----------
UE_DEFINE_GAMEPLAY_TAG(TAG_Attack, "Attack");
UE_DEFINE_GAMEPLAY_TAG(TAG_Attack_Primary, "Attack.Primary");

// ---------- GameplayCue.* ----------
UE_DEFINE_GAMEPLAY_TAG(TAG_GameplayCue_Grapple, "GameplayCue.Grapple");