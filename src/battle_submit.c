#include "battle_submit.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

static int skill_command_action(const cg_tech_record *tech, int *action)
{
    static const struct {
        const char *name;
        int action;
    } handlers[] = {
        { "TECH_None", 0 },
        { "TECH_NormalAttack", 4 },
        { "TECH_NormalGuard", 1 },
        { "TECH_ContinuationAttack", 16 },
        { "TECH_CrossCounter", 42 },
        { "TECH_Parameter", 17 },
        { "TECH_Taunt", 4001 },
        { "TECH_SpiracleShot", 18 },
        { "TECH_Heal_Magic", 45 },
        { "TECH_Attack_Magic", 46 },
        { "TECH_Reflection_Physics", 51 },
        { "TECH_Absorb_Physics", 52 },
        { "TECH_Ineffective_Physics", 53 },
        { "TECH_Reflection_Magic", 55 },
        { "TECH_Absorb_Magic", 54 },
        { "TECH_Ineffective_Magic", 56 },
        { "TECH_BodyGuard", 40 },
        { "TECH_Dorain", 47 },
        { "TECH_LpRecovery", 57 },
        { "TECH_StatusChange", 48 },
        { "TECH_StatusRecover", 49 },
        { "TECH_Revive", 50 },
        { "TECH_Treat_Type", 58 },
        { "TECH_Reverse_Type", 59 },
        { "TECH_SpecialGuard", 43 },
        { "TECH_MagicGuard", 44 },
        { "TECH_Mikawashi", 41 },
        { "TECH_Consentration", 60 },
        { "TECH_Forcecut", 23 },
        { "TECH_GuardBreak", 22 },
        { "TECH_GuardBreakEx", 4003 },
        { "TECH_Steal", 64 },
        { "TECH_Death", 73 },
        { "TECH_StatusAttack", 74 },
        { "TECH_EquipBreakAttack", 75 },
        { "TECH_GoldAttack", 76 },
        { "TECH_EnergyDrain", 77 },
        { "TECH_Bomb", 78 },
        { "TECH_Sacrifice", 79 },
        { "TECH_BloodAttack", 80 },
        { "TECH_Summon", 81 },
        { "TECH_Position", 2 },
        { "TECH_RandomShot", 24 },
        { "TECH_Assassin", 26 },
        { "TECH_PanicAttack", 25 },
        { "TECH_EarthQuake", 82 },
        { "TECH_Dance", 66 },
        { "TECH_DefUp", 67 },
        { "TECH_DefDown", 68 },
        { "TECH_AtkUp", 69 },
        { "TECH_AtkDown", 70 },
        { "TECH_AglUp", 71 },
        { "TECH_AglDown", 72 },
        { "TECH_BlastWave", 4000 },
        { "TECH_Ranbu", 27 },
        { "TECH_AttackAll", 28 },
        { "TECH_DetectEnemy", 29 },
        { "TECH_UrgentAllowance", 30 },
        { "TECH_UrgentMedic", 31 },
        { "TECH_IndirectStatusAttack", 32 },
        { "TECH_AxeBomber", 33 },
        { "TECH_UltimateAttack", 34 },
        { "TECH_PickPocket", 35 },
        { "TECH_RcvUp", 36 },
        { "TECH_RcvDown", 83 },
        { "TECH_Parrying", 37 },
        { "TECH_Provocation", 39 },
        { "TECH_DelayAttack", 2500 },
        { "TECH_Wattack", 2501 },
        { "TECH_FullBodyGuard", 2502 },
        { "TECH_FirstAttack", 2503 },
        { "TECH_Copy", 2505 },
        { "TECH_Madmax", 2506 },
        { "TECH_MadmaxEx", 4002 },
        { "TECH_Acid", 2600 },
        { "TECH_MonWind", 2601 },
        { "TECH_Barrier", 2601 },
        { "TECH_RiderBreak", 2508 },
        { "TECH_MagicMissile", 2509 }
    };
    size_t i;

    for (i = 0; i < sizeof(handlers) / sizeof(handlers[0]); ++i) {
        if (strcmp((const char *)tech->text[1], handlers[i].name) == 0) {
            *action = handlers[i].action;
            return 1;
        }
    }
    return 0;
}

