#include "battle_actor.h"

#include <stdio.h>
#include <string.h>

typedef struct {
    int32_t *state;
    int32_t *battle;
    int32_t *side;
    int32_t *action[2];
    int32_t *target[2];
    int32_t *tech[2];
    uint32_t *flags;
    int32_t *pass_count;
    int32_t *overkill;
    int32_t *defeat_count;
    int32_t *death_count;
    int32_t *experience_credit;
    int32_t *pending_status;
    int32_t *pending_status_rate;
    int32_t *last_target;
    uint32_t *invocation_flags;
    int32_t *command_count;
    int32_t *fp_cost_cache;
} actor_fields;

int cg_battle_actor_return_reset(cg_character_pool *pool, int number)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);

    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    owner->work_7ec = 0;
    owner->work_7f8 = 0;
    owner->work_698 = 0;
    owner->work_69c = -1;
    return 1;
}

int cg_battle_actor_return_pet_states(cg_character_pool *pool, int number)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_pet_slot *pet;
    int selected = -1;
    int slot;

    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    for (slot = 0; slot < 5; ++slot) {
        pet = cg_character_pool_pet(pool, number, 0, slot);
        if (pet == NULL) continue;
        pet->work_69c = -1;
        if (((uint32_t)pet->pet.fields[70] & UINT32_C(0x10)) != 0) {
            selected = slot;
            break;
        }
    }
    if (selected >= 0 && owner->display_pet != selected) {
        if (owner->display_pet == -1) {
            owner->pet_frame = -1;
            owner->pet_direction = owner->state.integers[7];
        }
        owner->display_pet = selected;
    } else if (selected < 0) owner->display_pet = -1;
    return 1;
}

static int fields(cg_character_pool *pool, int number, actor_fields *out)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_pet_slot *pet;

    if (owner != NULL) {
        out->state = &owner->work_698;
        out->battle = &owner->work_69c;
        out->side = &owner->work_6a0;
        out->action[0] = &owner->work_6a4;
        out->target[0] = &owner->work_6a8;
        out->tech[0] = &owner->work_6ac;
        out->action[1] = &owner->work_6b0;
        out->target[1] = &owner->work_6b4;
        out->tech[1] = &owner->work_6b8;
        out->flags = &owner->work_6bc;
        out->pass_count = &owner->work_734;
        out->overkill = &owner->work_760;
        out->defeat_count = &owner->state.integers[36];
        out->death_count = &owner->state.integers[34];
        out->experience_credit = &owner->work_778;
        out->pending_status = &owner->work_808;
        out->pending_status_rate = &owner->work_80c;
        out->last_target = &owner->work_810;
        out->invocation_flags = &owner->work_aa4;
        out->command_count = &owner->work_848;
        out->fp_cost_cache = &owner->work_818;
        return 1;
    }
    pet = cg_character_pool_pet_by_number(pool, number);
    if (pet == NULL) return 0;
    out->state = &pet->work_698;
    out->battle = &pet->work_69c;
    out->side = &pet->work_6a0;
    out->action[0] = &pet->work_6a4;
    out->target[0] = &pet->work_6a8;
    out->tech[0] = &pet->work_6ac;
    out->action[1] = &pet->work_6b0;
    out->target[1] = &pet->work_6b4;
    out->tech[1] = &pet->work_6b8;
    out->flags = &pet->work_6bc;
    out->pass_count = &pet->work_734;
    out->overkill = &pet->work_760;
    out->defeat_count = &pet->pet.fields[36];
    out->death_count = &pet->pet.fields[34];
    out->experience_credit = &pet->work_778;
    out->pending_status = &pet->work_808;
    out->pending_status_rate = &pet->work_80c;
    out->last_target = &pet->work_810;
    out->invocation_flags = &pet->work_aa4;
    out->command_count = &pet->work_848;
    out->fp_cost_cache = &pet->work_818;
    return 1;
}

int cg_battle_actor_read(const cg_battle_actor_access *access, int number, cg_battle_actor_state *out)
{
    actor_fields reference;
    cg_battle_actor_state pending;
    int i;

    if (access == NULL || out == NULL || number < 0) return 0;
    if (!fields(access->characters, number, &reference)) {
        return access->read == NULL ? 0 : access->read(access->context, number, out);
    }
    pending.state = *reference.state;
    pending.battle = *reference.battle;
    pending.side = *reference.side;
    for (i = 0; i < 2; ++i) {
        pending.action[i] = *reference.action[i];
        pending.target[i] = *reference.target[i];
        pending.tech[i] = *reference.tech[i];
    }
    pending.flags = *reference.flags;
    pending.pass_count = *reference.pass_count;
    pending.overkill = *reference.overkill;
    pending.defeat_count = *reference.defeat_count;
    pending.death_count = *reference.death_count;
    pending.experience_credit = *reference.experience_credit;
    pending.pending_status = *reference.pending_status;
    pending.pending_status_rate = *reference.pending_status_rate;
    pending.last_target = *reference.last_target;
    pending.invocation_flags = *reference.invocation_flags;
    pending.command_count = *reference.command_count;
    pending.fp_cost_cache = *reference.fp_cost_cache;
    *out = pending;
    return 1;
}

int cg_battle_actor_write(const cg_battle_actor_access *access, int number, const cg_battle_actor_state *state)
{
    actor_fields reference;
    int i;

    if (access == NULL || state == NULL || number < 0) return 0;
    if (!fields(access->characters, number, &reference)) {
        return access->write == NULL ? 0 : access->write(access->context, number, state);
    }
    *reference.state = state->state;
    *reference.battle = state->battle;
    *reference.side = state->side;
    for (i = 0; i < 2; ++i) {
        *reference.action[i] = state->action[i];
        *reference.target[i] = state->target[i];
        *reference.tech[i] = state->tech[i];
    }
    *reference.flags = state->flags;
    *reference.pass_count = state->pass_count;
    *reference.overkill = state->overkill;
    *reference.defeat_count = state->defeat_count;
    *reference.death_count = state->death_count;
    *reference.experience_credit = state->experience_credit;
    *reference.pending_status = state->pending_status;
    *reference.pending_status_rate = state->pending_status_rate;
    *reference.last_target = state->last_target;
    *reference.invocation_flags = state->invocation_flags;
    *reference.command_count = state->command_count;
    *reference.fp_cost_cache = state->fp_cost_cache;
    return 1;
}

int cg_battle_actor_action_speed(const cg_battle_actor_access *access, int number, int secondary, int mode,
                                    const cg_battle_effects *effects,
                                    const cg_battle_actor_speed_context *context, int32_t *speed)
{
    cg_character_runtime *owner;
    const cg_character_pet_slot *pet;
    cg_battle_actor_state state;
    cg_battle_speed_actor actor = {0};
    cg_character_skill_option_context options = {0};
    int index;
    int base = 0;
    int selected;

    if (access == NULL || context == NULL || speed == NULL || secondary < 0 || secondary > 1 ||
        context->techs == NULL || (context->techs->count != 0 && context->techs->entries == NULL) ||
        cg_battle_actor_read(access, number, &state) != 1) return 0;
    owner = cg_character_pool_get(access->characters, number);
    pet = cg_character_pool_get_pet(access->characters, number);
    if (owner != NULL && owner->state.integers[0] == 1) {
        if (!owner->status_valid) return 0;
        actor.agility = owner->status.values[4];
        actor.luck = owner->status.luck;
        actor.hp = owner->state.integers[9];
        actor.fp = owner->state.integers[10];
        actor.maximum_hp = owner->status.values[0];
        actor.maximum_fp = owner->status.values[1];
        if (owner->active_suit_count > 16) return 0;
        options.suits = context->suits;
        options.active = owner->active_suits;
        options.count = owner->active_suit_count;
        options.random = context->random;
        options.context = context->random_context;
    }
    else if (pet != NULL && pet->pet.fields[0] == 3) {
        if (!pet->status_valid) return 0;
        actor.agility = pet->status.values[4];
        actor.luck = pet->status.luck;
        actor.hp = pet->pet.fields[9];
        actor.fp = pet->pet.fields[10];
        actor.maximum_hp = pet->status.values[0];
        actor.maximum_fp = pet->status.values[1];
        owner = NULL;
    }
    else return context->other == NULL ? 0 :
                    context->other(context->context, number, secondary, mode, effects, speed);
    actor.action[0] = state.action[0];
    actor.action[1] = state.action[1];
    actor.effects = effects;
    if (state.action[0] != 9 && state.action[0] != 6 && state.action[0] != 3 && state.action[0] != 4) {
        index = cg_tech_find_index(context->techs, state.tech[secondary]);
        if (index >= 0) {
            const cg_tech_record *tech = context->techs->entries + index;
            const char *marker;

            if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return 0;
            marker = strstr((const char *)tech->text[2], "AS:");
            if (marker != NULL) {
                if (sscanf(marker + 3, "%d", &base) != 1) return 0;
                actor.tech_speed[secondary] = base;
                if (owner != NULL) {
                    if (!cg_character_skill_option_value(&owner->state, tech, "AS:", base, &options,
                                                            &actor.tech_speed[secondary], &selected)) return 0;
                    if (selected >= 0) owner->work_a94 = selected;
                }
            }
        }
    }
    return cg_battle_action_speed(&actor, secondary, mode, context->threshold, context->excess_rate,
                                    context->random, context->random_context, speed);
}