static int submit_skill_command(void *opaque, int character, int skill_slot,
                                  int level, int target, int tech_index, int flags)
{
    const cg_battle_submit_context *context = opaque;
    const cg_tech_record *tech;
    int action;
    int status;

    (void)skill_slot;
    (void)level;
    (void)flags;
    if (context == NULL || context->techs == NULL || context->techs->entries == NULL ||
        tech_index < 0 || (size_t)tech_index >= context->techs->count) return -1;
    tech = &context->techs->entries[tech_index];
    if (!skill_command_action(tech, &action)) return -1;
    status = cg_battle_submit(character, action, target,
                                action == 0 ? -1 : tech->fields[0], context);
    return status < 0 ? -1 : 1;
}

static int submit_rider_pet_command(void *opaque, int character, int skill_slot,
                                      int level, int target, int tech_index, int flags)
{
    const cg_battle_submit_context *context = opaque;
    cg_battle_character_view view;
    cg_character_runtime *owner;
    int tech = -1;
    int action = 0;
    int status;

    (void)skill_slot;
    (void)level;
    (void)flags;
    if (context == NULL || context->actors == NULL || context->characters == NULL ||
        context->techs == NULL ||
        (context->techs->count != 0 && context->techs->entries == NULL)) return -1;
    if (cg_battle_character_read(context->characters, character, &view) != 1) return 0;
    if (view.kind == 3) {
        owner = cg_character_pool_get(context->actors->characters, view.owner);
        if (owner != NULL && owner->work_7d8 != -1) action = 2507;
    }
    if (tech_index >= 0 && (size_t)tech_index < context->techs->count) {
        tech = context->techs->entries[tech_index].fields[0];
    }
    status = cg_battle_submit(character, action, target, tech, context);
    return status < 0 ? -1 : 1;
}

static int submit_rider_command(void *opaque, int character, int skill_slot,
                                  int level, int target, int tech_index, int flags)
{
    const cg_battle_submit_context *context = opaque;
    cg_battle_actor_state state;
    int tech = -1;
    int status;

    (void)skill_slot;
    (void)level;
    (void)flags;
    if (context == NULL || context->actors == NULL || context->techs == NULL ||
        (context->techs->count != 0 && context->techs->entries == NULL)) return -1;
    if (cg_battle_actor_read(context->actors, character, &state) != 1) return 0;
    if (state.state == 0) return 0;
    if (tech_index >= 0 && (size_t)tech_index < context->techs->count) {
        tech = context->techs->entries[tech_index].fields[0];
    }
    status = cg_battle_submit(character, 2507, target, tech, context);
    return status < 0 ? -1 : 1;
}