int cg_battle_actor_guard_rate(const cg_battle_actor_access *access, int number,
                                const cg_battle_actor_speed_context *context, int32_t *rate)
{
    cg_battle_actor_state state;
    cg_character_runtime *owner;
    cg_character_skill_option_context options = {0};
    const cg_tech_record *tech;
    const char *marker;
    const char *keys[2] = {"RS:", "RE:"};
    int32_t value = 0;
    int32_t result = 0;
    int selected;
    int index;
    int i;

    if (access == NULL || context == NULL || rate == NULL || context->techs == NULL ||
        (context->techs->count != 0 && context->techs->entries == NULL) ||
        cg_battle_actor_read(access, number, &state) != 1) return 0;
    if (state.action[0] == 9 || state.tech[0] < 0) {
        *rate = -1;
        return 1;
    }
    index = cg_tech_find_index(context->techs, state.tech[0]);
    if (index < 0) {
        *rate = 0;
        return 1;
    }
    tech = context->techs->entries + index;
    if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return 0;
    owner = cg_character_pool_get(access->characters, number);
    if (owner != NULL && owner->state.integers[0] == 1) {
        if (owner->active_suit_count > 16) return 0;
        options.suits = context->suits;
        options.active = owner->active_suits;
        options.count = owner->active_suit_count;
        options.random = context->random;
        options.context = context->random_context;
    }
    else owner = NULL;
    for (i = 0; i < 2; ++i) {
        marker = strstr((const char *)tech->text[2], keys[i]);
        if (marker == NULL) continue;
        /* Failed conversion retains the preceding option's value in the native resolver. */
        sscanf(marker + 3, "%d", &value);
        if (owner != NULL) {
            if (!cg_character_skill_option_value(&owner->state, tech, keys[i], value, &options,
                                                    &value, &selected)) return 0;
            if (selected >= 0) owner->work_a94 = selected;
        }
        if (i == 0) result = value;
        else {
            if (context->random == NULL) return 0;
            result = context->random(context->random_context, result, value);
        }
    }
    *rate = result;
    return 1;
}

int cg_battle_actor_enter(const cg_battle_actor_access *access, int number, int battle, int side)
{
    cg_battle_actor_state state;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    int i;

    if (battle < 0 || side < 0 || side > 1 || cg_battle_actor_read(access, number, &state) != 1) return 0;
    state.state = 1;
    state.battle = battle;
    state.side = side;
    state.flags = 0;
    state.fp_cost_cache = -1;
    for (i = 0; i < 2; ++i) {
        state.action[i] = -1;
        state.target[i] = -1;
        state.tech[i] = -1;
    }
    if (cg_battle_actor_write(access, number, &state) != 1) return 0;
    owner = cg_character_pool_get(access->characters, number);
    if (owner != NULL && owner->state.integers[0] == 1) {
        owner->other_flags &= ~UINT32_C(0x100);
        owner->work_70c = owner->work_710 = owner->work_714 = owner->work_718 = 0;
        owner->work_71c = owner->work_720 = 0;
        owner->state.data_flags &= ~UINT32_C(1);
    }
    else {
        pet = cg_character_pool_pet_by_number(access->characters, number);
        if (pet != NULL && pet->pet.fields[0] == 3) {
            pet->other_flags &= ~UINT32_C(0x100);
            pet->work_70c = pet->work_710 = pet->work_714 = pet->work_718 = 0;
            pet->work_71c = pet->work_720 = 0;
            pet->pet.data_flags &= ~UINT32_C(1);
        }
    }
    return 1;
}