static int submit_metamorphosis_command(void *opaque, int character, int skill_slot,
                                          int level, int target, int tech_index, int flags)
{
    const cg_battle_submit_context *context = opaque;
    cg_character_runtime *owner;
    int index;
    int type;

    (void)target;
    (void)tech_index;
    (void)flags;
    if (context == NULL || context->actors == NULL || context->skills == NULL || context->techs == NULL ||
        (context->skills->count != 0 && context->skills->entries == NULL) ||
        (context->techs->count != 0 && context->techs->entries == NULL)) return -1;
    owner = cg_character_pool_get(context->actors->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    /* Native -1 is consumed as a nonzero handler result by the suit caller. */
    if (skill_slot < 0 || level < 0 ||
        (size_t)skill_slot >= owner->skill_count || owner->skills == NULL || owner->skill_techs == NULL ||
        owner->skill_tech_counts == NULL || (size_t)level >= owner->skill_tech_counts[skill_slot] ||
        (size_t)level >= owner->tech_limit) return 1;
    index = cg_tech_find_index(context->techs,
        owner->skill_techs[(size_t)skill_slot * owner->tech_limit + (size_t)level]);
    if (index < 0) return 1;
    index = cg_skill_find_index(context->skills, owner->skills[skill_slot].id);
    if (index < 0) return 1;
    if (owner->work_698 == 0) return 0;
    if (context->work_result == NULL) return -1;
    type = (int32_t)((uint32_t)context->skills->entries[index].fields[10] + 1u);
    if (context->work_result(context->work_result_context, character, 0, type, "0|0|0|0|0|0|100") != 1) return -1;
    return 0;
}

cg_battle_skill_command_handler cg_battle_submit_skill_handler(void *opaque, int tech_index)
{
    const cg_battle_submit_context *context = opaque;
    int action;

    if (context == NULL || context->techs == NULL || context->techs->entries == NULL ||
        tech_index < 0 || (size_t)tech_index >= context->techs->count) return NULL;
    if (strcmp((const char *)context->techs->entries[tech_index].text[1], "TECH_RiderPet") == 0) {
        return submit_rider_pet_command;
    }
    if (strcmp((const char *)context->techs->entries[tech_index].text[1], "TECH_Rider") == 0) {
        return submit_rider_command;
    }
    if (strcmp((const char *)context->techs->entries[tech_index].text[1], "TECH_Metamorphosis") == 0) {
        return submit_metamorphosis_command;
    }
    return skill_command_action(&context->techs->entries[tech_index], &action) ? submit_skill_command : NULL;
}

int cg_battle_submit_execute_skill(void *opaque, cg_character_runtime *owner,
                                    int skill_slot, int tech_slot, int target,
                                    const cg_tech_record *tech, const char *argument)
{
    const cg_battle_submit_context *context = opaque;
    cg_battle_skill_command_handler handler;
    size_t index;

    (void)argument;
    if (context == NULL || context->actors == NULL || context->techs == NULL || owner == NULL ||
        tech == NULL || context->techs->count > INT_MAX ||
        (context->techs->count != 0 && context->techs->entries == NULL) ||
        cg_character_pool_get(context->actors->characters, owner->number) != owner) return -1;
    for (index = 0; index < context->techs->count; ++index) {
        if (&context->techs->entries[index] == tech) break;
    }
    if (index == context->techs->count) return -1;
    handler = cg_battle_submit_skill_handler(opaque, (int)index);
    return handler == NULL ? 0 : handler(opaque, owner->number, skill_slot, tech_slot,
                                          target, (int)index, 0);
}

int cg_battle_submit_bind_skill_execution(cg_character_skill_execution_context *execution,
                                            cg_battle_submit_context *submit)
{
    if (execution == NULL || submit == NULL || submit->actors == NULL || submit->techs == NULL ||
        submit->skills == NULL || execution->techs != submit->techs || execution->skills != submit->skills ||
        (execution->invoke != NULL && execution->invoke != cg_battle_submit_execute_skill) ||
        (execution->context != NULL && execution->context != submit)) return 0;
    execution->invoke = cg_battle_submit_execute_skill;
    execution->context = submit;
    return 1;
}

static int32_t increment(int32_t value)
{
    return value == INT32_MAX ? INT32_MIN : value + 1;
}

int cg_battle_submit_simple(int number, const char *command, const cg_battle_submit_context *context)
{
    cg_character_runtime *owner;
    cg_battle_character_view view;
    cg_battle_character_view mount;
    cg_battle_actor_state actor;
    unsigned first = UINT32_MAX;
    unsigned second = UINT32_MAX;
    int current;
    int action;
    int target = -1;
    int tech = -1;
    int parsed;

    if (context == NULL || context->actors == NULL || context->characters == NULL || command == NULL ||
        context->maximum_items < 0) return -1;
    owner = cg_character_pool_get(context->actors->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    if (strncmp(command, "Q|", 2) == 0) {
        parsed = sscanf(command + 2, "%X", &first);
        if (parsed == 1 && (((int32_t)first > 7 && (int32_t)first < context->maximum_items &&
            (int32_t)first < owner->state.integers[32]) || first == 0xffu)) {
            action = 3;
            target = (int32_t)first;
        } else action = 0;
    } else if (strncmp(command, "M|", 2) == 0) {
        parsed = sscanf(command + 2, "%X", &first);
        if (parsed != 1) first = UINT32_MAX;
        action = first < 5u || first == 0xffu ? 7 : 0;
        target = (int32_t)first;
    } else if (strncmp(command, "I|", 2) == 0) {
        parsed = sscanf(command + 2, "%X|%X", &first, &second);
        if (parsed != 2 || second > 42u) second = UINT32_MAX;
        target = (int32_t)second;
        action = (int32_t)first < 8 || context->maximum_items < (int32_t)first ? 0 : 9;
        if (action == 9) tech = (int32_t)first;
    } else if (strncmp(command, "R|", 2) == 0) {
        parsed = sscanf(command + 2, "%X", &first);
        action = parsed == 1 && first != UINT32_MAX ? 3000 : 0;
        if (action == 3000) target = (int32_t)first;
    } else {
        if (command[0] != 'P' && command[0] != 'N' && command[0] != 'G' && command[0] != 'E') return -2;
        if (command[0] == 'N' && owner->work_848 == 1) {
            owner->work_698 = 3;
            return 1;
        }
        current = number;
        if (cg_battle_character_read(context->characters, number, &view) != 1) return 0;
        if (cg_battle_character_read(context->characters, view.mount, &mount) == 1) current = view.mount;
        if (cg_battle_actor_read(context->actors, current, &actor) != 1) return 0;
        if (command[0] == 'P') action = actor.action[0] == 2 ? 0 : 2;
        else if (command[0] == 'G') action = 1;
        else action = command[0] == 'E' ? 6 : 0;
        number = current;
    }
    return cg_battle_submit(number, action, target, tech, context);
}

int cg_battle_submit_attack(int number, const char *command, const cg_battle_submit_attack_context *context)
{
    cg_battle_character_view view;
    cg_battle_character_view mount;
    cg_character_runtime *owner;
    unsigned target = UINT32_MAX;
    int reachable;
    int status;

    if (context == NULL || context->submit == NULL || context->submit->actors == NULL ||
        context->targets == NULL || context->targets->characters == NULL || context->replacement == NULL ||
        context->targets->characters != context->submit->characters ||
        context->targets->actors != context->submit->actors || context->targets->roster != context->submit->roster ||
        command == NULL) return -1;
    if (strncmp(command, "H|", 2) != 0) return 0;
    owner = cg_character_pool_get(context->submit->actors->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1 ||
        cg_battle_character_read(context->targets->characters, number, &view) != 1) return 0;
    if (sscanf(command + 2, "%X", &target) != 1 || target > 19u) target = UINT32_MAX;
    if (cg_battle_character_read(context->targets->characters, view.mount, &mount) == 1) number = view.mount;
    reachable = cg_battle_target_reachable(context->targets, number, (int32_t)target);
    if (reachable < 0) return -1;
    if (reachable == 0) return cg_battle_submit(number, 0, (int32_t)target, -1, context->submit);
    status = context->replacement(context->context, number, 7300, (int32_t)target);
    if (status < 0) return -1;
    if (status != 0) return 1;
    return cg_battle_submit(number, 4, (int32_t)target, -1, context->submit);
}

int cg_battle_submit_bind_attack_suits(cg_battle_submit_attack_context *attack,
                                          cg_battle_skill_suit_command_context *suits)
{
    if (attack == NULL || attack->submit == NULL || suits == NULL || suits->skills == NULL ||
        suits->skills->actors != attack->submit->actors || suits->skills->techs != attack->submit->techs ||
        suits->skills->skills != attack->submit->skills || suits->handler == NULL ||
        (attack->context != NULL && attack->context != suits)) return 0;
    attack->replacement = cg_battle_skill_suit_command;
    attack->context = suits;
    return 1;
}

static const cg_battle_entry *entry(const cg_battle_submit_context *context, int number, int side)
{
    int slot;

    if (side < 0 || side > 1) return NULL;
    slot = cg_battle_roster_slot(context->roster, number, context->characters);
    return slot >= 0 && slot < 10 ? &context->roster->entries[side][slot] : NULL;
}

static int weapon_type(const cg_battle_submit_context *context, int number)
{
    const cg_character_inventory_entry *item;
    int types[2] = {-1, -1};
    int i;

    for (i = 0; i < 2; ++i) {
        item = cg_character_pool_inventory_item(context->actors->characters, number, 0, 2 + i);
        if (item != NULL && item->runtime_enabled == 1) types[i] = item->item.fields[3];
    }
    if ((uint32_t)types[0] < 7u) return types[0];
    if ((uint32_t)types[1] < 7u) return types[1];
    if ((context->type_mask(context->context, types[0]) & 0xffu) != 0) return types[0];
    if ((context->type_mask(context->context, types[1]) & 0xffu) != 0) return types[1];
    return -1;
}

int cg_battle_submit_player_skill(void *opaque, int character, const char *command)
{
    const cg_battle_submit_skill_input_context *access = opaque;
    const cg_battle_submit_context *submit;
    const cg_character_skill_execution_context *execution;
    const cg_skill_record *skill = NULL;
    const cg_tech_record *tech = NULL;
    cg_character_runtime *owner;
    unsigned slot = UINT32_MAX;
    unsigned grade = UINT32_MAX;
    unsigned target = UINT32_MAX;
    uint32_t weapons;
    uint32_t flags;
    int category = -1;
    int allowed;
    int target_allowed = 1;
    int status = 0;
    int index;
    int weapon;
    int32_t level;

    if (access == NULL || access->submit == NULL || access->execution == NULL || command == NULL) return -1;
    if (strncmp(command, "S|", 2) != 0) return -2;
    submit = access->submit;
    execution = access->execution;
    if (submit->actors == NULL || submit->skills == NULL || submit->techs == NULL || submit->type_mask == NULL ||
        execution->skills != submit->skills || execution->techs != submit->techs ||
        (submit->skills->count != 0 && submit->skills->entries == NULL) ||
        (submit->techs->count != 0 && submit->techs->entries == NULL)) return -1;
    owner = cg_character_pool_get(submit->actors->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    if (sscanf(command + 2, "%X|%X|%X", &slot, &grade, &target) != 3 || target > 42u) target = UINT32_MAX;
    if (slot < owner->skill_count && owner->skills != NULL) {
        index = cg_skill_find_index(submit->skills, owner->skills[slot].id);
        if (index >= 0) {
            skill = &submit->skills->entries[index];
            category = skill->fields[2];
        }
    }
    allowed = category == 1 || category == 3 || category == 4;
    weapon = weapon_type(submit, character);
    if (weapon < 0) weapon = 7;
    weapons = skill == NULL ? 0 : (uint32_t)skill->fields[7];
    status = weapons == 0 || (weapons & (UINT32_C(1) << ((uint32_t)weapon & 31u))) != 0 ||
        (weapons & submit->type_mask(submit->context, weapon)) != 0;
    if (category != 4) {
        if (slot < owner->skill_count && owner->skill_techs != NULL && owner->skill_tech_counts != NULL &&
            grade < owner->skill_tech_counts[slot] && grade < owner->tech_limit) {
            index = cg_tech_find_index(submit->techs,
                owner->skill_techs[(size_t)slot * owner->tech_limit + grade]);
            if (index >= 0) tech = &submit->techs->entries[index];
        }
        level = owner->state.integers[8];
        if (owner->level_limit < level) level = owner->level_limit;
        status = tech != NULL && (int32_t)(((uint32_t)tech->fields[3] - 1u) * 10u) <= level;
    }
    flags = tech == NULL ? UINT32_MAX : (uint32_t)tech->fields[5];
    if ((flags & UINT32_C(0x40)) != 0) target_allowed = target < 20u;
    else if ((flags & UINT32_C(0x80)) != 0) target_allowed = target - 20u < 20u;
    else if ((flags & UINT32_C(0x100)) != 0) target_allowed = target - 40u < 2u;
    else if ((flags & UINT32_C(0x200)) != 0) target_allowed = target == 42u;
    if (target_allowed && allowed && status == 1) {
        status = cg_character_pool_execute_skill(submit->actors->characters, character,
            (int32_t)slot, (int32_t)grade, (int32_t)target, command, execution);
        if (status < 0) return -1;
    }
    if (target_allowed && status != 0) return 1;
    return cg_battle_submit(character, 0, (int32_t)target, -1, submit);
}

static int pet_skill_pass(int character, int target, int both,
                            const cg_battle_submit_context *submit)
{
    cg_battle_actor_state state;
    cg_battle_character_view view;
    cg_battle_character_view rider;
    int valid_rider;

    if (cg_battle_actor_read(submit->actors, character, &state) != 1 ||
        cg_battle_character_read(submit->characters, character, &view) != 1) return -1;
    valid_rider = cg_battle_character_read(submit->characters, view.rider, &rider) == 1;
    if (state.action[0] == -1) {
        state.action[0] = 0;
        state.target[0] = target;
        state.tech[0] = -1;
        if (!valid_rider) state.state = 3;
    } else {
        state.action[1] = 0;
        state.target[1] = target;
        state.tech[1] = -1;
        state.state = 3;
    }
    if (both && valid_rider) {
        state.action[1] = 0;
        state.target[1] = target;
        state.tech[1] = -1;
        state.state = 3;
    }
    return cg_battle_actor_write(submit->actors, character, &state) == 1 ? 1 : -1;
}

int cg_battle_submit_pet_skill(void *opaque, int character, const char *command)
{
    const cg_battle_submit_skill_input_context *access = opaque;
    const cg_battle_submit_context *submit;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_skill_command_handler handler;
    unsigned slot = UINT32_MAX;
    unsigned target = UINT32_MAX;
    uint32_t flags;
    int32_t cost;
    int index;
    int parsed;
    int allowed;
    int status;

    if (access == NULL || access->submit == NULL || command == NULL) return -1;
    if (strncmp(command, "W|", 2) != 0) return -2;
    submit = access->submit;
    if (submit->actors == NULL || submit->characters == NULL || submit->techs == NULL || access->skills == NULL ||
        access->skills->actors != submit->actors || access->skills->techs != submit->techs ||
        access->skills->skills != submit->skills ||
        (submit->techs->count != 0 && submit->techs->entries == NULL)) return -1;
    owner = cg_character_pool_get(submit->actors->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    parsed = sscanf(command + 2, "%X|%X", &slot, &target);
    pet = cg_character_pool_pet(submit->actors->characters, character, 0, owner->state.integers[64]);
    if (pet == NULL || pet->pet.fields[0] == 0) return 0;
    if (parsed != 2 || target == UINT32_MAX || target == 0xffu) {
        if (parsed != 2) target = UINT32_MAX;
        return pet_skill_pass(pet->number, (int32_t)target, 1, submit);
    }
    if (slot >= 10u || pet->pet.skills[slot] == -1) {
        return pet_skill_pass(pet->number, (int32_t)target, 0, submit);
    }
    index = cg_tech_find_index(submit->techs, pet->pet.skills[slot]);
    if (!cg_battle_skill_fp_cost(pet->number, access->skills, &cost)) return -1;
    flags = index < 0 ? UINT32_MAX : (uint32_t)submit->techs->entries[index].fields[5];
    allowed = pet->pet.fields[10] >= cost;
    if ((flags & UINT32_C(0x40)) != 0) allowed = allowed && target < 20u;
    else if ((flags & UINT32_C(0x80)) != 0) allowed = allowed && target - 20u < 20u;
    else if ((flags & UINT32_C(0x100)) != 0) allowed = allowed && target - 40u < 2u;
    else if ((flags & UINT32_C(0x200)) != 0) allowed = allowed && target == 42u;
    if (allowed) {
        handler = cg_battle_submit_skill_handler((void *)submit, index);
        if (handler != NULL) {
            status = handler((void *)submit, pet->number, (int32_t)slot, 0, (int32_t)target, index, 0);
            if (status < 0) return -1;
            if (status != 0) return 1;
        }
    }
    return pet_skill_pass(pet->number, (int32_t)target, 0, submit);
}

int cg_battle_submit_skill_input(void *context, int character, const char *command)
{
    if (command == NULL) return -1;
    if (strncmp(command, "W|", 2) == 0) return cg_battle_submit_pet_skill(context, character, command);
    return cg_battle_submit_player_skill(context, character, command);
}

static void reserve_pet_pass_count(cg_character_pool *pool, const cg_character_runtime *owner)
{
    cg_character_pet_slot *pet;
    int i;

    for (i = 0; i < 5; ++i) {
        pet = cg_character_pool_pet(pool, owner->number, 0, i);
        if (pet != NULL && ((uint32_t)pet->pet.fields[70] & 15u) == 1u) {
            pet->work_734 = increment(pet->work_734);
        }
    }
}

int cg_battle_submit(int number, int action, int target, int tech,
                        const cg_battle_submit_context *context)
{
    cg_battle_character_view view;
    cg_battle_character_view mount;
    cg_battle_actor_state state;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    const cg_character_inventory_entry *item;
    const cg_battle_entry *current;
    const cg_tech_record *definition = NULL;
    cg_battle_effects effects;
    cg_battle_effects *active = NULL;
    int number_used = number;
    int duplicate = 0;
    int cheat = 0;
    int owner_number = -1;
    int index;
    int skill;
    int weapon;
    int secondary;
    int can_pass;
    int rider_present;
    int valid_rider;
    int64_t physical;
    uint32_t mask;

    if (context == NULL || context->actors == NULL || context->characters == NULL ||
        context->roster == NULL || context->techs == NULL || context->skills == NULL ||
        context->maximum_items < 0 || context->type_mask == NULL || context->item_category == NULL ||
        (context->disable_on_cheat && context->disable == NULL) ||
        (context->techs->count != 0 && context->techs->entries == NULL) ||
        (context->skills->count != 0 && context->skills->entries == NULL)) return -1;
    if (cg_battle_character_read(context->characters, number, &view) != 1) return 0;
    if (view.kind == 1 && cg_battle_character_read(context->characters, view.mount, &mount) == 1) {
        number_used = view.mount;
        view = mount;
    }
    if (cg_battle_actor_read(context->actors, number_used, &state) != 1) return -1;
    owner = cg_character_pool_get(context->actors->characters, number_used);
    pet = cg_character_pool_pet_by_number(context->actors->characters, number_used);
    if (view.kind == 1 && owner == NULL) return -1;
    if (view.kind == 3 && pet == NULL) return -1;
    rider_present = pet != NULL && pet->work_858 != 0;
    if (number_used == number) {
        if (view.kind == 1) duplicate = (uint32_t)owner->state.integers[64] < 5u && state.action[0] != -1;
        else if (view.kind == 3) duplicate = !rider_present && state.action[0] != -1;
    }
    if (view.kind == 1) owner_number = number_used;
    else if (view.kind == 3) owner_number = pet->owner_number;
    current = entry(context, number_used, state.side);
    if (duplicate || (current != NULL && current->fields[48] > 0)) {
        action = current != NULL && current->fields[48] > 0 ? 2504 : 0;
        target = -1;
        tech = -1;
        cheat = duplicate;
    }
    else if (action == 9) {
        if (view.kind == 1 && (state.invocation_flags & 2u) == 0) {
            physical = (int64_t)tech + (int64_t)owner->inventory_page * 20;
            if (physical < 8 || physical >= context->maximum_items) cheat = 1;
            else {
                item = cg_character_pool_inventory_item(context->actors->characters, number_used, 0, (int)physical);
                if (item != NULL &&
                    (!cg_battle_command_target_allowed(target, (uint32_t)item->item.fields[8]) ||
                     (item->item.fields[3] >= 23 &&
                      (uint32_t)context->item_category(context->context, item->item.fields[3]) >= 8u &&
                      item->item.fields[7] == 0))) cheat = 1;
            }
            if (cheat) {
                action = 0;
                target = -1;
                tech = -1;
            }
        }
    }
    else if (action != 4 && action != 1 && tech != 7400 && tech != 7300) {
        index = cg_tech_find_index(context->techs, tech);
        if (index >= 0) {
            definition = context->techs->entries + index;
            if ((view.kind == 1 || view.kind == 3) && (state.invocation_flags & 2u) == 0 &&
                !cg_battle_command_target_allowed(target, (uint32_t)definition->fields[5])) cheat = 1;
            if (!cheat && view.kind == 1 && (state.invocation_flags & 1u) == 0) {
                skill = cg_skill_find_index(context->skills, definition->fields[2]);
                if (skill >= 0) {
                    mask = (uint32_t)context->skills->entries[skill].fields[7];
                    if (mask != 0) {
                        weapon = weapon_type(context, number_used);
                        if (weapon < 0) weapon = 7;
                        if ((mask & (UINT32_C(1) << ((uint32_t)weapon & 31u))) == 0 &&
                            (mask & context->type_mask(context->context, weapon)) == 0) {
                            cheat = 1;
                        }
                    }
                }
            }
            if (cheat) {
                action = 0;
                target = -1;
                tech = -1;
            }
        }
    }
    if (cheat && context->disable_on_cheat && owner_number >= 0) {
        context->disable(context->disable_context != NULL ? context->disable_context : context->context, owner_number);
    }
    secondary = state.action[0] != -1;
    state.action[secondary] = action;
    state.target[secondary] = target;
    state.tech[secondary] = tech;
    if (secondary) state.state = 3;
    if (view.kind == 1 || view.kind == 3) {
        cg_battle_entry **cached = view.kind == 1 ? &owner->work_820 : &pet->work_820;
        int slot;

        if (*cached != NULL && state.battle >= 0 && state.side >= 0 && state.side < 2) {
            for (slot = 0; slot < 11; ++slot) {
                if (*cached != &context->roster->entries[state.side][slot]) continue;
                cg_battle_entry_effects(*cached, &effects);
                active = &effects;
                break;
            }
            if (active == NULL) *cached = NULL;
        }
    }
    else if (current != NULL) {
        cg_battle_entry_effects(current, &effects);
        active = &effects;
    }
    else if (state.side >= 0 && state.side < 2 &&
             cg_battle_roster_slot(context->roster, number_used, context->characters) == 50 + state.side) {
        cg_battle_entry_effects(&context->roster->entries[state.side][10], &effects);
        active = &effects;
    }
    can_pass = (uint32_t)state.action[0] < 4u;
    valid_rider = view.kind != 1 && cg_battle_character_read(context->characters, view.rider, &mount) == 1;
    if ((view.kind == 1 && owner->state.integers[64] == -1) || valid_rider) {
        can_pass = can_pass && (uint32_t)state.action[1] < 4u;
    }
    if (can_pass) {
        if (cg_battle_effects_can_act(active) && (view.kind != 1 || active != NULL)) {
            state.pass_count = increment(state.pass_count);
        }
    }
    else state.flags |= UINT32_C(0x20000);
    if (view.kind == 1) {
        if (owner->state.integers[64] != -1) state.state = 3;
    }
    else {
        if (!valid_rider) state.state = 3;
        if (state.state == 3) state.command_count = increment(state.command_count);
    }
    if (view.kind != 1 && definition != NULL && definition->fields[8] > 0) state.pass_count = 0;
    if (cg_battle_actor_write(context->actors, number_used, &state) != 1) return -1;
    if (view.kind == 1) {
        reserve_pet_pass_count(context->actors->characters, owner);
        if (definition != NULL && definition->fields[8] > 0) owner->work_734 = 0;
    }
    return 1;
}