int cg_battle_actor_duel_backup(cg_character_pool *pool, int number,
                                const cg_battle_duel_entry_context *context)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    int32_t previous;
    int active;
    int changed;
    int slot;

    if (pool == NULL || context == NULL) return -1;
    if (context->battle_type != 2) return 0;
    owner = cg_character_pool_get(pool, number);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    if (context->fever_updated == NULL || context->player_updated == NULL || context->pet_updated == NULL)
        return -1;
    owner->work_864 = owner->state.integers[9];
    owner->work_868 = owner->state.integers[10];
    owner->work_86c = owner->state.integers[38];
    previous = owner->fever_deadline;
    if (!cg_character_login_fever(&owner->state, context->current_time, context->maximum_fever_hours,
                                    0, &owner->fever_deadline, &active)) return -1;
    if (previous != 0 && owner->fever_deadline == 0)
        (void)context->fever_updated(context->context, number, 0);
    owner->work_874 = active;
    if (!cg_character_login_stop_fever(&owner->state, context->current_time, context->maximum_fever_hours,
                                        &owner->fever_deadline, &changed)) return -1;
    if (changed) (void)context->fever_updated(context->context, number, 0);
    owner->work_870 = owner->state.integers[257];
    owner->state.integers[257] = 0x2a30;
    (void)context->fever_updated(context->context, number, 0);
    owner->work_88c = owner->work_7d8;
    owner->work_890 = owner->work_7dc;
    owner->state.integers[9] = owner->status.values[0] < 0 ? 0 : owner->status.values[0];
    owner->status.values[1] /= 2;
    owner->state.integers[10] = owner->status.values[1] < 0 ? 0 : owner->status.values[1];
    (void)context->player_updated(context->context, number, UINT32_C(0x10));
    for (slot = 0; slot < 5; ++slot) {
        pet = cg_character_pool_pet(pool, number, 0, slot);
        if (pet == NULL || (pet->pet.data_flags & 1u) != 0) continue;
        owner->work_878[slot] = pet->pet.fields[70];
        if (((uint32_t)pet->pet.fields[70] & 15u) == 0) {
            pet->work_838 = 0;
            pet->work_83c = 0;
            pet->work_844 = 0;
        }
        else {
            pet->work_844 = 1;
            pet->work_838 = pet->pet.fields[9];
            pet->work_83c = pet->pet.fields[10];
            pet->work_840 = pet->pet.fields[38];
            pet->status.values[1] /= 2;
            pet->pet.fields[9] = pet->status.values[0];
            pet->pet.fields[10] = pet->status.values[1];
            (void)context->pet_updated(context->context, number, slot, UINT32_C(0x1000060));
        }
    }
    return 1;
}

int cg_battle_actor_bind_rider(cg_character_pool *pool, int pet_number, int rider_number)
{
    cg_character_pet_slot *pet = cg_character_pool_pet_by_number(pool, pet_number);
    cg_character_runtime *rider = cg_character_pool_get(pool, rider_number);

    if (pet == NULL || pet->pet.fields[0] != 3 || rider == NULL || rider->state.integers[0] != 1) return 0;
    pet->work_858 = 1;
    pet->work_85c = rider_number;
    return 1;
}

int cg_battle_actor_clear_commands(const cg_battle_actor_access *access, int number)
{
    cg_battle_actor_state state;
    int i;

    if (cg_battle_actor_read(access, number, &state) != 1) return 0;
    for (i = 0; i < 2; ++i) {
        state.action[i] = -1;
        state.target[i] = -1;
        state.tech[i] = -1;
    }
    state.fp_cost_cache = -1;
    return cg_battle_actor_write(access, number, &state);
}

int cg_battle_actor_death_prepare(cg_character_pool *pool, int number, int severe,
                                    cg_battle_death_pet_change *change)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;

    if (pool == NULL || change == NULL) return 0;
    change->owner = -1;
    change->previous_pet = -1;
    owner = cg_character_pool_get(pool, number);
    if (owner != NULL && owner->state.integers[0] == 1) {
        owner->state.integers[9] = 0;
        if (severe) {
            owner->work_6bc |= UINT32_C(1);
            owner->work_698 = 6;
        }
        return 1;
    }
    pet = cg_character_pool_pet_by_number(pool, number);
    if (pet == NULL || pet->pet.fields[0] != 3) return 0;
    if (severe) {
        owner = cg_character_pool_get(pool, pet->owner_number);
        if (owner == NULL || owner->state.integers[0] != 1) return 0;
        pet->work_6bc |= UINT32_C(1);
        pet->work_698 = 6;
        change->owner = owner->number;
        change->previous_pet = owner->state.integers[64];
        owner->state.integers[64] = -1;
        pet->pet.fields[70] = 0;
    }
    pet->pet.fields[9] = 0;
    return 1;
}

int cg_battle_actor_death_cleanup(cg_character_pool *pool, int number)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;

    if (pool == NULL) return 0;
    owner = cg_character_pool_get(pool, number);
    if (owner != NULL && owner->state.integers[0] == 1) {
        owner->state.data_flags |= UINT32_C(1);
        if (owner->work_7f4 != 0) {
            owner->work_7f4 = 0;
            owner->work_7f8 = 0;
        }
        owner->work_5390 = -1;
        owner->work_5398 = 0;
        return 1;
    }
    pet = cg_character_pool_pet_by_number(pool, number);
    if (pet == NULL || pet->pet.fields[0] != 3) return 0;
    pet->pet.data_flags |= UINT32_C(1);
    if (pet->work_7f4 != 0) {
        pet->work_7f4 = 0;
        pet->work_7f8 = 0;
    }
    return 1;
}

int cg_battle_actor_exit_resources(cg_character_pool *pool, int number, int battle_type,
                                    cg_battle_exit_resources *result)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    uint32_t difference;
    int32_t value;
    int32_t saved[2];
    int resource;

    if (pool == NULL || result == NULL) return -1;
    result->mount = -1;
    result->dismount = 0;
    owner = cg_character_pool_get(pool, number);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    if ((owner->state.data_flags & 1u) != 0 || owner->state.integers[9] < 1) {
        owner->state.data_flags &= ~UINT32_C(1);
        owner->state.integers[9] = 1;
    }
    if (owner->work_7f4 != 0) {
        owner->work_7f4 = 0;
        owner->work_7f8 = 0;
    }
    if (battle_type == 3 || owner->work_7d8 == -1) return 1;
    result->dismount = owner->work_7dc < 1;
    pet = cg_character_pool_pet(pool, number, 0, owner->work_7d8);
    if (pet == NULL) return 1;
    result->mount = pet->number;
    saved[0] = pet->work_860;
    saved[1] = pet->work_868;
    for (resource = 0; resource < 2; ++resource) {
        difference = (uint32_t)pet->pet.fields[9 + resource] - (uint32_t)saved[resource];
        value = difference <= INT32_MAX ? (int32_t)difference : -1 - (int32_t)(UINT32_MAX - difference);
        owner->state.integers[9 + resource] = value < 1 ? 1 : value;
        pet->pet.fields[9 + resource] = saved[resource] < 1 ? 1 : saved[resource];
    }
    return 1;
}

int cg_battle_actor_promote_secondary_mode(const cg_battle_actor_access *access, int number, int clear_target)
{
    cg_battle_actor_state state;
    cg_character_runtime *owner;

    if ((clear_target != 0 && clear_target != 1) ||
        cg_battle_actor_read(access, number, &state) != 1 || state.action[1] == -1) return 0;
    state.action[0] = state.action[1];
    state.target[0] = clear_target ? 0 : state.target[1];
    state.tech[0] = state.tech[1];
    state.action[1] = -1;
    state.target[1] = -1;
    state.tech[1] = -1;
    state.fp_cost_cache = -1;
    if (cg_battle_actor_write(access, number, &state) != 1) return 0;
    owner = cg_character_pool_get(access->characters, number);
    if (owner != NULL && owner->state.integers[0] == 1) {
        owner->work_a9c = owner->work_aa0;
        owner->work_aa0 = -1;
        owner->work_a94 = owner->work_a98;
        owner->work_a98 = -1;
    }
    return 1;
}

int cg_battle_actor_promote_secondary(const cg_battle_actor_access *access, int number)
{
    return cg_battle_actor_promote_secondary_mode(access, number, 0);
}
