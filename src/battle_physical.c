#include "battle_physical.h"
#include "battle_turn.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

static int valid(const cg_battle_physical_actor_context *context)
{
    return context != NULL && context->battle != NULL && context->targets != NULL &&
        context->skills != NULL && context->skills->actors != NULL && context->skills->techs != NULL &&
        context->targets->characters != NULL && context->targets->roster == &context->battle->roster &&
        context->targets->actors == context->skills->actors &&
        context->targets->characters->characters == context->skills->actors->characters &&
        context->ai != NULL && context->ai->battle == context->battle &&
        context->ai->characters == context->targets->characters && context->ai->actors == context->skills->actors;
}

int cg_battle_physical_riding_prepare(int position, const cg_battle_physical_actor_context *context,
                                          float *action_factor, cg_battle_riding_attack_preparation *result)
{
    cg_battle_actor_state actor;
    cg_battle_character_view view;
    cg_character_pet_slot *pet;
    cg_character_runtime *rider;
    const cg_tech_record *tech;
    uint32_t raw;
    int32_t value;
    volatile float factor;
    int number;
    int index;
    int skill;
    int minimum;
    int maximum;
    int first;
    int second;
    int status;
    int i;

    if (!valid(context) || context->skills->random == NULL || action_factor == NULL || result == NULL ||
        position < 0 || position >= 20 ||
        (context->skills->techs->count != 0 && context->skills->techs->entries == NULL)) return -1;
    memset(result, 0, sizeof(*result));
    result->pet = result->rider = -1;
    for (i = 0; i < 41; ++i) result->positions[i] = -1;
    number = cg_battle_roster_character(&context->battle->roster, position, context->targets->characters);
    pet = cg_character_pool_pet_by_number(context->skills->actors->characters, number);
    if (pet == NULL || pet->pet.fields[0] != 3 || pet->work_858 == 0) return 0;
    rider = cg_character_pool_get(context->skills->actors->characters, pet->work_85c);
    if (rider == NULL || rider->state.integers[0] != 1 ||
        cg_battle_actor_read(context->skills->actors, number, &actor) != 1) return 0;
    index = cg_tech_find_index(context->skills->techs, actor.tech[0]);
    if (index < 0) return 0;
    tech = &context->skills->techs->entries[index];
    skill = tech->fields[2];
    result->pet = number;
    result->rider = rider->number;
    result->positions[0] = actor.target[0];
    if (skill == 261) {
        status = cg_battle_target_magic(context->targets, position, actor.target[0], result->positions);
        if (status < 0) return -1;
        minimum = 1;
        maximum = 6;
    } else if (skill == 263) {
        if (!pet->status_valid) return -1;
        status = cg_battle_target_column(context->targets, position, result->positions);
        if (status == -2) return -1;
        if (status == -1) {
            result->positions[0] = cg_battle_target_retarget(context->targets, position, result->positions[0]);
            if (result->positions[0] == -2) return -1;
            status = cg_battle_target_column(context->targets, position, result->positions);
            if (status == -2) return -1;
            if (status == -1) return 0;
        }
        minimum = 5;
        maximum = 8;
    } else return 0;
    first = context->skills->random(context->skills->random_context, minimum, maximum);
    if (first < minimum || first > maximum) return -1;
    second = context->skills->random(context->skills->random_context, minimum, maximum);
    if (second < minimum || second > maximum) return -1;
    factor = (float)((double)(float)(first + second) * 0.05);
    *action_factor = factor;
    if (skill == 263) {
        raw = (uint32_t)pet->status.values[5] - 100u;
        value = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
        if (value < 0) value = 0;
        raw = (uint32_t)value * 4u + 20u;
        pet->status.values[2] = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
    }
    for (i = 0; i < 41 && result->positions[i] != -1; ++i) {
        ++result->count;
        number = cg_battle_roster_character(&context->battle->roster, result->positions[i], context->targets->characters);
        if (cg_battle_character_read(context->targets->characters, number, &view) == 1) ++result->valid_targets;
    }
    return result->valid_targets != 0;
}

int cg_battle_physical_riding_start(int position, int animation,
                                        const cg_battle_physical_actor_context *context,
                                        cg_battle_output *output, float *action_factor,
                                        cg_battle_riding_attack_preparation *result)
{
    cg_character_pet_slot *pet;
    cg_battle_actor_state actor;
    int32_t cost;
    int status;

    if (output == NULL) return -1;
    status = cg_battle_physical_riding_prepare(position, context, action_factor, result);
    if (status != 1) return status;
    pet = cg_character_pool_pet_by_number(context->skills->actors->characters, result->pet);
    if (pet == NULL || cg_battle_actor_read(context->skills->actors, result->pet, &actor) != 1 ||
        !cg_battle_skill_fp_cost(result->pet, context->skills, &cost) ||
        cg_battle_output_append(output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|",
            (unsigned)actor.tech[0], (unsigned)cost, (unsigned)animation, (unsigned)position) < 0) return -1;
    result->hp_before = pet->pet.fields[9];
    return 1;
}

int cg_battle_physical_riding_classify(int outcome, int defender_skill, int type_comparison,
                                          int32_t effect, int32_t damage,
                                          cg_battle_riding_hit_classification *result)
{
    uint32_t type;

    if (result == NULL || outcome < 0 || outcome > 4) return -1;
    memset(result, 0, sizeof(*result));
    result->display_damage = damage;
    if (outcome == 3) {
        result->flags = defender_skill == 9 ? UINT32_C(0x101) : UINT32_C(9);
        result->wake = result->aftermath = 1;
        return 1;
    }
    type = type_comparison > 0 ? UINT32_C(0x40000000) :
        type_comparison < 0 ? UINT32_C(0x80000000) : 0;
    if (effect == INT32_C(0x10000000) || effect == INT32_C(0x20000000)) {
        result->flags = type | UINT32_C(1) | (uint32_t)effect;
        result->display_damage = 0;
    } else if (effect == INT32_C(0x2000) || effect == -2) {
        result->flags = type | UINT32_C(0x2001);
        result->reflected = effect == INT32_C(0x2000);
    } else {
        result->flags = type | (outcome == 1 ? UINT32_C(3) : UINT32_C(1));
        if (effect != -1) result->flags |= (uint32_t)effect;
        result->critical_injury = outcome == 1;
        result->wake = effect != INT32_C(0x4000) && effect != INT32_C(0x8000);
        result->aftermath = result->wake;
    }
    return 1;
}

int cg_battle_physical_escape_rate(int position, const cg_battle_physical_actor_context *context, int32_t *rate)
{
    cg_battle_escape_opponent opponents[10] = {{0}};
    cg_battle_character_view view;
    cg_battle_actor_state state;
    cg_battle_actor_state opponent;
    cg_battle_physical_actor actor;
    cg_battle_enemy *enemy;
    int number;
    int slot;
    int i;
    int32_t enemy_base = 0;

    if (!valid(context) || rate == NULL || position < 0 || position >= 20) return -1;
    number = cg_battle_roster_character(&context->battle->roster, position, context->targets->characters);
    if (cg_battle_actor_read(context->skills->actors, number, &state) != 1 ||
        state.battle != context->battle->number || state.side < 0 || state.side > 1 ||
        cg_battle_character_read(context->targets->characters, number, &view) != 1) return -1;
    slot = cg_battle_roster_slot(&context->battle->roster, number, context->targets->characters);
    if (slot < 0 || slot >= 10) return -1;
    if (view.kind == 2) {
        enemy = cg_battle_enemy_get(context->enemies, number);
        if (enemy == NULL) return -1;
        enemy_base = enemy->work_844;
    } else {
        for (i = 0; i < 10; ++i) {
            if (cg_battle_character_read(context->targets->characters,
                    context->battle->roster.entries[1 - state.side][i].character, &view) != 1) continue;
            opponents[i].present = 1;
            opponents[i].level = view.level;
            if (cg_battle_actor_read(context->skills->actors,
                    context->battle->roster.entries[1 - state.side][i].character, &opponent) != 1) return -1;
            opponents[i].flags = opponent.flags;
            if ((opponent.flags & UINT32_C(0x40)) != 0) break;
        }
    }
    if (!cg_battle_physical_actor_read(number, context, &actor)) return -1;
    *rate = cg_battle_escape_rate(actor.actor.damage.kind, context->battle->roster.entries[state.side][slot].fields[2],
                                    actor.actor.level, actor.actor.luck, enemy_base, opponents);
    return 1;
}

int cg_battle_physical_escape_attempt(int position, const cg_battle_physical_actor_context *context,
                                        cg_battle_output *output, cg_battle_escape_attempt_result *result)
{
    cg_battle_entry *entry;
    cg_battle_actor_state state;
    uint32_t raw;
    int number;
    int slot;
    int side;

    if (!valid(context) || output == NULL || result == NULL || position < 0 || position >= 20) return -1;
    side = position >= 10;
    number = cg_battle_roster_character(&context->battle->roster, position, context->targets->characters);
    if (cg_battle_actor_read(context->skills->actors, number, &state) != 1 ||
        state.battle != context->battle->number || state.side != side ||
        (context->battle->type != 2 && (context->battle->side_flags[1 - side] & 1u) == 0 &&
            context->skills->random == NULL)) return -1;
    slot = cg_battle_roster_slot(&context->battle->roster, number, context->targets->characters);
    if (slot < 0 || slot >= 10) return -1;
    memset(result, 0, sizeof(*result));
    result->character = number;
    result->draw = -1;
    if (cg_battle_output_append(output, "ESC|e%X|", (unsigned)position) < 0) return -1;
    entry = &context->battle->roster.entries[side][slot];
    raw = (uint32_t)entry->fields[2] + 1u;
    entry->fields[2] = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
    result->attempts = entry->fields[2];
    if ((context->battle->side_flags[1 - side] & 1u) != 0) {
        result->forced = result->success = 1;
        return 1;
    }
    if (context->battle->type == 2) {
        result->success = 1;
        return 1;
    }
    if (cg_battle_physical_escape_rate(position, context, &result->rate) != 1) return -1;
    result->draw = context->skills->random(context->skills->random_context, 1, 99);
    if (result->draw < 1 || result->draw > 99) return -1;
    result->success = result->draw < result->rate;
    return 1;
}

int cg_battle_physical_escape_decide(int position, const cg_battle_escape_decision_context *context,
                                    cg_battle_escape_decision_result *result)
{
    cg_battle_character_view view;
    cg_battle_character_view rider;
    int number;
    int status;

    if (context == NULL || !valid(context->actors) || context->output == NULL || result == NULL ||
        position < 0 || position >= 20) return -1;
    number = cg_battle_roster_character(&context->actors->battle->roster, position,
                                        context->actors->targets->characters);
    if (cg_battle_character_read(context->actors->targets->characters, number, &view) != 1 ||
        (view.kind != 1 && view.kind != 2 && view.kind != 3)) return 0;
    if (view.kind == 1 && (context->items == NULL || context->skill_message == NULL ||
        context->items->characters != context->actors->skills->actors->characters)) return -1;
    memset(result, 0, sizeof(*result));
    result->item.slot = result->item.item = -1;
    result->skill.slot = result->skill.tech = -1;
    result->skill_draw = -1;
    result->character = number;
    status = cg_battle_physical_escape_attempt(position, context->actors, context->output, &result->attempt);
    if (status != 1) return status;
    result->code = result->attempt.success;
    if (view.kind == 2) {
        result->finished = 1;
        return 1;
    }
    if (view.kind == 3) {
        if (result->code != 0 && cg_battle_character_read(context->actors->targets->characters,
                view.rider, &rider) == 1 && rider.kind == 1) result->character = view.rider;
        else result->code = 0;
        result->finished = 1;
        return 1;
    }
    if (result->attempt.forced) {
        result->finished = 1;
        return 1;
    }
    status = cg_battle_equipment_use_escape_item(number, context->items, &result->item);
    if (status < 0) return -1;
    if (status == 1) {
        result->code = 3;
    } else if (!result->attempt.success) {
        status = cg_battle_skill_escape_rate(number, context->actors->skills, &result->skill);
        if (status < 0) return -1;
        if (status == 1) {
            if (context->skill_message(context->context, number, &result->skill) != 1) return -1;
            result->skill_draw = context->actors->skills->random(context->actors->skills->random_context, 0, 99);
            if (result->skill_draw < 0 || result->skill_draw > 99) return -1;
            if (result->skill_draw < result->skill.rate) result->code = 2;
        }
    }
    result->finished = 1;
    return 1;
}

int cg_battle_physical_escape_execute(int position, const cg_battle_escape_execution_context *context,
                                        cg_battle_escape_execution_result *result)
{
    const cg_battle_physical_actor_context *actors;
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_battle_character_view companion;
    cg_battle_character_view source;
    cg_battle_enemy *enemy;
    int number;
    int slot;
    int side;
    int status;
    int accepted;
    int pet_number;
    size_t skill;

    if (context == NULL || context->decision == NULL || !valid(context->decision->actors) ||
        context->exit == NULL || context->exit->death == NULL || context->message == NULL || result == NULL ||
        position < 0 || position >= 20) return -1;
    actors = context->decision->actors;
    characters = actors->skills->actors->characters;
    if (context->exit->death->battle != actors->battle ||
        context->exit->death->characters != actors->targets->characters ||
        context->exit->death->skills != actors->skills) return -1;
    number = cg_battle_roster_character(&actors->battle->roster, position, actors->targets->characters);
    owner = cg_character_pool_get(characters, number);
    if (cg_battle_character_read(actors->targets->characters, number, &source) != 1 ||
        (source.kind != 1 && source.kind != 2 && source.kind != 3)) return 0;
    if (source.kind != 2 && (context->experience == NULL || context->party == NULL ||
        context->experience->skills != actors->skills)) return -1;
    if (source.kind == 2 && (context->maximum_enemy_items < 0 || context->maximum_enemy_items > 28 ||
        context->exit->items == NULL || cg_battle_enemy_get(actors->enemies, number) == NULL)) return -1;
    slot = cg_battle_roster_slot(&actors->battle->roster, number, actors->targets->characters);
    if (slot < 0 || slot >= 10 || (slot >= 5 && (source.kind == 1 || source.rider >= 0))) return 0;
    side = position >= 10;
    memset(result, 0, sizeof(*result));
    status = cg_battle_physical_escape_decide(position, context->decision, &result->decision);
    if (status != 1) return status;
    result->code = result->decision.code;
    if (source.kind == 2) {
        (void)context->message(context->context, actors->battle->number, number,
                               result->code != 0, result->decision.attempt.rate);
        if (result->code != 0) {
            enemy = cg_battle_enemy_get(actors->enemies, number);
            if (enemy == NULL || cg_battle_enemy_leave(number, actors->battle, actors->enemies,
                                            context->exit->items, context->maximum_enemy_items) < 0) return -1;
            enemy->actor.flags |= UINT32_C(0x200);
            enemy->actor.state = 6;
        }
        if (cg_battle_output_append(context->decision->output, "f%X|", (unsigned)result->code) < 0) return -1;
        result->finished = 1;
        return 1;
    }
    if (result->code != 0) {
        owner = cg_character_pool_get(characters, result->decision.character);
        if (owner == NULL || owner->state.integers[0] != 1) return -1;
    }
    if (result->code != 0) {
        pet_number = actors->battle->roster.entries[side][(slot + 5) % 10].character;
        if (cg_battle_character_read(actors->targets->characters, pet_number, &companion) == 1 &&
            companion.kind == 3 && companion.owner == owner->number &&
            cg_battle_exit_complete(pet_number, context->exit, &result->pet) < 0) return -1;
    }
    (void)context->message(context->context, actors->battle->number, number,
                           result->code != 0, result->decision.attempt.rate);
    if (result->code != 0) {
        number = result->decision.character;
        if (actors->battle->type == 2 && owner->state.integers[9] > 0 && actors->battle->round > 0) {
            if (cg_battle_settlement_duel_escape(number, context->exit->death, &result->duel) < 0) return -1;
            status = cg_battle_settlement_duel_score(side, slot, actors->enemies, context->exit->death,
                                                    &result->score, &result->score_notify);
            if (status < 0) return -1;
            if (result->score_notify && context->score_updated != NULL)
                (void)context->score_updated(context->context, &result->score);
        }
        if (result->code == 3) result->code = 1;
        else {
            if (cg_battle_skill_escape_fame(actors->battle, position, actors->targets->characters,
                                            actors->skills->jobs, context->fame, &accepted) < 0) return -1;
            if (owner->skill_count != 0 && owner->skills == NULL) return -1;
            for (skill = 0; skill < owner->skill_count; ++skill) {
                if (owner->skills[skill].id != 1008) continue;
                if (skill > INT_MAX || cg_battle_skill_escape_experience(actors->battle, number, (int)skill,
                                                                        context->experience) < 0) return -1;
                break;
            }
        }
        if (cg_character_pool_leave_party(characters, number, 0, context->party) < 0 ||
            cg_battle_exit_complete(number, context->exit, &result->player) < 0) return -1;
        owner->work_6bc |= UINT32_C(0x200);
        owner->work_698 = 6;
    }
    if (cg_battle_output_append(context->decision->output, "f%X|", (unsigned)result->code) < 0) return -1;
    result->finished = 1;
    return 1;
}

int cg_battle_physical_fp_apply(int target, int32_t amount,
                                const cg_battle_physical_actor_context *context, cg_battle_fp_hit_result *result)
{
    cg_battle_status_actor actor;
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_character_runtime *rider;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    int32_t *fp;
    uint32_t raw;

    if (!valid(context) || result == NULL) return -1;
    characters = context->skills->actors->characters;
    if (!cg_battle_status_character_read(characters, target, &actor) &&
        !cg_battle_enemy_status_read(context->enemies, target, &actor)) return -1;
    owner = cg_character_pool_get(characters, target);
    pet = cg_character_pool_pet_by_number(characters, target);
    if (owner != NULL && owner->state.integers[0] == 1) fp = &owner->state.integers[10];
    else if (pet != NULL && pet->pet.fields[0] == 3) fp = &pet->pet.fields[10];
    else {
        enemy = cg_battle_enemy_get(context->enemies, target);
        if (enemy == NULL) return -1;
        fp = &enemy->state.integers[10];
    }
    result->target = target;
    result->before = *fp;
    result->amount = amount;
    raw = (uint32_t)*fp - (uint32_t)amount;
    result->after = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
    if (result->after < 0) result->after = 0;
    if (actor.maximum_fp < result->after) result->after = actor.maximum_fp;
    *fp = result->after;
    if (pet != NULL && pet->pet.fields[0] == 3) {
        rider = pet->work_858 == 0 ? NULL : cg_character_pool_get(characters, pet->work_85c);
        if (rider != NULL && rider->status_valid &&
            !cg_character_pet_split_riding_resource(pet, &rider->state, &rider->status, 1)) return -1;
    }
    return 1;
}

int cg_battle_physical_experience_apply(int target, int32_t rate,
                                        const cg_battle_physical_actor_context *context,
                                        cg_battle_experience_hit_result *result)
{
    cg_battle_character_view view;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    int32_t *experience;

    if (!valid(context) || result == NULL) return -1;
    memset(result, 0, sizeof(*result));
    result->target = target;
    if (cg_battle_character_read(context->targets->characters, target, &view) != 1) return 0;
    owner = cg_character_pool_get(context->skills->actors->characters, target);
    pet = cg_character_pool_pet_by_number(context->skills->actors->characters, target);
    if (owner != NULL && owner->state.integers[0] == 1) experience = &owner->state.integers[41];
    else if (pet != NULL && pet->pet.fields[0] == 3) experience = &pet->pet.fields[41];
    else {
        enemy = cg_battle_enemy_get(context->enemies, target);
        if (enemy == NULL) return -1;
        experience = &enemy->state.integers[41];
    }
    result->before = *experience;
    if (!cg_battle_skill_experience_loss(result->before, rate, view.type_state,
                                        &result->amount, &result->after)) return -1;
    *experience = result->after;
    return 1;
}

int cg_battle_physical_experience_flags(int cover_position, int type_state, int32_t level_experience,
                                        uint32_t *flags)
{
    if (flags == NULL || cover_position < -1 || cover_position >= 20) return -1;
    *flags = cover_position >= 0 ? UINT32_C(0x200) : 0;
    if (type_state == 2) *flags |= UINT32_C(0x10000000);
    if (type_state != 2 || level_experience >= 0) *flags |= 1u;
    return 1;
}

int cg_battle_physical_experience_wake(cg_battle_entry *entry, uint32_t *flags)
{
    if (flags == NULL) return -1;
    if (entry == NULL || entry->fields[66] < 1 || (*flags & UINT32_C(0x10000000)) != 0) return 0;
    entry->fields[66] = 0;
    *flags |= UINT32_C(0x100000);
    return 1;
}

int cg_battle_physical_attack_allowed(int position, int target_position,
                                        const cg_battle_physical_actor_context *context,
                                        int *attacker, int *defender)
{
    cg_battle_character_view source;
    cg_battle_character_view target;
    int actor;
    int victim;

    if (!valid(context) || attacker == NULL || defender == NULL) return -1;
    *attacker = *defender = -1;
    if (position == target_position) return 0;
    actor = cg_battle_roster_character(&context->battle->roster, position, context->targets->characters);
    victim = cg_battle_roster_character(&context->battle->roster, target_position, context->targets->characters);
    if (cg_battle_character_read(context->targets->characters, actor, &source) != 1 ||
        cg_battle_character_read(context->targets->characters, victim, &target) != 1) return 0;
    if ((source.flags & 1u) != 0 || (target.flags & 1u) != 0 || target.state == 5) return 0;
    *attacker = actor;
    *defender = victim;
    return 1;
}

int cg_battle_physical_weather_display(int weather, uint32_t flags, int mode,
                                        int32_t *base, int32_t *display)
{
    if (base == NULL || display == NULL) return 0;
    if (weather == 4 || (flags & UINT32_C(0x10)) != 0) *base = 3;
    if (weather == 6 || (flags & UINT32_C(0x40)) != 0) *base = 2;
    if (weather == 5 || (flags & UINT32_C(0x20)) != 0) *base = 1;
    *display = *base;
    if (mode == 2 && (uint32_t)*base - 1u < 3u) ++*display;
    return 1;
}

int cg_battle_physical_weather_resolve(int weapon, const cg_battle_physical_header_context *context,
                                        int *weather)
{
    uint32_t flags = 0;

    if (context == NULL || context->weather_base == NULL || context->weather_flags == NULL || weather == NULL)
        return -1;
    if (weapon != 4 && !context->weather_flags(context->context, weapon, &flags)) return -1;
    if (weapon == 4 || (flags & UINT32_C(0x10)) != 0) {
        weapon = 4;
        *context->weather_base = 3;
        if (!context->weather_flags(context->context, weapon, &flags)) return -1;
        if ((flags & UINT32_C(0x40)) != 0) {
            weapon = 6;
            *context->weather_base = 2;
        }
    }
    else if (weapon == 6 || (flags & UINT32_C(0x40)) != 0) {
        weapon = 6;
        *context->weather_base = 2;
    }
    else if (weapon == 5) {
        *context->weather_base = 1;
        *weather = 5;
        return 1;
    }
    if (!context->weather_flags(context->context, weapon, &flags)) return -1;
    if ((flags & UINT32_C(0x20)) != 0) {
        weapon = 5;
        *context->weather_base = 1;
    }
    *weather = weapon;
    return 1;
}

int cg_battle_physical_header(int position, int target_position, int format,
                                const cg_battle_physical_header_context *context)
{
    const cg_battle_physical_actor_context *actors;
    cg_battle_character_view view;
    cg_battle_actor_state source;
    uint32_t flags;
    int32_t display;
    int32_t cost = 0;
    int number;
    int target;

    if (context == NULL || !valid(context->actors) || format < 0 || format > 6) return -1;
    actors = context->actors;
    target = cg_battle_roster_character(&actors->battle->roster, target_position, actors->targets->characters);
    if (cg_battle_character_read(actors->targets->characters, target, &view) != 1 || (view.flags & 1u) != 0) {
        if (cg_battle_target_retarget(actors->targets, position, target_position) < 0) return -1;
    }
    else if (format == 4) return target_position;
    if (context->weather == NULL || context->weather_base == NULL || context->weather_flags == NULL ||
        !context->weather_flags(context->context, *context->weather, &flags) ||
        !cg_battle_physical_weather_display(*context->weather, flags, context->mode,
                                            context->weather_base, &display)) return -1;
    number = cg_battle_roster_character(&actors->battle->roster, position, actors->targets->characters);
    if (cg_battle_actor_read(actors->skills->actors, number, &source) != 1) return -1;
    if ((format == 2 || format == 3 || format == 5 || format == 6) &&
        !cg_battle_skill_fp_cost(number, actors->skills, &cost)) return -1;
    if (cg_battle_output_physical_header(context->output, position, format, source.tech[0], cost, display) != 1)
        return -1;
    return 100;
}

static int gate_barrier(void *context, int attacker, int defender)
{
    cg_battle_physical_gate_context *access = context;
    cg_battle_barrier_context barrier = {0};

    barrier.sides = access->actors->battle->barriers;
    barrier.characters = access->actors->targets->characters;
    barrier.actors = access->actors->skills->actors;
    barrier.techs = access->actors->skills->techs;
    return cg_battle_barrier_check(&barrier, attacker, defender);
}

static int gate_guard(void *context, int defender, int32_t *rate)
{
    cg_battle_physical_gate_context *access = context;
    const cg_battle_skill_context *skills = access->actors->skills;
    cg_battle_actor_speed_context guard = {0};

    guard.techs = skills->techs;
    guard.suits = skills->suits;
    guard.random = skills->random;
    guard.random_context = skills->random_context;
    return cg_battle_actor_guard_rate(skills->actors, defender, &guard, rate);
}

static int gate_dummy(void *context, int defender, int32_t damage, int type)
{
    cg_battle_physical_gate_context *access = context;
    cg_battle_dummy_context dummy = *access->dummy;

    return cg_battle_hit_dummy_doll(&dummy, defender, damage, type);
}

int cg_battle_physical_bind_gates(const cg_battle_physical_actor_context *actors,
                                    const cg_battle_dummy_context *dummy,
                                    cg_battle_physical_gate_context *storage, cg_battle_hit_context *gates)
{
    cg_battle_hit_context pending = {0};

    if (!valid(actors) || dummy == NULL || storage == NULL || gates == NULL ||
        dummy->characters != actors->skills->actors->characters || dummy->roster != &actors->battle->roster ||
        dummy->access != actors->targets->characters || dummy->maximum_items < 0) return 0;
    storage->actors = actors;
    storage->dummy = dummy;
    pending.barrier = gate_barrier;
    pending.guard_rate = gate_guard;
    pending.dummy_doll = gate_dummy;
    pending.context = storage;
    *gates = pending;
    return 1;
}

static cg_battle_entry *resource_hit_effects_entry(const cg_battle_physical_actor_context *actors,
                                                    int number, int kind, const cg_battle_actor_state *state);

int cg_battle_physical_actor_read(int number, const cg_battle_physical_actor_context *context,
                                    cg_battle_physical_actor *out)
{
    cg_battle_physical_actor pending = {0};
    cg_battle_magic_weapon weapon = {0};
    cg_battle_actor_state state;
    const cg_battle_effects *effects = NULL;
    int slot;

    if (!valid(context) || out == NULL ||
        cg_battle_actor_read(context->skills->actors, number, &state) != 1 ||
        !cg_battle_magic_weapon_read(number, context->ai, &weapon)) return 0;
    slot = cg_battle_roster_slot(context->targets->roster, number, context->targets->characters);
    if (state.side >= 0 && state.side < 2) {
        if (slot == 50 + state.side) slot = 10;
        if (slot >= 0 && slot < 11) {
            pending.actor.entry = &context->battle->roster.entries[state.side][slot];
            cg_battle_entry_effects(pending.actor.entry, &pending.effects);
            effects = &pending.effects;
        }
    }
    pending.actor.damage.weapon_type = weapon.type;
    pending.actor.weapon_type_flags = weapon.type_flags;
    pending.actor.weapon_class = weapon.weapon_class;
    pending.actor.weapon_class_flags = weapon.class_flags;
    if (!cg_battle_strike_character_read(context->skills->actors->characters, number, pending.actor.entry,
                                            effects, context->skills->techs, &pending.actor) &&
        !cg_battle_enemy_strike_read(context->enemies, context->items, number, pending.actor.entry,
                                        effects, context->skills->techs, &pending.actor)) return 0;
    if ((pending.actor.damage.kind >= 1 && pending.actor.damage.kind <= 3) || pending.actor.damage.kind == 70) {
        const cg_battle_entry *cached = resource_hit_effects_entry(context, number, pending.actor.damage.kind, &state);

        pending.actor.damage.elements.reverse = cached == NULL ? 0 : cached->fields[72];
    }
    *out = pending;
    out->actor.damage.effects = effects == NULL ? NULL : &out->effects;
    return 1;
}

int cg_battle_physical_cover_read(void *context, int number, cg_battle_strike_actor *out)
{
    cg_battle_physical_cover_read_context *access = context;

    if (access == NULL || access->storage == NULL || out == NULL ||
        !cg_battle_physical_actor_read(number, access->actors, access->storage)) return 0;
    *out = access->storage->actor;
    return 1;
}

int cg_battle_physical_strike_write(const cg_battle_strike_actor *actor,
                                    const cg_battle_physical_actor_context *context)
{
    cg_battle_actor_state state;

    if (!valid(context) || actor == NULL ||
        cg_battle_actor_read(context->skills->actors, actor->number, &state) != 1) return 0;
    state.flags = actor->flags;
    state.last_target = actor->last_target;
    return cg_battle_actor_write(context->skills->actors, actor->number, &state) == 1;
}

static int damage_modifier(int attacker, const cg_battle_physical_actor_context *context, int32_t *damage)
{
    cg_battle_actor_state state;
    const cg_battle_entry *entry;
    uint32_t sum;
    int32_t percent;
    double adjusted;
    int slot;

    if (cg_battle_actor_read(context->skills->actors, attacker, &state) != 1 ||
        state.side < 0 || state.side > 1) return 0;
    for (slot = 0; slot < 10; ++slot) {
        entry = &context->battle->roster.entries[state.side][slot];
        if (entry->character != attacker || entry->fields[53] == 0) continue;
        sum = (uint32_t)entry->fields[52] + 100u;
        percent = sum <= INT32_MAX ? (int32_t)sum : -1 - (int32_t)(UINT32_MAX - sum);
        adjusted = ((double)percent * (double)*damage) / 100.0;
        if (adjusted >= 2147483646.0) *damage = INT32_MAX - 1;
        else *damage = adjusted >= INT32_MIN ? (int32_t)adjusted : INT32_MIN;
    }
    return 1;
}

static cg_battle_strike_context strike_with_field(const cg_battle_physical_calculation_context *context)
{
    cg_battle_strike_context strike = *context->strike;
    const cg_battle_runtime *battle = context->actors->battle;

    strike.damage.field_element = battle->magic_flags <= INT32_MAX ? (int)battle->magic_flags : 0;
    strike.damage.field_rate = battle->work_3c;
    return strike;
}

static void strike_weapon_class(cg_battle_strike_actor *actor,
                                const cg_battle_ai_context *weapons, const int *weapon_class)
{
    if (weapon_class == NULL || actor->weapon_class == *weapon_class) return;
    actor->weapon_class = *weapon_class;
    actor->weapon_class_flags = weapons->type_mask(weapons->context, actor->weapon_class);
}

static int physical_calculate(int attacker, int defender, int mode, int32_t damage, int cover_position,
                                    const cg_battle_physical_calculation_context *context,
                                    cg_battle_physical_calculation_result *result, int modify)
{
    const cg_battle_physical_actor_context *actors;
    cg_battle_physical_cover_read_context reading;
    cg_battle_strike_cover_context covering;
    cg_battle_strike_context strike;
    cg_battle_character_view view;
    int position;
    int status;

    if (context == NULL || result == NULL || !valid(context->actors) || context->strike == NULL ||
        context->tribes == NULL || context->position_values == NULL || context->cover == NULL) return -1;
    actors = context->actors;
    if (context->tribes->characters != actors->skills->actors->characters ||
        context->cover->battle != actors->battle || context->cover->targets != actors->targets ||
        context->cover->skills != actors->skills) return -1;
    memset(result, 0, sizeof(*result));
    if (!cg_battle_physical_actor_read(attacker, actors, &result->attacker) ||
        !cg_battle_physical_actor_read(defender, actors, &result->original)) return -1;
    result->original.actor.last_target = -1;
    if (!cg_battle_physical_strike_write(&result->original.actor, actors)) return -1;
    if (result->original.actor.damage.kind == 3 && actors->battle->type == 1 && actors->battle->work_18 == 0 &&
        (result->attacker.actor.flags & UINT32_C(0x8000)) == 0 &&
        cg_battle_character_read(actors->targets->characters, defender, &view) == 1 && view.owner == attacker &&
        !cg_battle_skill_pet_loyalty(defender, 0, context->loyalty_job_rate, actors->skills)) return -1;
    position = cg_battle_roster_position(actors->targets->roster, defender, actors->targets->characters);
    if (position >= 0 && position < 20)
        context->position_values[position] = context->position_values[position] == INT32_MAX ? INT32_MIN :
                                                context->position_values[position] + 1;
    reading.actors = actors;
    reading.storage = &result->covered;
    covering.selection = context->cover;
    covering.actor = &result->covered.actor;
    covering.read = cg_battle_physical_cover_read;
    covering.context = &reading;
    strike_weapon_class(&result->attacker.actor, actors->ai, context->weather);
    strike = strike_with_field(context);
    if (context->damage_factor != NULL) strike.damage_factor = *context->damage_factor;
    if (context->secondary_factor != NULL) strike.secondary_factor = *context->secondary_factor;
    strike.skills = actors->skills;
    strike.tribe_rate = cg_battle_strike_tribe_rate;
    strike.tribe_context = (void *)context->tribes;
    strike.cover = cg_battle_strike_cover;
    strike.cover_context = &covering;
    result->strike.damage = damage;
    result->strike.cover_position = cover_position;
    status = cg_battle_strike_calculate(&result->attacker.actor, &result->original.actor, mode, &strike, &result->strike);
    if (context->damage_factor != NULL) *context->damage_factor = strike.damage_factor;
    if (status && context->dodge_rate != NULL) {
        if (mode == 11) result->strike.dodge_rate = *context->dodge_rate;
        else *context->dodge_rate = result->strike.dodge_rate;
    }
    if (!cg_battle_physical_strike_write(&result->original.actor, actors)) return -1;
    if (!status || (modify && !damage_modifier(attacker, actors, &result->strike.damage))) return -1;
    return 1;
}

int cg_battle_physical_calculate(int attacker, int defender, int mode, int32_t damage, int cover_position,
                                    const cg_battle_physical_calculation_context *context,
                                    cg_battle_physical_calculation_result *result)
{
    return physical_calculate(attacker, defender, mode, damage, cover_position, context, result, 1);
}

int cg_battle_physical_combination_calculate(int attacker, int defender,
                                               const cg_battle_physical_calculation_context *context,
                                               cg_battle_physical_calculation_result *result)
{
    cg_battle_strike_context strike;
    int status;

    if (context == NULL || !valid(context->actors) || context->strike == NULL || context->tribes == NULL ||
        context->tribes->characters != context->actors->skills->actors->characters || result == NULL) return -1;
    memset(result, 0, sizeof(*result));
    if (!cg_battle_physical_actor_read(attacker, context->actors, &result->attacker) ||
        !cg_battle_physical_actor_read(defender, context->actors, &result->original)) return -1;
    strike_weapon_class(&result->attacker.actor, context->actors->ai, context->weather);
    strike = strike_with_field(context);
    if (context->damage_factor != NULL) strike.damage_factor = *context->damage_factor;
    if (context->secondary_factor != NULL) strike.secondary_factor = *context->secondary_factor;
    strike.skills = context->actors->skills;
    strike.tribe_rate = cg_battle_strike_tribe_rate;
    strike.tribe_context = (void *)context->tribes;
    result->strike.cover_position = -2;
    status = cg_battle_strike_calculate(&result->attacker.actor, &result->original.actor, 11, &strike, &result->strike);
    if (context->damage_factor != NULL) *context->damage_factor = strike.damage_factor;
    if (status && context->dodge_rate != NULL) result->strike.dodge_rate = *context->dodge_rate;
    if (!cg_battle_physical_strike_write(&result->original.actor, context->actors) || !status ||
        !damage_modifier(attacker, context->actors, &result->strike.damage)) return -1;
    return 1;
}

int cg_battle_physical_pierce_calculate(int attacker, int defender,
                                        const cg_battle_physical_calculation_context *context,
                                        cg_battle_physical_calculation_result *result)
{
    return physical_calculate(attacker, defender, 0, 0, -1, context, result, 0);
}

int cg_battle_physical_collateral_calculate(int attacker, int defender, int32_t dodge_rate,
                                            const cg_battle_physical_calculation_context *context,
                                            cg_battle_physical_calculation_result *result)
{
    cg_battle_strike_context strike;

    if (context == NULL || !valid(context->actors) || context->strike == NULL || context->tribes == NULL ||
        context->tribes->characters != context->actors->skills->actors->characters || result == NULL) return -1;
    memset(result, 0, sizeof(*result));
    if (!cg_battle_physical_actor_read(attacker, context->actors, &result->attacker) ||
        !cg_battle_physical_actor_read(defender, context->actors, &result->original)) return -1;
    strike_weapon_class(&result->attacker.actor, context->actors->ai, context->weather);
    strike = strike_with_field(context);
    strike.skills = context->actors->skills;
    strike.tribe_rate = cg_battle_strike_tribe_rate;
    strike.tribe_context = (void *)context->tribes;
    if (context->damage_factor != NULL) strike.damage_factor = *context->damage_factor;
    result->strike.dodge_rate = dodge_rate;
    return cg_battle_strike_collateral(&result->attacker.actor, &result->original.actor,
                                        &strike, &result->strike) ? 1 : -1;
}

int cg_battle_physical_gold_apply(const cg_battle_physical_calculation_result *calculated,
                                    const cg_battle_physical_actor_context *actors,
                                    const cg_battle_hit_context *gates, cg_battle_gold_hit_result *result,
                                    int *blocked)
{
    const cg_battle_strike_actor *victim;
    int barrier;

    if (calculated == NULL || !valid(actors) || gates == NULL || gates->barrier == NULL || result == NULL ||
        blocked == NULL) return -1;
    memset(result, 0, sizeof(*result));
    result->owner = -1;
    *blocked = 0;
    victim = calculated->strike.defender;
    if (victim != &calculated->original.actor && victim != &calculated->covered.actor) return -1;
    if (calculated->strike.outcome == 3 || victim->damage.kind == 2) return 0;
    barrier = gates->barrier(gates->context, calculated->attacker.actor.number, victim->number);
    if (barrier < 0) return -1;
    if (barrier) {
        *blocked = 1;
        return 0;
    }
    return cg_battle_loot_gold_hit(actors->skills->actors->characters, actors->enemies,
                                    victim->number, victim->damage.elements.type_state,
                                    calculated->strike.damage, result);
}

int cg_battle_physical_gold_classify(int outcome, int cover_position, int defender_skill,
                                    int blocked, int resource_applied, int type_state, int32_t damage,
                                    cg_battle_gold_classification *result)
{
    if (result == NULL || outcome < 0 || outcome > 4 || cover_position < -2 || cover_position >= 20) return -1;
    memset(result, 0, sizeof(*result));
    result->flags = cover_position >= 0 ? UINT32_C(0x200) : 0;
    if (outcome == 3 || blocked || resource_applied) result->display_amount = damage;
    if (outcome == 3) {
        result->flags |= defender_skill == 9 ? UINT32_C(0x100) :
                            defender_skill == 115 ? UINT32_C(0x8000008) : 8u;
        result->wake = 1;
        return 1;
    }
    result->flags |= outcome == 1 ? 2u : 1u;
    if (blocked) {
        result->flags |= UINT32_C(0x20000000);
        return 1;
    }
    if (resource_applied && type_state == 2) {
        result->flags |= UINT32_C(0x10000000);
        return 1;
    }
    result->wake = result->aftermath = 1;
    return 1;
}

int cg_battle_physical_gold_status(int action, cg_battle_entry *entry, int wake,
                                    uint32_t *flags, int *code)
{
    if (flags == NULL || code == NULL) return -1;
    if (entry == NULL) return 0;
    if (action == 1 && entry->fields[66] < 1) {
        if (entry->fields[67] > 0) return 0;
        *code = 0;
        *flags |= 4u;
        return 1;
    }
    if (wake && entry->fields[66] > 0) {
        entry->fields[66] = 0;
        *flags |= UINT32_C(0x100000);
        return 1;
    }
    return 0;
}

int cg_battle_physical_command_charge(int character, int position, int target, int32_t source_job,
                                        const cg_battle_physical_actor_context *actors,
                                        const cg_battle_skill_experience_context *experience,
                                        const cg_battle_fame_context *fame, int *started, int *fame_accepted)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    int32_t fp;
    int32_t cost;

    if (!valid(actors) || started == NULL || fame_accepted == NULL) return -1;
    *started = 0;
    owner = cg_character_pool_get(actors->skills->actors->characters, character);
    pet = cg_character_pool_pet_by_number(actors->skills->actors->characters, character);
    if (owner != NULL && owner->state.integers[0] == 1) fp = owner->state.integers[10];
    else if (pet != NULL && pet->pet.fields[0] == 3) fp = pet->pet.fields[10];
    else {
        enemy = cg_battle_enemy_get(actors->enemies, character);
        if (enemy == NULL) return -1;
        fp = enemy->state.integers[10];
    }
    if (!cg_battle_skill_fp_cost(character, actors->skills, &cost)) return -1;
    if (fp < cost) return 0;
    if (cg_battle_skill_use(actors->battle, character, actors->skills, experience) < 0) return -1;
    return cg_battle_skill_attack_fame(actors->battle, position, target, source_job,
                                        actors->targets->characters, fame, fame_accepted);
}

int cg_battle_physical_prepare(int position, int count,
                                const cg_battle_physical_preparation_context *context,
                                cg_battle_physical_preparation_result *result)
{
    const cg_battle_physical_actor_context *actors;
    cg_battle_actor_state state;
    int selected[21];
    int number;
    int target;
    int i;

    if (result != NULL) result->rejected = 0;
    if (context == NULL || context->calculation == NULL || result == NULL || result->positions == NULL || count < 0 ||
        !valid(context->calculation->actors)) return -1;
    actors = context->calculation->actors;
    number = cg_battle_roster_character(&actors->battle->roster, position, actors->targets->characters);
    if (cg_battle_actor_read(actors->skills->actors, number, &state) != 1) return -1;
    if (count > 40) count = 40;
    target = result->positions[0];
    result->finished = 0;
    switch (state.action[0]) {
    case 16:
        return cg_battle_physical_multihit_prepare(position, target, count, context, result);
    case 24:
        return cg_battle_physical_combo_prepare(position, target, count, context, result);
    case 17: case 22: case 23: case 25: case 27: case 32: case 74: case 76: case 77: case 80:
    case 2500: case 2501: case 2503: case 2506: case 4001: case 4002: case 4003:
        return cg_battle_physical_skill_prepare(position, target, context, result);
    case 28: case 33: case 38:
        if (context->calculation->damage_factor == NULL) return -1;
        *context->calculation->damage_factor = 1.0f;
        if (cg_battle_target_select(actors->targets, position, target, 1, selected) < 0) return -1;
        for (i = 0; i < 20 && selected[i] >= 0; ++i) result->positions[i] = selected[i];
        result->format = 6;
        break;
    case 18: case 4000:
        return cg_battle_physical_sweep_prepare(position, target, context, result);
    default:
        break;
    }
    result->finished = 1;
    return count;
}

int cg_battle_physical_normal_prepare(int character, int position,
                                        const cg_battle_physical_preparation_context *context,
                                        cg_battle_physical_preparation_result *result)
{
    const cg_battle_physical_calculation_context *calculation;
    const cg_battle_physical_actor_context *actors;
    int attacks;
    int weapon;
    int status;
    int draw;

    if (result != NULL) {
        result->finished = 0;
        result->rejected = 0;
    }
    if (context == NULL || context->calculation == NULL || result == NULL || result->positions == NULL) return -1;
    calculation = context->calculation;
    actors = calculation->actors;
    if (!valid(actors) || calculation->weather == NULL || calculation->damage_factor == NULL) return -1;
    weapon = *calculation->weather;
    result->format = 0;
    if (weapon == 5 || weapon == 6) {
        if (actors->skills->random == NULL) return -1;
        status = cg_battle_target_weather(actors->targets, position, weapon, 1, result->positions);
        if (status == -2) return -1;
        if (status == -1) return 0;
        draw = actors->skills->random(actors->skills->random_context, weapon == 5 ? 5 : 1,
                                        weapon == 5 ? 8 : 6);
        if (draw < (weapon == 5 ? 5 : 1) || draw > (weapon == 5 ? 8 : 6)) return -1;
        *calculation->damage_factor = (float)((double)(float)draw * 0.1);
        result->format = 1;
    }
    else if (weapon != -1) {
        if (context->equipment == NULL || context->attack_count == NULL ||
            context->equipment->characters != actors->skills->actors->characters ||
            context->equipment->enemies != actors->enemies || context->equipment->items != actors->items ||
            !cg_battle_equipment_attack_count_read(character, context->equipment, context->attack_count, &attacks))
            return -1;
        if (cg_battle_target_weather(actors->targets, position, 4, attacks, result->positions) != 1) return -1;
        *calculation->damage_factor = 1.0f / (float)attacks;
        if (weapon == 4) result->format = 1;
    }
    result->finished = 1;
    return 1;
}

int cg_battle_physical_sweep_prepare(int position, int target,
                                    const cg_battle_physical_preparation_context *context,
                                    cg_battle_physical_preparation_result *result)
{
    static const int totals[10] = {100, 200, 300, 300, 400, 400, 500, 500, 600, 700};
    const cg_battle_physical_actor_context *actors;
    cg_battle_actor_state state;
    const cg_tech_record *tech = NULL;
    const char *marker;
    int32_t rate;
    int level = -1;
    int limit;
    int selected;
    int cap;
    int number;
    int index;

    if (result != NULL) result->rejected = 0;
    if (context == NULL || context->calculation == NULL || result == NULL || result->positions == NULL ||
        context->scratch == NULL ||
        !valid(context->calculation->actors) || context->calculation->damage_factor == NULL) return -1;
    actors = context->calculation->actors;
    number = cg_battle_roster_character(&actors->battle->roster, position, actors->targets->characters);
    if (cg_battle_actor_read(actors->skills->actors, number, &state) != 1 ||
        (state.action[0] != 18 && state.action[0] != 4000)) return -1;
    result->finished = 0;
    if (!cg_battle_skill_sweep_count(number, context->scratch, actors->skills, &limit)) return -1;
    selected = cg_battle_target_sweep(actors->targets, position, target, limit, state.action[0] == 4000,
                                        result->positions);
    if (selected <= 0) return selected;
    if (!cg_battle_skill_damage_rate(number, NULL, actors->skills, &rate)) return -1;
    if (state.tech[0] == -1) {
        result->rejected = 1;
        return -1;
    }
    index = cg_tech_find_index(actors->skills->techs, state.tech[0]);
    if (index >= 0) {
        tech = actors->skills->techs->entries + index;
        if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return -1;
        level = tech->fields[3];
    }
    cap = state.action[0] == 18 ? 125 : 90;
    if (level > 1) {
        index = level - 1;
        if (index > 9) index = 9;
        cap = ((totals[index] - selected * 100) / 4) / selected + 100;
    }
    if (tech != NULL) {
        marker = strstr((const char *)tech->text[2], "DMX:");
        if (marker != NULL) sscanf(marker + 4, "%d", &cap);
    }
    if (rate < cap) cap = rate;
    *context->calculation->damage_factor = (float)((double)(float)cap * 0.01);
    result->format = 6;
    result->finished = 1;
    return 1;
}

int cg_battle_physical_combo_prepare(int position, int target, int count,
                                    const cg_battle_physical_preparation_context *context,
                                    cg_battle_physical_preparation_result *result)
{
    const cg_battle_physical_calculation_context *calculation;
    const cg_battle_physical_actor_context *actors;
    int32_t rate;
    uint32_t sum;
    int attacks = 1;
    int number;
    int status;

    if (result != NULL) result->rejected = 0;
    if (context == NULL || context->calculation == NULL || result == NULL || result->positions == NULL) return -1;
    calculation = context->calculation;
    actors = calculation->actors;
    if (!valid(actors) || calculation->damage_factor == NULL || calculation->weather == NULL) return -1;
    if (*calculation->weather == 4 && (context->equipment == NULL || context->attack_count == NULL ||
        context->equipment->characters != actors->skills->actors->characters ||
        context->equipment->enemies != actors->enemies || context->equipment->items != actors->items)) return -1;
    result->finished = 0;
    count = cg_battle_target_combo(actors->targets, position, target, count, result->positions);
    if (count < 0) return -1;
    number = cg_battle_roster_character(&actors->battle->roster, position, actors->targets->characters);
    if (!cg_battle_skill_damage_rate(number, NULL, actors->skills, &rate)) return -1;
    sum = (uint32_t)rate + 100u;
    rate = sum <= INT32_MAX ? (int32_t)sum : -1 - (int32_t)(UINT32_MAX - sum);
    *calculation->damage_factor = (float)((double)(float)rate * 0.01);
    if (cg_battle_target_combo_spread(actors->targets, target >= 10, count, result->positions) != 1) return -1;
    if (*calculation->weather == 4 &&
        !cg_battle_equipment_attack_count_read(number, context->equipment, context->attack_count, &attacks))
        return -1;
    status = cg_battle_target_weather(actors->targets, position, *calculation->weather, attacks, result->positions);
    if (status == -2) return -1;
    result->format = status == 1 ? 6 : 5;
    result->finished = 1;
    return 1;
}

int cg_battle_physical_multihit_prepare(int position, int target, int count,
                                        const cg_battle_physical_preparation_context *context,
                                        cg_battle_physical_preparation_result *result)
{
    const cg_battle_physical_calculation_context *calculation;
    const cg_battle_physical_actor_context *actors;
    cg_battle_actor_state state;
    cg_character_runtime *owner;
    const cg_tech_record *tech;
    const char *marker;
    int32_t rate;
    int32_t level;
    int32_t threshold;
    uint32_t sum;
    int tech_level = -1;
    int mode = -1;
    int number;
    int index;

    if (result != NULL) {
        result->finished = 0;
        result->rejected = 0;
    }
    if (context == NULL || context->calculation == NULL || result == NULL || result->positions == NULL) return -1;
    calculation = context->calculation;
    actors = calculation->actors;
    if (!valid(actors) || calculation->damage_factor == NULL || calculation->weather == NULL ||
        (actors->skills->techs->count != 0 && actors->skills->techs->entries == NULL)) return -1;
    number = cg_battle_roster_character(&actors->battle->roster, position, actors->targets->characters);
    if (cg_battle_actor_read(actors->skills->actors, number, &state) != 1 || state.action[0] != 16) return -1;
    if (state.tech[0] == -1) {
        result->rejected = 1;
        return -1;
    }
    index = cg_tech_find_index(actors->skills->techs, state.tech[0]);
    if (index >= 0) tech_level = actors->skills->techs->entries[index].fields[3];
    owner = cg_character_pool_get(actors->skills->actors->characters, number);
    if (owner != NULL && owner->state.integers[0] == 1) {
        level = owner->state.integers[8] < owner->level_limit ? owner->state.integers[8] : owner->level_limit;
        sum = ((uint32_t)tech_level * 5u - 5u) * 2u;
        threshold = sum <= INT32_MAX ? (int32_t)sum : -1 - (int32_t)(UINT32_MAX - sum);
        if (level < threshold) {
            result->rejected = 1;
            return -1;
        }
    }
    if (index >= 0) {
        tech = actors->skills->techs->entries + index;
        if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return -1;
        marker = strstr((const char *)tech->text[2], "MD:");
        if (marker != NULL) sscanf(marker + 3, "%d", &mode);
    }
    if (mode < 0) mode = tech_level % 2;
    count = cg_battle_target_repeat(actors->targets, target, count, mode != 0, result->positions);
    if (count < 0) return -1;
    if (mode != 0 &&
        cg_battle_target_combo_spread(actors->targets, target >= 10, count, result->positions) != 1) return -1;
    if (!cg_battle_skill_damage_rate(number, NULL, actors->skills, &rate)) return -1;
    sum = (uint32_t)rate + 100u;
    rate = sum <= INT32_MAX ? (int32_t)sum : -1 - (int32_t)(UINT32_MAX - sum);
    *calculation->damage_factor = (float)((double)(float)rate * 0.01);
    result->format = *calculation->weather == 4 ? 6 : 5;
    result->finished = 1;
    return 1;
}

int cg_battle_physical_skill_prepare(int position, int target,
                                    const cg_battle_physical_preparation_context *context,
                                    cg_battle_physical_preparation_result *result)
{
    const cg_battle_physical_calculation_context *calculation;
    const cg_battle_physical_actor_context *actors;
    cg_battle_actor_state state;
    int32_t rate;
    int32_t lower;
    int32_t upper;
    uint32_t sum;
    volatile float factor;
    int attacks = 1;
    int required_tech = 0;
    int number;
    int draw;
    int weather;
    int status;

    if (result != NULL) result->rejected = 0;
    if (context == NULL || context->calculation == NULL || result == NULL || result->positions == NULL) return -1;
    calculation = context->calculation;
    actors = calculation->actors;
    if (!valid(actors) || calculation->damage_factor == NULL || calculation->weather == NULL ||
        actors->skills->random == NULL) return -1;
    number = cg_battle_roster_character(&actors->battle->roster, position, actors->targets->characters);
    if (cg_battle_actor_read(actors->skills->actors, number, &state) != 1) return -1;
    switch (state.action[0]) {
    case 17: case 32: case 2500: case 2501: case 2503: case 2506: case 4001: case 4002:
        required_tech = 1;
        break;
    case 22: case 23: case 25: case 27: case 74: case 76: case 77: case 80: case 4003:
        break;
    default:
        return -2;
    }
    if (required_tech && state.tech[0] < 0) {
        result->rejected = 1;
        return -1;
    }
    weather = *calculation->weather;
    if (weather == 4 && (context->equipment == NULL || context->attack_count == NULL ||
        context->equipment->characters != actors->skills->actors->characters ||
        context->equipment->enemies != actors->enemies || context->equipment->items != actors->items)) return -1;
    result->finished = 0;
    result->positions[0] = target;
    factor = 1.0f;
    if (state.action[0] != 4003) {
        if (!cg_battle_skill_damage_rate(number, NULL, actors->skills, &rate)) return -1;
        sum = (uint32_t)rate + 100u;
        rate = sum <= INT32_MAX ? (int32_t)sum : -1 - (int32_t)(UINT32_MAX - sum);
        factor = (float)((double)(float)rate * 0.01);
    }
    *calculation->damage_factor = factor;
    if (weather == 5 || weather == 6) {
        lower = weather == 5 ? 5 : 1;
        upper = weather == 5 ? 8 : 6;
        if (weather == 6 && (state.action[0] == 2506 || state.action[0] == 4002)) {
            if (!cg_battle_skill_option(number, "MIN:", state.action[0] == 2506 ? 4000 : 1000,
                                        actors->skills, &lower) ||
                !cg_battle_skill_option(number, "MAX:", 6000, actors->skills, &upper)) return -1;
        }
        draw = lower;
        if (lower != upper) draw = actors->skills->random(actors->skills->random_context, lower, upper);
        if (draw < (lower < upper ? lower : upper) || draw > (lower > upper ? lower : upper)) return -1;
        *calculation->damage_factor = (float)((double)(float)draw *
                            (weather == 6 && (state.action[0] == 2506 || state.action[0] == 4002) ? 0.0001 : 0.1) *
                            (double)*calculation->damage_factor);
    }
    if (weather == 4 &&
        !cg_battle_equipment_attack_count_read(number, context->equipment, context->attack_count, &attacks))
        return -1;
    status = cg_battle_target_weather(actors->targets, position, weather, attacks, result->positions);
    if (status == -2) return -1;
    result->format = status == 1 ? 6 : 5;
    result->finished = 1;
    return 1;
}

typedef struct {
    const cg_battle_physical_actor_context *actors;
    const cg_battle_hit_context *gates;
    cg_battle_hit_actor *synchronized;
} physical_hit_context;

static int hit_barrier(void *context, int attacker, int defender)
{
    physical_hit_context *access = context;

    return access->gates->barrier(access->gates->context, attacker, defender);
}

static int hit_guard(void *context, int defender, int32_t *rate)
{
    physical_hit_context *access = context;

    return access->gates->guard_rate(access->gates->context, defender, rate);
}

static void hit_synchronize(void *context, cg_battle_hit_actor *actor)
{
    physical_hit_context *access = context;

    if (actor->kind == 1 || actor->kind == 3)
        cg_battle_hit_character_synchronize(access->actors->skills->actors->characters, actor);
    else cg_battle_enemy_hit_synchronize(access->actors->enemies, actor);
    access->synchronized = actor;
}

static int hit_read(cg_battle_physical_actor *source, const cg_battle_physical_actor_context *context,
                        cg_battle_hit_actor *out)
{
    cg_battle_actor_state state;
    int ranged;

    if (cg_battle_actor_read(context->skills->actors, source->actor.number, &state) != 1) return 0;
    ranged = (source->actor.damage.kind == 1 && state.action[0] == 38 &&
                (uint32_t)state.tech[0] - UINT32_C(0x30e08) <= 10u) ||
                ((uint32_t)source->actor.damage.weapon_type - 4u <= 2u) ||
                (source->actor.weapon_type_flags & UINT32_C(0x70)) != 0;
    if (cg_battle_hit_character_read(context->skills->actors->characters, source->actor.number, ranged,
                                    source->actor.weapon_type_flags, source->actor.entry == NULL ? NULL :
                                    &source->effects, out)) return 1;
    return cg_battle_enemy_hit_read(context->enemies, source->actor.number, ranged,
                                    source->actor.weapon_type_flags, source->actor.entry == NULL ? NULL :
                                    &source->effects, out);
}

static void effects_write(cg_battle_physical_actor *actor)
{
    if (actor->actor.entry != NULL) cg_battle_entry_set_effects(actor->actor.entry, &actor->effects);
}

typedef struct {
    physical_hit_context base;
    cg_battle_hit_actor *attacker;
    cg_battle_hit_actor *defender;
    unsigned synchronized;
} combination_hit_context;

static void combination_synchronize(void *context, cg_battle_hit_actor *actor)
{
    combination_hit_context *access = context;

    hit_synchronize(&access->base, actor);
    if (actor == access->attacker) access->synchronized |= 1u;
    if (actor == access->defender) access->synchronized |= 2u;
}

static int combination_write_counters(const cg_battle_hit_actor *actor,
                                         const cg_battle_physical_actor_context *context)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;

    owner = cg_character_pool_get(context->skills->actors->characters, actor->number);
    if (owner != NULL) {
        owner->state.integers[35] = actor->damage_count;
        owner->work_760 = actor->overkill;
        return 1;
    }
    pet = cg_character_pool_pet_by_number(context->skills->actors->characters, actor->number);
    if (pet != NULL) {
        pet->pet.fields[35] = actor->damage_count;
        pet->work_760 = actor->overkill;
        return 1;
    }
    enemy = cg_battle_enemy_get(context->enemies, actor->number);
    if (enemy == NULL) return 0;
    enemy->state.integers[35] = actor->damage_count;
    enemy->actor.overkill = actor->overkill;
    return 1;
}

int cg_battle_physical_combination_hp(cg_battle_physical_calculation_result *calculated,
                                         int members, float member_rate, int last,
                                         cg_battle_combination_hit_state *state,
                                         const cg_battle_physical_actor_context *actors,
                                         const cg_battle_hit_context *gates,
                                         cg_battle_physical_combination_hit_result *result)
{
    combination_hit_context access = {0};
    cg_battle_hit_context hit = {0};
    cg_battle_actor_state actor_state;
    cg_battle_entry *entry;
    cg_battle_effects cached = {0};
    int status;

    if (!valid(actors) || calculated == NULL || state == NULL || gates == NULL ||
        gates->barrier == NULL || gates->guard_rate == NULL || result == NULL) return -1;
    memset(result, 0, sizeof(*result));
    if (!hit_read(&calculated->attacker, actors, &result->attacker) ||
        !hit_read(&calculated->original, actors, &result->defender)) return -1;
    entry = calculated->original.actor.entry;
    if (result->defender.kind == 1 || result->defender.kind == 3) {
        if (cg_battle_actor_read(actors->skills->actors, result->defender.number, &actor_state) != 1) return -1;
        entry = resource_hit_effects_entry(actors, result->defender.number, result->defender.kind, &actor_state);
    }
    if (entry != calculated->original.actor.entry) {
        cg_battle_entry_effects(entry, &cached);
        result->defender.effects = entry == NULL ? NULL : &cached;
        hit.physical_effect_parameter = &calculated->original.effects.effect_parameter;
    }
    access.base.actors = actors;
    access.base.gates = gates;
    access.attacker = &result->attacker;
    access.defender = &result->defender;
    hit.barrier = hit_barrier;
    hit.guard_rate = hit_guard;
    hit.synchronize = combination_synchronize;
    hit.context = &access.base;
    status = cg_battle_hit_combination(&result->attacker, &result->defender, calculated->strike.damage,
                                         members, member_rate, last, state, &hit, &result->hit);
    if (((access.synchronized & 1u) != 0 && !combination_write_counters(&result->attacker, actors)) ||
        ((access.synchronized & 2u) != 0 && !combination_write_counters(&result->defender, actors))) return -1;
    effects_write(&calculated->attacker);
    effects_write(&calculated->original);
    if (entry != calculated->original.actor.entry) {
        cg_battle_entry_set_effects(entry, &cached);
        result->defender.effects = calculated->original.actor.entry == NULL ? NULL : &calculated->original.effects;
    }
    return status;
}

static void position_count(int number, const cg_battle_physical_actor_context *context, int32_t values[20])
{
    int position = cg_battle_roster_position(context->targets->roster, number, context->targets->characters);

    if (position >= 0 && position < 20)
        values[position] = values[position] == INT32_MAX ? INT32_MIN : values[position] + 1;
}

int cg_battle_physical_combination_status(cg_battle_physical_calculation_result *calculated,
                                             cg_battle_physical_combination_hit_result *hit, int last,
                                             cg_battle_combination_hit_state *state,
                                             const cg_battle_physical_calculation_context *calculation,
                                             const cg_battle_injury_context *injury, uint32_t *flags)
{
    const cg_battle_physical_actor_context *actors;
    cg_battle_actor_state actor_state;
    cg_battle_entry *entry;
    cg_battle_effects effects = {0};
    int32_t level;
    int status;

    if (calculated == NULL || hit == NULL || state == NULL || calculation == NULL || !valid(calculation->actors) ||
        calculation->position_values == NULL || injury == NULL || flags == NULL) return -1;
    actors = calculation->actors;
    if (injury->battle != actors->battle || injury->characters != actors->targets->characters ||
        (hit->hit.source != &hit->attacker && hit->hit.source != &hit->defender) ||
        (hit->hit.victim != &hit->attacker && hit->hit.victim != &hit->defender)) return -1;
    if (hit->hit.effect == UINT32_C(0x2000)) position_count(hit->attacker.number, actors, calculation->position_values);
    level = hit->hit.source == &hit->attacker ? calculated->attacker.actor.level : calculated->original.actor.level;
    entry = calculated->original.actor.entry;
    if (hit->defender.kind == 1 || hit->defender.kind == 3) {
        if (cg_battle_actor_read(actors->skills->actors, hit->defender.number, &actor_state) != 1) return -1;
        entry = resource_hit_effects_entry(actors, hit->defender.number, hit->defender.kind, &actor_state);
    }
    cg_battle_entry_effects(entry, &effects);
    status = cg_battle_hit_combination_status(calculated->strike.outcome, last, level,
                                                 entry == NULL ? NULL : &effects, state,
                                                 &hit->hit, injury, flags);
    if (entry != NULL) {
        entry->fields[66] = effects.work_110;
        if (entry == calculated->original.actor.entry) calculated->original.effects.work_110 = effects.work_110;
    }
    return status;
}

int cg_battle_physical_gold_execute_resource(int position, int target,
                                            const cg_battle_gold_execution_context *context,
                                            cg_battle_gold_execution_result *result)
{
    const cg_battle_physical_actor_context *actors;
    const cg_battle_strike_actor *victim;
    cg_battle_actor_state state;
    int attacker;
    int defender;
    int skill = -1;
    int index;
    int status;

    if (context == NULL || context->calculation == NULL || context->gates == NULL ||
        context->notifications == NULL || result == NULL || !valid(context->calculation->actors)) return -1;
    actors = context->calculation->actors;
    memset(result, 0, sizeof(*result));
    result->resource.owner = -1;
    status = cg_battle_physical_attack_allowed(position, target, actors, &attacker, &defender);
    if (status != 1) return status;
    if (cg_battle_physical_calculate(attacker, defender, 0, 0, -1, context->calculation,
                                        &result->calculated) != 1) return -1;
    result->performed = 1;
    victim = result->calculated.strike.defender;
    if (victim != &result->calculated.original.actor && victim != &result->calculated.covered.actor) return -1;
    if (result->calculated.strike.cover_position >= 0) {
        position_count(victim->number, actors, context->calculation->position_values);
        result->code = 2;
    }
    status = cg_battle_physical_gold_apply(&result->calculated, actors, context->gates,
                                            &result->resource, &result->blocked);
    if (status < 0) return -1;
    result->applied = status;
    if (status == 1 && cg_battle_loot_gold_notify(actors->skills->actors->characters, actors->enemies, &result->resource,
                                                context->notifications) != 1) return -1;
    if (result->calculated.strike.outcome == 3) {
        if (cg_battle_actor_read(actors->skills->actors, victim->number, &state) != 1) return -1;
        index = cg_tech_find_index(actors->skills->techs, state.tech[0]);
        if (index >= 0) skill = actors->skills->techs->entries[index].fields[2];
    }
    if (cg_battle_physical_gold_classify(result->calculated.strike.outcome,
            result->calculated.strike.cover_position, skill, result->blocked, result->applied,
            victim->damage.elements.type_state, result->calculated.strike.damage, &result->classification) != 1)
        return -1;
    result->finished = 1;
    return 1;
}

int cg_battle_physical_experience_target(int position, int target,
                                        const cg_battle_physical_calculation_context *context,
                                        int *cover_position, int *defender)
{
    int attacker;
    int victim;
    int selected;
    int covered;
    int status;

    if (context == NULL || !valid(context->actors) || context->cover == NULL ||
        context->cover->battle != context->actors->battle || context->cover->targets != context->actors->targets ||
        context->cover->skills != context->actors->skills || context->position_values == NULL ||
        cover_position == NULL || defender == NULL) return -1;
    *cover_position = *defender = -1;
    status = cg_battle_physical_attack_allowed(position, target, context->actors, &attacker, &victim);
    if (status != 1) return status;
    position_count(victim, context->actors, context->position_values);
    covered = cg_battle_cover_select(context->cover, attacker, victim, -1, &selected);
    if (covered == -2) return -1;
    *defender = victim;
    if (covered >= 0) {
        selected = cg_battle_roster_character(&context->actors->battle->roster, covered,
                                              context->actors->targets->characters);
        if (selected < 0) return -1;
        *cover_position = covered;
        *defender = selected;
        position_count(selected, context->actors, context->position_values);
    }
    return 1;
}

int cg_battle_physical_experience_damage(int position, int target,
                                        const cg_battle_physical_calculation_context *context,
                                        cg_battle_experience_hit_result *result, int *cover_position)
{
    int32_t rate;
    int attacker;
    int defender;
    int status;

    if (context == NULL || !valid(context->actors) || result == NULL || cover_position == NULL) return -1;
    memset(result, 0, sizeof(*result));
    result->target = -1;
    status = cg_battle_physical_experience_target(position, target, context, cover_position, &defender);
    if (status != 1) return status;
    attacker = cg_battle_roster_character(&context->actors->battle->roster, position,
                                            context->actors->targets->characters);
    if (!cg_battle_skill_attack_option(attacker, "AR", context->actors->skills, &rate)) return -1;
    return cg_battle_physical_experience_apply(defender, rate, context->actors, result);
}

static cg_battle_entry *resource_hit_effects_entry(const cg_battle_physical_actor_context *actors,
                                                   int number, int kind, const cg_battle_actor_state *state)
{
    cg_character_pool *characters = actors->skills->actors->characters;
    cg_battle_entry **cached = NULL;
    int slot;

    if (state->side < 0 || state->side > 1) return NULL;
    if (kind == 1) {
        cg_character_runtime *owner = cg_character_pool_get(characters, number);

        if (owner != NULL) cached = &owner->work_820;
    } else if (kind == 3) {
        cg_character_pet_slot *pet = cg_character_pool_pet_by_number(characters, number);

        if (pet != NULL) cached = &pet->work_820;
    } else if ((kind == 2 || kind == 70) &&
               actors->targets->characters->other == cg_battle_enemy_character_read) {
        cg_battle_enemy *enemy = cg_battle_enemy_get(actors->enemies, number);

        if (enemy != NULL) cached = &enemy->work_820;
    } else {
        slot = cg_battle_roster_slot(&actors->battle->roster, number, actors->targets->characters);
        if (slot == 50 + state->side) slot = 10;
        return slot >= 0 && slot < 11 ? &actors->battle->roster.entries[state->side][slot] : NULL;
    }
    if (cached == NULL || *cached == NULL || state->battle != actors->battle->number) return NULL;
    for (slot = 0; slot < 11; ++slot) {
        if (*cached == &actors->battle->roster.entries[state->side][slot]) return *cached;
    }
    *cached = NULL;
    return NULL;
}

int cg_battle_physical_experience_execute_hit(int position, int target,
                                            const cg_battle_experience_execution_context *context,
                                            cg_battle_experience_execution_result *result)
{
    const cg_battle_physical_actor_context *actors;
    cg_battle_character_view view;
    cg_battle_actor_state state;
    cg_battle_entry *entry;
    int32_t rate;
    int attacker;
    int defender;
    int status;

    if (context == NULL || context->calculation == NULL || context->notify == NULL || result == NULL ||
        !valid(context->calculation->actors)) return -1;
    actors = context->calculation->actors;
    memset(result, 0, sizeof(*result));
    result->cover_position = result->resource.target = -1;
    status = cg_battle_physical_experience_target(position, target, context->calculation,
                                                &result->cover_position, &defender);
    if (status != 1) return status;
    attacker = cg_battle_roster_character(&actors->battle->roster, position, actors->targets->characters);
    if (!cg_battle_skill_attack_option(attacker, "AR", actors->skills, &rate) ||
        cg_battle_character_read(actors->targets->characters, defender, &view) != 1 ||
        !cg_level_experience_get(context->levels, context->use_custom_levels, context->maximum_level,
                                view.level, &result->level_experience)) return -1;
    if (cg_battle_physical_experience_apply(defender, rate, actors, &result->resource) != 1) return -1;
    result->performed = 1;
    if (cg_battle_physical_experience_flags(result->cover_position, view.type_state,
                                            result->level_experience, &result->flags) != 1 ||
        context->notify(context->context, actors->battle->number, &result->resource) != 1) return -1;
    if (cg_battle_actor_read(actors->skills->actors, defender, &state) != 1) return -1;
    entry = resource_hit_effects_entry(actors, defender, view.kind, &state);
    if (cg_battle_physical_experience_wake(entry, &result->flags) < 0) return -1;
    result->finished = 1;
    return 1;
}

int cg_battle_physical_self_target(int position, const int *history, int count,
                                    const cg_battle_physical_calculation_context *context,
                                    int *cover_position, int *defender)
{
    cg_battle_actor_state source;
    int number;
    int selected;
    int covered;
    int i;

    if (context == NULL || !valid(context->actors) || context->cover == NULL ||
        context->cover->battle != context->actors->battle || context->cover->targets != context->actors->targets ||
        context->cover->skills != context->actors->skills || context->position_values == NULL ||
        cover_position == NULL || defender == NULL || count > 40 ||
        (count > 0 && history == NULL)) return -1;
    *cover_position = *defender = -1;
    number = cg_battle_roster_character(&context->actors->battle->roster, position,
                                        context->actors->targets->characters);
    if (cg_battle_actor_read(context->actors->skills->actors, number, &source) != 1) return -1;
    *defender = number;
    position_count(number, context->actors, context->position_values);
    covered = cg_battle_cover_select(context->cover, number, number, -1, &selected);
    if (covered == -2) return -1;
    if (covered < 0 || count < 1) return 1;
    for (i = 0; i < count; ++i) {
        if (history[i] == covered) return 1;
    }
    selected = cg_battle_roster_character(&context->actors->battle->roster, covered,
                                          context->actors->targets->characters);
    if (selected < 0) return -1;
    *cover_position = covered;
    *defender = selected;
    position_count(selected, context->actors, context->position_values);
    return 1;
}

int cg_battle_physical_fp_amount(const cg_battle_physical_calculation_result *calculated,
                                    const cg_battle_physical_calculation_context *context, int32_t *amount)
{
    const cg_battle_physical_actor_context *actors;
    const cg_battle_strike_actor *selected;
    cg_battle_status_actor target;
    cg_battle_damage_context damage;
    cg_battle_element_treatments treatments;
    int32_t rate = 0;
    int32_t source_percent;
    int32_t target_percent;
    volatile float scaled;
    int status;

    if (calculated == NULL || context == NULL || context->strike == NULL || amount == NULL) return -1;
    actors = context->actors;
    if (!valid(actors)) return -1;
    selected = calculated->strike.defender;
    if (selected != &calculated->original.actor && selected != &calculated->covered.actor) return -1;
    status = cg_battle_skill_fp_rate(calculated->attacker.actor.number, actors->skills, &rate);
    if (status != 1) return status;
    if (!cg_battle_status_character_read(actors->skills->actors->characters, selected->number, &target) &&
        !cg_battle_enemy_status_read(actors->enemies, selected->number, &target)) return -1;
    treatments.entries = context->strike->treatments;
    treatments.count = context->strike->treatment_count;
    damage = context->strike->damage;
    damage.treatments = &treatments;
    if (!cg_battle_damage_treatment(&calculated->attacker.actor.damage.elements, 14,
                                    &damage, &source_percent) ||
        !cg_battle_damage_treatment(&selected->damage.elements, 16,
                                    &damage, &target_percent)) return -1;
    *amount = cg_battle_skill_fp_damage(target.fp, rate, source_percent, target_percent, selected->weapon_flags);
    scaled = (float)*amount * (context->secondary_factor != NULL ?
                                *context->secondary_factor : context->strike->secondary_factor);
    *amount = scaled >= INT32_MIN && (double)scaled < 2147483648.0 ? (int32_t)scaled : INT32_MIN;
    return 1;
}

int cg_battle_physical_fp_effect(cg_battle_physical_calculation_result *calculated, int32_t amount,
                                    const cg_battle_physical_actor_context *context,
                                    const cg_battle_hit_context *gates, cg_battle_fp_effect_result *result)
{
    cg_battle_physical_actor *selected;
    cg_battle_hit_actor attacker;
    cg_battle_actor_state state;
    cg_battle_entry *entry;
    cg_battle_effects effects = {0};
    int target;
    int barrier;

    if (calculated == NULL || !valid(context) || gates == NULL || gates->barrier == NULL || result == NULL ||
        calculated->strike.outcome < 0 || calculated->strike.outcome > 4) return -1;
    if (calculated->strike.defender == &calculated->original.actor) selected = &calculated->original;
    else if (calculated->strike.defender == &calculated->covered.actor) selected = &calculated->covered;
    else return -1;
    memset(result, 0, sizeof(*result));
    result->resource.target = selected->actor.number;
    result->resource.amount = amount;
    if (calculated->strike.outcome == 3) return 1;
    barrier = gates->barrier(gates->context, calculated->attacker.actor.number, selected->actor.number);
    if (barrier < 0) return -1;
    if (barrier) {
        result->effect = UINT32_C(0x20000000);
        return 1;
    }
    target = selected->actor.number;
    entry = selected->actor.entry;
    if (selected->actor.damage.kind == 1 || selected->actor.damage.kind == 3) {
        if (cg_battle_actor_read(context->skills->actors, target, &state) != 1) return -1;
        entry = resource_hit_effects_entry(context, target, selected->actor.damage.kind, &state);
    }
    cg_battle_entry_effects(entry, &effects);
    result->effect = cg_battle_effects_physics(entry == NULL ? NULL : &effects,
                                                selected->actor.damage.elements.type_state);
    if (result->effect == UINT32_C(0x2000)) {
        if (!hit_read(&calculated->attacker, context, &attacker)) return -1;
        if (attacker.ranged) result->effect = 0;
        else target = attacker.number;
    }
    if (result->effect == UINT32_C(0x2000) || result->effect == UINT32_C(0x4000)) {
        cg_battle_effects_consume(&effects);
        cg_battle_entry_set_effects(entry, &effects);
    } else if (result->effect == UINT32_C(0x8000)) {
        if (selected->effects.effect_parameter < 2) {
            cg_battle_effects_consume(&effects);
            cg_battle_entry_set_effects(entry, &effects);
        } else {
            --selected->effects.effect_parameter;
            effects_write(selected);
        }
    } else if (result->effect == UINT32_C(0x10000000)) amount = 0;
    if (cg_battle_physical_fp_apply(target, amount, context, &result->resource) != 1) return -1;
    result->applied = 1;
    return 1;
}

int cg_battle_physical_fp_execute_resource(int position, int target_position,
                                            const cg_battle_physical_calculation_context *calculation,
                                            const cg_battle_hit_context *gates, cg_battle_fp_execution_result *result)
{
    const cg_battle_physical_actor_context *actors;
    cg_battle_physical_actor *selected;
    int attacker;
    int defender;
    int32_t amount;
    int status;

    if (calculation == NULL || gates == NULL || result == NULL) return -1;
    actors = calculation->actors;
    if (!valid(actors)) return -1;
    memset(result, 0, sizeof(*result));
    status = cg_battle_physical_attack_allowed(position, target_position, actors, &attacker, &defender);
    if (status != 1) return status;
    if (cg_battle_physical_calculate(attacker, defender, 0, 0, -1, calculation, &result->calculated) != 1)
        return -1;
    result->performed = 1;
    if (result->calculated.strike.defender == &result->calculated.original.actor)
        selected = &result->calculated.original;
    else if (result->calculated.strike.defender == &result->calculated.covered.actor)
        selected = &result->calculated.covered;
    else return -1;
    if (result->calculated.strike.cover_position >= 0)
        position_count(selected->actor.number, actors, calculation->position_values);
    status = cg_battle_physical_fp_amount(&result->calculated, calculation, &amount);
    if (status != 1) return -1;
    if (cg_battle_physical_fp_effect(&result->calculated, amount, actors, gates, &result->resource) != 1 ||
        !hit_read(&result->calculated.attacker, actors, &result->hit.attacker) ||
        !hit_read(selected, actors, &result->hit.defender)) return -1;
    result->hit.damage = result->resource.resource.amount;
    result->hit.dodge_rate = result->calculated.strike.dodge_rate;
    result->hit.flags = (int32_t)result->resource.effect;
    result->hit.resolution.outcome = result->calculated.strike.outcome;
    result->hit.resolution.victim = result->resource.effect == UINT32_C(0x2000) ?
                                    &result->hit.attacker : &result->hit.defender;
    if (result->resource.effect == UINT32_C(0x2000)) position_count(attacker, actors, calculation->position_values);
    result->finished = 1;
    return 1;
}

int cg_battle_physical_life_drain_hp(cg_battle_physical_calculation_result *calculated,
                                            const cg_battle_physical_actor_context *context,
                                            const cg_battle_hit_context *gates,
                                            cg_battle_physical_hit_result *result, int32_t *recovered)
{
    cg_battle_physical_actor *selected;
    cg_battle_hit_actor *victim;
    cg_battle_actor_state state;
    cg_battle_entry *entry;
    cg_battle_effects effects = {0};
    physical_hit_context access;
    cg_battle_hit_context hit = {0};
    int32_t rate;
    int32_t limit;
    int32_t reduction;
    int32_t hp;
    int32_t proposed;
    uint32_t raw;
    uint32_t effect;
    double reduced;
    volatile float scaled;
    volatile float combined;
    int barrier;

    if (calculated == NULL || !valid(context) || gates == NULL || gates->barrier == NULL ||
        gates->guard_rate == NULL || result == NULL || recovered == NULL) return -1;
    if (calculated->strike.defender == &calculated->original.actor) selected = &calculated->original;
    else if (calculated->strike.defender == &calculated->covered.actor) selected = &calculated->covered;
    else return -1;
    if (calculated->strike.outcome < 0 || calculated->strike.outcome > 4 ||
        calculated->attacker.actor.number == selected->actor.number) return -1;
    entry = selected->actor.entry;
    if (selected->actor.damage.kind == 1 || selected->actor.damage.kind == 3) {
        if (cg_battle_actor_read(context->skills->actors, selected->actor.number, &state) != 1) return -1;
        entry = resource_hit_effects_entry(context, selected->actor.number, selected->actor.damage.kind, &state);
    }
    cg_battle_entry_effects(entry, &effects);
    effect = cg_battle_effects_physics(entry == NULL ? NULL : &effects,
                                        selected->actor.damage.elements.type_state);
    memset(result, 0, sizeof(*result));
    *recovered = 0;
    if (!hit_read(&calculated->attacker, context, &result->attacker) ||
        !hit_read(selected, context, &result->defender)) return -1;
    result->damage = calculated->strike.damage;
    result->dodge_rate = calculated->strike.dodge_rate;
    result->resolution.outcome = calculated->strike.outcome;
    result->resolution.victim = &result->defender;
    if (calculated->strike.outcome == 3) return 1;
    if (!cg_battle_skill_attack_option(result->attacker.number, "AR:", context->skills, &rate) ||
        !cg_battle_skill_attack_option(result->attacker.number, "CH:", context->skills, &limit)) return -1;
    if (result->damage < 0) {
        *recovered = rate;
        return 1;
    }
    barrier = gates->barrier(gates->context, result->attacker.number, result->defender.number);
    if (barrier < 0) return -1;
    if (barrier) {
        result->flags = INT32_C(0x20000000);
        *recovered = rate;
        return 1;
    }
    victim = &result->defender;
    if (effect == UINT32_C(0x2000) &&
        (result->attacker.ranged || result->attacker.action == 18 || result->attacker.action == 4000)) effect = 0;
    if (effect == UINT32_C(0x2000) || effect == UINT32_C(0x4000)) {
        scaled = (float)((double)selected->effects.effect_parameter * 0.01);
        scaled *= (float)result->damage;
        scaled += (float)result->damage;
        result->damage = scaled >= INT32_MIN && (double)scaled < 2147483648.0 ? (int32_t)scaled : INT32_MIN;
        if (effect == UINT32_C(0x2000)) {
            raw = (uint32_t)result->attacker.hp - (uint32_t)result->damage;
            proposed = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
            victim = &result->attacker;
        } else {
            combined = (float)result->defender.hp + scaled;
            proposed = combined >= INT32_MIN && (double)combined < 2147483648.0 ? (int32_t)combined : INT32_MIN;
            if (!cg_battle_skill_life_drain(result->damage, result->defender.hp, result->attacker.hp,
                                            result->attacker.maximum_hp, rate, limit, recovered, &hp)) return -1;
        }
        cg_battle_effects_consume(&effects);
        cg_battle_entry_set_effects(entry, &effects);
        result->flags = (int32_t)effect;
        goto finish;
    }
    if (effect == UINT32_C(0x10000000)) {
        result->damage = 0;
        result->flags = INT32_C(0x10000000);
        proposed = result->defender.hp;
        goto finish;
    }
    if (effect == UINT32_C(0x8000)) {
        if (selected->effects.effect_parameter < 2) {
            cg_battle_effects_consume(&effects);
            cg_battle_entry_set_effects(entry, &effects);
        } else {
            --selected->effects.effect_parameter;
            effects_write(selected);
        }
        result->flags = INT32_C(0x8000);
        proposed = result->defender.hp;
        goto finish;
    }
    if (result->defender.action == 43 && result->attacker.action != 22 &&
        entry != NULL && cg_battle_effects_can_act(&effects) &&
        effects.work_11c < 1) {
        if (!gates->guard_rate(gates->context, result->defender.number, &reduction)) return -1;
        reduced = (double)reduction * -0.01 * (double)result->damage + (double)result->damage;
        result->damage = reduced >= INT32_MIN && reduced < 2147483648.0 ? (int32_t)reduced : INT32_MIN;
        if (result->damage < 1) result->damage = 1;
        result->flags = INT32_C(0x400);
    }
    if (!cg_battle_skill_life_drain(result->damage, result->defender.hp, result->attacker.hp,
                                    result->attacker.maximum_hp, rate, limit, recovered, &hp)) return -1;
    raw = (uint32_t)result->defender.hp - (uint32_t)result->damage;
    proposed = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
    result->attacker.hp = hp;
finish:
    access.actors = context;
    access.gates = gates;
    access.synchronized = NULL;
    hit.synchronize = hit_synchronize;
    hit.context = &access;
    if (effect == 0) hit_synchronize(&access, &result->attacker);
    result->hit_result = cg_battle_hit_life_drain_finish(victim, proposed, result->damage, &hit);
    if (victim->kind == 1 || victim->kind == 3) {
        if (!cg_battle_hit_character_write(context->skills->actors->characters, victim)) return -1;
    } else if (!cg_battle_enemy_hit_write(context->enemies, victim)) return -1;
    result->resolution.outcome = calculated->strike.outcome;
    result->resolution.victim = victim;
    return result->hit_result < 0 ? -1 : 1;
}

int cg_battle_physical_life_drain_flags(const cg_battle_physical_calculation_result *calculated,
                                        const cg_battle_physical_calculation_context *context, uint32_t *flags)
{
    const cg_battle_strike_actor *selected;
    int32_t rate;

    if (calculated == NULL || context == NULL || context->tribes == NULL || flags == NULL ||
        calculated->strike.outcome < 0 || calculated->strike.outcome > 4) return -1;
    selected = calculated->strike.defender;
    if (selected != &calculated->original.actor && selected != &calculated->covered.actor) return -1;
    *flags = calculated->strike.cover_position >= 0 ? UINT32_C(0x200) : 0;
    if (calculated->strike.outcome == 3) return 1;
    if (!cg_battle_equipment_tribe_rate(context->tribes, &calculated->attacker.actor, selected, &rate)) return -1;
    if (rate > 0) *flags |= UINT32_C(0x40000000);
    else if (rate < 0) *flags |= UINT32_C(0x80000000);
    return 1;
}

static int physical_resource_status(const cg_battle_physical_calculation_result *calculated,
                                        cg_battle_physical_hit_result *hit,
                                        const cg_battle_physical_actor_context *context,
                                        const cg_battle_injury_context *injury, uint32_t *flags, int *code,
                                        int piercing, int secondary)
{
    const cg_battle_strike_actor *selected;
    cg_battle_hit_actor *victim;
    cg_battle_actor_state state;
    cg_battle_entry *entry;
    int source;
    int index;
    int skill = -1;
    int injured;
    int wake;
    int saved_code;
    uint32_t effect;

    if (calculated == NULL || hit == NULL || !valid(context) || injury == NULL ||
        injury->battle != context->battle || injury->characters != context->targets->characters ||
        flags == NULL || code == NULL || calculated->strike.outcome < 0 || calculated->strike.outcome > 4)
        return -1;
    selected = calculated->strike.defender;
    if (selected != &calculated->original.actor && selected != &calculated->covered.actor) return -1;
    if (hit->attacker.number != calculated->attacker.actor.number || hit->defender.number != selected->number)
        return -1;
    saved_code = piercing && secondary ? *code : 0;
    *flags = (*flags & UINT32_C(0xc0000000)) |
                (calculated->strike.cover_position >= 0 ? UINT32_C(0x200) : 0);
    *code = calculated->strike.cover_position >= 0 ? 2 : 0;
    effect = calculated->strike.outcome == 3 ? 0 : (uint32_t)hit->flags;
    victim = effect == UINT32_C(0x2000) ? &hit->attacker : &hit->defender;
    source = victim == &hit->attacker ? hit->defender.number : hit->attacker.number;
    entry = victim == &hit->attacker ? calculated->attacker.actor.entry : selected->entry;
    if (calculated->strike.outcome == 3) {
        if (cg_battle_actor_read(context->skills->actors, hit->defender.number, &state) != 1) return -1;
        index = cg_tech_find_index(context->skills->techs, state.tech[0]);
        if (index >= 0) skill = context->skills->techs->entries[index].fields[2];
        *flags |= skill == 9 ? UINT32_C(0x100) : skill == 115 ? UINT32_C(0x8000008) : 8u;
        wake = 1;
    } else {
        *flags |= effect | (calculated->strike.outcome == 1 ? 2u : 1u);
        if (calculated->strike.outcome == 1 && effect != UINT32_C(0x10000000) &&
            effect != UINT32_C(0x20000000) && victim->hp <= victim->maximum_hp / 4) {
            injured = cg_battle_injury_apply(victim->number, source, 0, 0, injury);
            if (injured == -2) return -1;
            if (injured != -1) *flags |= UINT32_C(0x200000);
        }
        wake = effect != UINT32_C(0x10000000) && effect != UINT32_C(0x20000000) &&
                effect != UINT32_C(0x2000) && effect != UINT32_C(0x4000) && effect != UINT32_C(0x8000);
    }
    if (piercing && hit->damage < 1) wake = 0;
    if (cg_battle_actor_read(context->skills->actors, victim->number, &state) != 1) return -1;
    if (!piercing && (victim->kind == 1 || victim->kind == 3))
        entry = resource_hit_effects_entry(context, victim->number, victim->kind, &state);
    if (cg_battle_physical_gold_status(state.action[0], entry, wake, flags, code) < 0) return -1;
    if (piercing && secondary) *code = saved_code;
    hit->resolution.victim = victim;
    hit->resolution.status_flags = *flags;
    return 1;
}

int cg_battle_physical_life_drain_status(const cg_battle_physical_calculation_result *calculated,
                                        cg_battle_physical_hit_result *hit,
                                        const cg_battle_physical_actor_context *context,
                                        const cg_battle_injury_context *injury, uint32_t *flags, int *code)
{
    return physical_resource_status(calculated, hit, context, injury, flags, code, 0, 0);
}

int cg_battle_physical_pierce_status(const cg_battle_physical_calculation_result *calculated,
                                    cg_battle_physical_hit_result *hit, int secondary,
                                    const cg_battle_physical_actor_context *context,
                                    const cg_battle_injury_context *injury, uint32_t *flags, int *code)
{
    return physical_resource_status(calculated, hit, context, injury, flags, code, 1, secondary);
}

static int physical_apply_hp(cg_battle_physical_calculation_result *calculated, int mode,
                                int32_t flags, int preserve_sleep, int32_t position_values[20],
                                const cg_battle_physical_actor_context *context,
                                const cg_battle_hit_context *gates, const cg_battle_injury_context *injury,
                                cg_battle_physical_hit_result *result, int dummy_enabled)
{
    cg_battle_physical_actor *selected;
    cg_battle_hit_actor *changed;
    cg_battle_actor_state state;
    cg_battle_entry *entry;
    cg_battle_effects cached_effects = {0};
    cg_battle_hit_context hit = {0};
    physical_hit_context access;
    int dummy;

    if (!valid(context) || calculated == NULL || result == NULL || gates == NULL || position_values == NULL ||
        gates->barrier == NULL || gates->guard_rate == NULL || (dummy_enabled && gates->dummy_doll == NULL) ||
        injury == NULL || injury->battle != context->battle || injury->characters != context->targets->characters)
        return -1;
    if (calculated->strike.outcome < 0 || calculated->strike.outcome > 4) return -1;
    if (calculated->strike.defender == &calculated->original.actor) selected = &calculated->original;
    else if (calculated->strike.defender == &calculated->covered.actor) selected = &calculated->covered;
    else return -1;
    if (calculated->attacker.actor.number == selected->actor.number) return -1;
    memset(result, 0, sizeof(*result));
    result->original_status_entry = calculated->original.actor.entry;
    if ((calculated->original.actor.damage.kind >= 1 && calculated->original.actor.damage.kind <= 3) ||
        calculated->original.actor.damage.kind == 70) {
        if (cg_battle_actor_read(context->skills->actors, calculated->original.actor.number, &state) != 1)
            return -1;
        result->original_status_entry = resource_hit_effects_entry(context, calculated->original.actor.number,
                                                    calculated->original.actor.damage.kind, &state);
    }
    dummy = dummy_enabled ? gates->dummy_doll(gates->context, calculated->original.actor.number,
                                            calculated->strike.damage, 1) : 0;
    if (dummy < 0) return -1;
    entry = result->original_status_entry;
    if ((dummy & 1) != 0 && entry != NULL) {
        entry->fields[61] = entry->fields[61] == INT32_MAX ? INT32_MIN : entry->fields[61] + 1;
        if (entry == calculated->original.actor.entry)
            calculated->original.effects.physics_nullify = entry->fields[61];
        if (entry == selected->actor.entry)
            selected->effects.physics_nullify = entry->fields[61];
    }
    if (!hit_read(&calculated->attacker, context, &result->attacker) ||
        !hit_read(selected, context, &result->defender)) return -1;
    entry = selected->actor.entry;
    if (selected == &calculated->original) entry = result->original_status_entry;
    else if ((result->defender.kind >= 1 && result->defender.kind <= 3) || result->defender.kind == 70) {
        if (cg_battle_actor_read(context->skills->actors, result->defender.number, &state) != 1) return -1;
        entry = resource_hit_effects_entry(context, result->defender.number, result->defender.kind, &state);
    }
    access.actors = context;
    access.gates = gates;
    access.synchronized = NULL;
    hit.barrier = hit_barrier;
    hit.guard_rate = hit_guard;
    hit.synchronize = hit_synchronize;
    hit.context = &access;
    result->damage = calculated->strike.damage;
    result->dodge_rate = calculated->strike.dodge_rate;
    result->flags = flags;
    result->resolution.outcome = calculated->strike.outcome;
    result->resolution.preserve_sleep = preserve_sleep;
    result->resolution.original_effects = calculated->original.actor.entry == NULL ? NULL : &calculated->original.effects;
    result->resolution.injury = injury;
    if (selected == &calculated->covered) position_count(selected->actor.number, context, position_values);
    if (result->resolution.outcome != 3) {
        if (entry != selected->actor.entry) {
            cg_battle_entry_effects(entry, &cached_effects);
            result->defender.effects = entry == NULL ? NULL : &cached_effects;
            hit.physical_effect_parameter = &selected->effects.effect_parameter;
        }
        result->hit_result = cg_battle_hit_physical(&result->attacker, &result->defender, &result->damage,
                                                    &result->flags, mode, &hit);
        if (entry != selected->actor.entry) {
            cg_battle_entry_set_effects(entry, &cached_effects);
            result->defender.effects = selected->actor.entry == NULL ? NULL : &selected->effects;
        }
    }
    if (access.synchronized != NULL) {
        changed = access.synchronized;
        if (changed->kind == 1 || changed->kind == 3) {
            if (!cg_battle_hit_character_write(context->skills->actors->characters, changed)) return -1;
        }
        else if (!cg_battle_enemy_hit_write(context->enemies, changed)) return -1;
    }
    if (result->hit_result >= 0) {
        if (flags != -3 && result->flags == INT32_C(0x2000) && !result->attacker.ranged &&
            result->attacker.action != 4000 && result->attacker.action != 18)
            position_count(result->attacker.number, context, position_values);
    }
    result->resolution.victim = result->flags == INT32_C(0x2000) ? &result->attacker : &result->defender;
    effects_write(&calculated->attacker);
    effects_write(&calculated->original);
    if (selected != &calculated->original) effects_write(selected);
    return result->hit_result < 0 ? -1 : 1;
}

int cg_battle_physical_apply_hp(cg_battle_physical_calculation_result *calculated, int mode,
                                int32_t flags, int preserve_sleep, int32_t position_values[20],
                                const cg_battle_physical_actor_context *context,
                                const cg_battle_hit_context *gates, const cg_battle_injury_context *injury,
                                cg_battle_physical_hit_result *result)
{
    return physical_apply_hp(calculated, mode, flags, preserve_sleep, position_values,
                                context, gates, injury, result, 1);
}

int cg_battle_physical_pierce_hp(cg_battle_physical_calculation_result *calculated, int secondary,
                                const cg_battle_physical_calculation_context *context,
                                const cg_battle_hit_context *gates, const cg_battle_injury_context *injury,
                                cg_battle_physical_hit_result *result)
{
    if (context == NULL) return -1;
    return physical_apply_hp(calculated, 0, secondary ? -3 : 0, 0, context->position_values,
                                context->actors, gates, injury, result, 0);
}

int cg_battle_physical_riding_hit(int position, int target,
                                     const cg_battle_physical_hit_execution_context *context,
                                     cg_battle_riding_hit_result *result)
{
    const cg_battle_physical_calculation_context *calculation;
    const cg_battle_physical_actor_context *actors;
    cg_battle_character_view view;
    cg_battle_actor_state defender;
    int32_t comparison = 0;
    int attacker;
    int victim;
    int skill = -1;
    int index;

    if (context == NULL || context->calculation == NULL || result == NULL) return -1;
    calculation = context->calculation;
    actors = calculation->actors;
    if (!valid(actors)) return -1;
    memset(result, 0, sizeof(*result));
    attacker = cg_battle_roster_character(&actors->battle->roster, position, actors->targets->characters);
    victim = cg_battle_roster_character(&actors->battle->roster, target, actors->targets->characters);
    if (cg_battle_character_read(actors->targets->characters, victim, &view) != 1 ||
        (view.flags & UINT32_C(1)) != 0 || view.state == 5) return 0;
    if (physical_calculate(attacker, victim, 0, 0, -1, calculation, &result->calculated, 0) != 1 ||
        physical_apply_hp(&result->calculated, 0, 0, 0, calculation->position_values, actors,
            context->gates, context->injury, &result->hit, 0) != 1) return -1;
    result->performed = 1;
    if (result->calculated.strike.outcome == 3) {
        if (cg_battle_actor_read(actors->skills->actors, victim, &defender) != 1) return -1;
        index = cg_tech_find_index(actors->skills->techs, defender.tech[0]);
        if (index >= 0) skill = actors->skills->techs->entries[index].fields[2];
    } else if (!cg_battle_equipment_tribe_rate(calculation->tribes, &result->calculated.attacker.actor,
        &result->calculated.original.actor, &comparison)) return -1;
    return cg_battle_physical_riding_classify(result->calculated.strike.outcome, skill, comparison,
        result->hit.flags, result->hit.damage, &result->classification);
}

int cg_battle_physical_riding_status(const cg_battle_physical_hit_execution_context *context,
                                        cg_battle_riding_hit_result *result)
{
    const cg_battle_physical_actor_context *actors;
    cg_battle_physical_actor *target;
    cg_battle_hit_actor current;
    int injured;

    if (context == NULL || context->calculation == NULL || result == NULL ||
        !valid(context->calculation->actors) || context->injury == NULL) return -1;
    actors = context->calculation->actors;
    if (context->injury->battle != actors->battle || context->injury->characters != actors->targets->characters)
        return -1;
    if (!result->performed) return 0;
    target = &result->calculated.original;
    if (result->classification.critical_injury) {
        if (!hit_read(target, actors, &current)) return -1;
        if (current.hp <= current.maximum_hp / 4) {
            injured = cg_battle_injury_apply(current.number, result->calculated.attacker.actor.number,
                0, 0, context->injury);
            if (injured == -2) return -1;
            if (injured != -1) result->classification.flags |= UINT32_C(0x200000);
        }
    }
    if (result->classification.wake && target->actor.entry != NULL && target->actor.entry->fields[66] > 0) {
        target->actor.entry->fields[66] = 0;
        target->effects.work_110 = 0;
        result->classification.flags |= UINT32_C(0x100000);
    }
    return 1;
}

int cg_battle_physical_apply_status(cg_battle_physical_calculation_result *calculated,
                                    cg_battle_physical_hit_result *result)
{
    cg_battle_physical_actor *selected;
    cg_battle_effects cached = {0};
    cg_battle_effects *original;
    cg_battle_entry *entry;
    int status;

    if (calculated == NULL || result == NULL || result->hit_result < 0) return -1;
    if (calculated->strike.defender == &calculated->original.actor) selected = &calculated->original;
    else if (calculated->strike.defender == &calculated->covered.actor) selected = &calculated->covered;
    else return -1;
    if (result->attacker.number != calculated->attacker.actor.number ||
        result->defender.number != selected->actor.number ||
        result->resolution.original_effects != (calculated->original.actor.entry == NULL ? NULL :
                                                &calculated->original.effects)) return -1;
    entry = result->original_status_entry;
    original = result->resolution.original_effects;
    if (entry != calculated->original.actor.entry) {
        cg_battle_entry_effects(entry, &cached);
        result->resolution.original_effects = entry == NULL ? NULL : &cached;
    }
    status = cg_battle_hit_physical_status(&result->attacker, &result->defender, result->damage,
                                            result->flags, &result->resolution);
    result->resolution.original_effects = original;
    effects_write(&calculated->attacker);
    effects_write(&calculated->original);
    if (selected != &calculated->original) effects_write(selected);
    if (entry != NULL && entry != calculated->original.actor.entry &&
        (result->resolution.status_flags & UINT32_C(0x100000)) != 0) entry->fields[66] = 0;
    return status < 0 ? -1 : 1;
}

int cg_battle_physical_apply(cg_battle_physical_calculation_result *calculated, int mode,
                                int32_t flags, int preserve_sleep, int32_t position_values[20],
                                const cg_battle_physical_actor_context *context,
                                const cg_battle_hit_context *gates, const cg_battle_injury_context *injury,
                                cg_battle_physical_hit_result *result)
{
    if (cg_battle_physical_apply_hp(calculated, mode, flags, preserve_sleep, position_values,
                                    context, gates, injury, result) != 1) return -1;
    return cg_battle_physical_apply_status(calculated, result);
}

int cg_battle_physical_fp_resolve(int position, int target_position,
                                    const cg_battle_physical_hit_execution_context *context,
                                    cg_battle_fp_execution_result *result)
{
    const cg_battle_physical_actor_context *actors;
    int status;

    if (context == NULL || context->calculation == NULL || context->message == NULL || result == NULL) return -1;
    actors = context->calculation->actors;
    if (!valid(actors)) return -1;
    status = cg_battle_physical_fp_execute_resource(position, target_position, context->calculation,
                                                    context->gates, result);
    if (status != 1) return status;
    result->finished = 0;
    if (context->message(context->context, actors->battle->number, &result->hit) != 1 ||
        cg_battle_physical_life_drain_status(&result->calculated, &result->hit, actors, context->injury,
                                            &result->flags, &result->code) != 1) return -1;
    result->finished = 1;
    return 1;
}

int cg_battle_physical_pierce_resolve(int position, int target, int original_target, int secondary, int code,
                                        const cg_battle_physical_resolution_context *context,
                                        cg_battle_pierce_resolution_result *result)
{
    const cg_battle_physical_hit_execution_context *execution;
    const cg_battle_physical_calculation_context *calculation;
    const cg_battle_physical_actor_context *actors;
    int attacker;
    int defender;
    int status;

    if (context == NULL || context->hit == NULL || context->hit->calculation == NULL ||
        context->hit->message == NULL || result == NULL) return -1;
    execution = context->hit;
    calculation = execution->calculation;
    actors = calculation->actors;
    if (!valid(actors)) return -1;
    memset(result, 0, sizeof(*result));
    result->code = code;
    status = cg_battle_physical_attack_allowed(position, target, actors, &attacker, &defender);
    if (status != 1) return status;
    if (cg_battle_physical_pierce_calculate(attacker, defender, calculation, &result->calculated) != 1) return -1;
    if (result->calculated.strike.cover_position >= 0 &&
        result->calculated.strike.cover_position == original_target) {
        result->code = 2;
        result->intercepted = result->finished = 1;
        actors->battle->work_70 = -1;
        return 1;
    }
    result->performed = 1;
    if (cg_battle_physical_pierce_hp(&result->calculated, secondary, calculation, execution->gates,
                                    execution->injury, &result->hit) != 1 ||
        cg_battle_physical_life_drain_flags(&result->calculated, calculation, &result->flags) != 1 ||
        execution->message(execution->context, actors->battle->number, &result->hit) != 1 ||
        cg_battle_physical_pierce_status(&result->calculated, &result->hit, secondary, actors, execution->injury,
                                        &result->flags, &result->code) != 1) return -1;
    if (cg_battle_physical_pierce_settle(&result->hit, result->flags, actors, context->death,
                                        context->notifications, &result->death) < 0) return -1;
    result->flags = result->death.flags;
    result->finished = 1;
    return 1;
}

int cg_battle_physical_life_drain_resolve(int position, int target_position,
                                            const cg_battle_physical_resolution_context *context,
                                            cg_battle_life_drain_resolution_result *result)
{
    const cg_battle_physical_hit_execution_context *execution;
    const cg_battle_physical_calculation_context *calculation;
    const cg_battle_physical_actor_context *actors;
    int attacker;
    int defender;
    int status;

    if (context == NULL || context->hit == NULL || context->hit->calculation == NULL || result == NULL ||
        context->hit->message == NULL) return -1;
    execution = context->hit;
    calculation = execution->calculation;
    actors = calculation->actors;
    if (!valid(actors)) return -1;
    memset(result, 0, sizeof(*result));
    status = cg_battle_physical_attack_allowed(position, target_position, actors, &attacker, &defender);
    if (status != 1) return status;
    if (cg_battle_physical_calculate(attacker, defender, 0, 0, -1, calculation, &result->calculated) != 1)
        return -1;
    result->performed = 1;
    if (result->calculated.strike.cover_position >= 0)
        position_count(result->calculated.strike.defender->number, actors, calculation->position_values);
    if (cg_battle_physical_life_drain_hp(&result->calculated, actors, execution->gates,
                                        &result->hit, &result->recovered) != 1) return -1;
    if (result->hit.flags == INT32_C(0x2000)) position_count(attacker, actors, calculation->position_values);
    if (cg_battle_physical_life_drain_flags(&result->calculated, calculation, &result->flags) != 1 ||
        execution->message(execution->context, actors->battle->number, &result->hit) != 1 ||
        cg_battle_physical_life_drain_status(&result->calculated, &result->hit, actors, execution->injury,
                                            &result->flags, &result->code) != 1) return -1;
    if (cg_battle_physical_settle(&result->hit, result->flags, actors, context->death,
                                    context->notifications, &result->death) < 0) return -1;
    result->flags = result->death.flags;
    if ((result->flags & UINT32_C(0x800000)) != 0) result->code = 3;
    result->finished = 1;
    return 1;
}

int cg_battle_physical_execute_hit(int position, int target_position,
                                    const cg_battle_physical_hit_execution_context *context,
                                    int32_t *scratch, cg_battle_physical_hit_execution_result *result)
{
    const cg_battle_physical_calculation_context *calculation;
    const cg_battle_physical_actor_context *actors;
    int attacker;
    int defender;
    int status;

    if (context == NULL || context->calculation == NULL || result == NULL || scratch == NULL ||
        context->message == NULL || context->application == NULL) return -1;
    calculation = context->calculation;
    actors = calculation->actors;
    if (!valid(actors) || context->application->skills != actors->skills) return -1;
    memset(result, 0, sizeof(*result));
    status = cg_battle_physical_attack_allowed(position, target_position, actors, &attacker, &defender);
    if (status != 1) return status;
    if (cg_battle_physical_calculate(attacker, defender, 0, 0, -1, calculation, &result->calculated) != 1)
        return -1;
    result->performed = 1;
    if (cg_battle_physical_projectile_prepare(&result->calculated, context->tactics, actors,
                                                context->application, scratch, &result->projectile) < 0) return -1;
    if (cg_battle_physical_apply_hp(&result->calculated, 0, 0, result->projectile.preserve_sleep,
                                    calculation->position_values, actors, context->gates, context->injury,
                                    &result->hit) != 1) return -1;
    if (context->message(context->context, actors->battle->number, &result->hit) != 1) return -1;
    if (cg_battle_physical_apply_status(&result->calculated, &result->hit) != 1 ||
        cg_battle_physical_result_flags(&result->calculated, &result->hit, calculation, &result->flags) != 1)
        return -1;
    result->finished = 1;
    return 1;
}

int cg_battle_physical_resolve_hit(cg_battle_physical_hit_execution_result *hit,
                                    const cg_battle_physical_resolution_context *context,
                                    int32_t *scratch, cg_battle_physical_death_result *death)
{
    const cg_battle_physical_hit_execution_context *execution;
    const cg_battle_physical_actor_context *actors;
    cg_battle_physical_actor *target;

    if (context == NULL || context->hit == NULL || context->hit->calculation == NULL ||
        hit == NULL || !hit->finished || !hit->performed || scratch == NULL || death == NULL) return -1;
    execution = context->hit;
    actors = execution->calculation->actors;
    if (!valid(actors) || execution->application == NULL || execution->application->skills != actors->skills)
        return -1;
    if (hit->hit.resolution.victim == &hit->hit.attacker) target = &hit->calculated.attacker;
    else if (hit->hit.resolution.victim == &hit->hit.defender) {
        if (hit->calculated.strike.defender == &hit->calculated.original.actor) target = &hit->calculated.original;
        else if (hit->calculated.strike.defender == &hit->calculated.covered.actor) target = &hit->calculated.covered;
        else return -1;
    }
    else return -1;
    if (cg_battle_physical_settle(&hit->hit, hit->flags, actors, context->death, context->notifications, death) < 0)
        return -1;
    if (cg_battle_physical_status_attack(target->actor.number, target->actor.entry, &hit->hit, context->weather,
                                            execution->tactics, actors, execution->application, scratch,
                                            &death->flags) < 0) return -1;
    if (cg_battle_physical_provoke_hit(target->actor.number, &hit->hit, actors, scratch) < 0) return -1;
    if (cg_battle_physical_panic_hit(target->actor.number, target->actor.entry, &hit->hit, execution->tactics,
                                    actors, execution->application, scratch, &death->flags, &hit->extra_value) < 0)
        return -1;
    return 1;
}

int cg_battle_physical_collateral_apply(cg_battle_physical_calculation_result *calculated,
                                        const cg_battle_physical_actor_context *context,
                                        const cg_battle_hit_context *gates, const cg_battle_injury_context *injury,
                                        cg_battle_physical_hit_result *result)
{
    cg_battle_hit_context hit = {0};
    physical_hit_context access;
    cg_battle_hit_actor *changed;
    cg_battle_actor_state state;
    cg_battle_entry *entry;

    if (!valid(context) || calculated == NULL || result == NULL || gates == NULL ||
        gates->barrier == NULL || gates->guard_rate == NULL || injury == NULL ||
        injury->battle != context->battle || injury->characters != context->targets->characters ||
        calculated->strike.defender != &calculated->original.actor ||
        calculated->strike.outcome < 0 || calculated->strike.outcome > 1) return -1;
    memset(result, 0, sizeof(*result));
    if (!hit_read(&calculated->attacker, context, &result->attacker) ||
        !hit_read(&calculated->original, context, &result->defender)) return -1;
    entry = calculated->original.actor.entry;
    if ((result->defender.kind >= 1 && result->defender.kind <= 3) || result->defender.kind == 70) {
        if (cg_battle_actor_read(context->skills->actors, result->defender.number, &state) != 1) return -1;
        entry = resource_hit_effects_entry(context, result->defender.number, result->defender.kind, &state);
        if (entry != calculated->original.actor.entry) {
            if (calculated->original.actor.entry != NULL)
                hit.physical_effect_parameter = &calculated->original.actor.entry->fields[7];
            cg_battle_entry_effects(entry, &calculated->original.effects);
            result->defender.effects = entry == NULL ? NULL : &calculated->original.effects;
        }
    }
    if (result->attacker.number == result->defender.number)
        result->attacker.effects = result->defender.effects;
    access.actors = context;
    access.gates = gates;
    access.synchronized = NULL;
    hit.barrier = hit_barrier;
    hit.guard_rate = hit_guard;
    hit.synchronize = hit_synchronize;
    hit.context = &access;
    result->damage = calculated->strike.damage;
    result->dodge_rate = calculated->strike.dodge_rate;
    result->resolution.outcome = calculated->strike.outcome;
    result->resolution.injury = injury;
    result->resolution.victim = &result->defender;
    result->hit_result = cg_battle_hit_physical(&result->attacker, &result->defender, &result->damage,
                                                &result->flags, 0, &hit);
    if (access.synchronized != NULL) {
        changed = access.synchronized;
        if (changed->kind == 1 || changed->kind == 3) {
            if (!cg_battle_hit_character_write(context->skills->actors->characters, changed)) return -1;
        }
        else if (!cg_battle_enemy_hit_write(context->enemies, changed)) return -1;
        if (result->attacker.number == result->defender.number) {
            if (changed == &result->attacker) result->defender = *changed;
            else result->attacker = *changed;
        }
    }
    if (result->attacker.number != result->defender.number) effects_write(&calculated->attacker);
    cg_battle_entry_set_effects(entry, &calculated->original.effects);
    return result->hit_result < 0 ? -1 : 1;
}

int cg_battle_physical_collateral_injury(cg_battle_physical_hit_result *hit)
{
    int status;

    if (hit == NULL || hit->hit_result < 0 || hit->resolution.victim != &hit->defender ||
        hit->resolution.outcome < 0 || hit->resolution.outcome > 1) return -1;
    if (hit->resolution.outcome != 1 || hit->flags == INT32_C(0x10000000) ||
        hit->flags == INT32_C(0x20000000) || hit->defender.hp > hit->defender.maximum_hp / 4) return 0;
    status = cg_battle_injury_apply(hit->defender.number, hit->attacker.number, 0, 0, hit->resolution.injury);
    if (status == -2) return -1;
    if (status != -1) hit->resolution.status_flags |= UINT32_C(0x200000);
    return status == -1 ? 0 : 1;
}

int cg_battle_physical_counter_apply(cg_battle_physical_calculation_result *calculated,
                                        const cg_battle_physical_actor_context *context,
                                        const cg_battle_hit_context *gates,
                                        const cg_battle_injury_context *injury,
                                        cg_battle_physical_hit_result *result)
{
    cg_battle_hit_context hit = {0};
    physical_hit_context access;
    cg_battle_hit_actor *changed;
    cg_battle_actor_state state;
    cg_battle_entry *entry;
    int injured;

    if (!valid(context) || calculated == NULL || result == NULL || gates == NULL ||
        gates->barrier == NULL || gates->guard_rate == NULL || injury == NULL ||
        injury->battle != context->battle || injury->characters != context->targets->characters ||
        calculated->strike.defender != &calculated->original.actor ||
        calculated->strike.outcome < 0 || calculated->strike.outcome > 4) return -1;
    memset(result, 0, sizeof(*result));
    if (!hit_read(&calculated->attacker, context, &result->attacker) ||
        !hit_read(&calculated->original, context, &result->defender)) return -1;
    entry = calculated->original.actor.entry;
    if ((result->defender.kind >= 1 && result->defender.kind <= 3) || result->defender.kind == 70) {
        if (cg_battle_actor_read(context->skills->actors, result->defender.number, &state) != 1) return -1;
        entry = resource_hit_effects_entry(context, result->defender.number, result->defender.kind, &state);
        if (entry != calculated->original.actor.entry) {
            if (calculated->original.actor.entry != NULL)
                hit.physical_effect_parameter = &calculated->original.actor.entry->fields[7];
            cg_battle_entry_effects(entry, &calculated->original.effects);
            result->defender.effects = entry == NULL ? NULL : &calculated->original.effects;
        }
    }
    access.actors = context;
    access.gates = gates;
    access.synchronized = NULL;
    hit.barrier = hit_barrier;
    hit.guard_rate = hit_guard;
    hit.synchronize = hit_synchronize;
    hit.context = &access;
    result->damage = calculated->strike.damage;
    result->dodge_rate = calculated->strike.dodge_rate;
    result->resolution.outcome = calculated->strike.outcome;
    result->resolution.injury = injury;
    result->hit_result = cg_battle_hit_physical(&result->attacker, &result->defender, &result->damage,
                                                &result->flags, 1, &hit);
    if (result->hit_result < 0) return -1;
    if (access.synchronized != NULL) {
        changed = access.synchronized;
        if (changed->kind == 1 || changed->kind == 3) {
            if (!cg_battle_hit_character_write(context->skills->actors->characters, changed)) return -1;
        }
        else if (!cg_battle_enemy_hit_write(context->enemies, changed)) return -1;
    }
    effects_write(&calculated->attacker);
    cg_battle_entry_set_effects(entry, &calculated->original.effects);
    result->resolution.victim = result->flags == INT32_C(0x2000) ? &result->attacker : &result->defender;
    if (result->resolution.outcome == 2) return 0;
    if (result->resolution.outcome == 1 && result->flags != INT32_C(0x10000000) &&
        result->flags != INT32_C(0x20000000) &&
        result->resolution.victim->hp <= result->resolution.victim->maximum_hp / 4) {
        injured = cg_battle_injury_apply(result->resolution.victim->number, result->attacker.number, 0, 0, injury);
        if (injured == -2) return -1;
        if (injured != -1) result->resolution.status_flags |= UINT32_C(0x200000);
    }
    return 1;
}

int cg_battle_physical_counter_flags(const cg_battle_physical_calculation_result *calculated,
                                        const cg_battle_physical_hit_result *hit,
                                        const cg_battle_physical_calculation_context *context, uint32_t *flags)
{
    uint32_t result = 0;
    int32_t rate;
    int effect;

    if (context == NULL || !valid(context->actors) || context->tribes == NULL || calculated == NULL ||
        hit == NULL || flags == NULL || hit->hit_result < 0 || calculated->strike.outcome < 0 ||
        calculated->strike.outcome > 4 || calculated->strike.defender != &calculated->original.actor ||
        hit->attacker.number != calculated->attacker.actor.number ||
        hit->defender.number != calculated->original.actor.number ||
        context->tribes->characters != context->actors->skills->actors->characters) return -1;
    if (calculated->strike.outcome == 2) return 0;
    if (!cg_battle_equipment_tribe_rate(context->tribes, &calculated->attacker.actor,
                                        &calculated->original.actor, &rate)) return -1;
    if (rate > 0) result |= UINT32_C(0x40000000);
    else if (rate < 0) result |= UINT32_C(0x80000000);
    if (calculated->strike.outcome == 3) result |= UINT32_C(8);
    else {
        result |= calculated->strike.outcome == 1 ? UINT32_C(2) : UINT32_C(1);
        effect = hit->flags == 0x4000 || hit->flags == 0x2000 || hit->flags == 0x8000 ||
                    hit->flags == 0x10000000 || hit->flags == 0x20000000;
        if (effect) result |= (uint32_t)hit->flags;
        if (hit->attacker.action == 42) result |= UINT32_C(0x1000);
    }
    if (hit->flags != INT32_C(0x1000)) result |= UINT32_C(0x10);
    *flags = result | hit->resolution.status_flags;
    return 1;
}

int cg_battle_physical_result_flags(const cg_battle_physical_calculation_result *calculated,
                                    const cg_battle_physical_hit_result *hit,
                                    const cg_battle_physical_calculation_context *context, uint32_t *flags)
{
    cg_battle_actor_state state;
    const cg_battle_strike_actor *defender;
    uint32_t result;
    int32_t rate;
    int index;
    int type = -1;

    if (context == NULL || !valid(context->actors) || context->tribes == NULL || calculated == NULL ||
        hit == NULL || flags == NULL || hit->hit_result < 0 || calculated->strike.outcome < 0 ||
        calculated->strike.outcome > 4 || context->tribes->characters != context->actors->skills->actors->characters)
        return -1;
    defender = calculated->strike.defender;
    if (defender != &calculated->original.actor && defender != &calculated->covered.actor) return -1;
    if (hit->attacker.number != calculated->attacker.actor.number || hit->defender.number != defender->number)
        return -1;
    result = defender == &calculated->covered.actor ? UINT32_C(0x200) : 0;
    if (calculated->strike.outcome == 3) {
        if (hit->resolution.victim != &hit->attacker && hit->resolution.victim != &hit->defender) return -1;
        if (cg_battle_actor_read(context->actors->skills->actors, hit->resolution.victim->number, &state) != 1)
            return -1;
        index = cg_tech_find_index(context->actors->skills->techs, state.tech[0]);
        if (index >= 0) type = context->actors->skills->techs->entries[index].fields[2];
        result |= type == 9 ? UINT32_C(0x100) : type == 0x73 ? UINT32_C(0x8000008) : UINT32_C(8);
    }
    else {
        if (!cg_battle_equipment_tribe_rate(context->tribes, &calculated->attacker.actor, defender, &rate)) return -1;
        if (rate > 0) result |= UINT32_C(0x40000000);
        else if (rate < 0) result |= UINT32_C(0x80000000);
        result |= calculated->strike.outcome == 1 ? UINT32_C(2) : UINT32_C(1);
        switch (hit->flags) {
        case 0x4000: case 0x2000: case 0x8000: case 0x10000000: case 0x20000000: case 0x400:
            result |= (uint32_t)hit->flags;
            break;
        case -2:
            result |= UINT32_C(0x2000);
            break;
        default:
            break;
        }
    }
    *flags = result | hit->resolution.status_flags;
    return 1;
}

int cg_battle_physical_output(int attacker_position, int target_position, int format,
                                uint32_t flags, const cg_battle_physical_hit_result *hit,
                                cg_battle_output *output)
{
    int status;

    if (hit == NULL || output == NULL || hit->hit_result < 0) return -1;
    switch (format) {
    case 0:
        status = cg_battle_output_append(output, "a%X|d%X|%X|%X|", (unsigned)attacker_position,
                                            (unsigned)target_position, (unsigned)flags, (unsigned)hit->damage);
        break;
    case 1: case 3:
        status = cg_battle_output_append(output, "d%X|%X|%X|", (unsigned)target_position,
                                            (unsigned)flags, (unsigned)hit->damage);
        break;
    case 2: case 5:
        status = cg_battle_output_append(output, "a%X|d%X|f%X|%X|", (unsigned)attacker_position,
                                            (unsigned)target_position, (unsigned)flags, (unsigned)hit->damage);
        break;
    default:
        return -2;
    }
    return status < 0 ? -1 : 1;
}

int cg_battle_physical_projectile_options_read(cg_item_pool *items, int number,
                                                cg_battle_physical_projectile_options *options)
{
    static const char *keys[3] = {"ST:", "SR:", "RA:"};
    cg_character_inventory_entry *item;
    const char *text = "";
    const char *end;
    const char *marker;
    int32_t *values[3];
    int parsed;
    int i;

    if (options == NULL) return 0;
    memset(options, 0, sizeof(*options));
    item = cg_item_pool_get(items, number);
    options->damage_bonus = item == NULL ? -1 : item->item.fields[18];
    if (item != NULL) {
        text = item->item.strings[3];
        end = memchr(text, '\0', sizeof(item->item.strings[3]));
        if (end == NULL) return 0;
        if (end - text == 1) return 1;
    }
    options->parse_status = 1;
    values[0] = &options->ailment;
    values[1] = &options->chance;
    values[2] = &options->rate;
    for (i = 0; i < 3; ++i) {
        marker = strstr(text, keys[i]);
        if (marker == NULL) continue;
        parsed = 0;
        sscanf(marker + 3, "%d", &parsed);
        *values[i] = parsed;
    }
    return 1;
}

int cg_battle_physical_projectile_prepare(cg_battle_physical_calculation_result *calculated,
                                            const cg_enemy_ai_table *tactics,
                                            const cg_battle_physical_actor_context *actors,
                                            const cg_battle_status_application_context *application,
                                            int32_t *scratch, cg_battle_physical_projectile_result *result)
{
    cg_battle_actor_state source;
    cg_battle_actor_state state;
    cg_battle_character_view view;
    cg_battle_physical_projectile_options options;
    cg_battle_status_application_actor victim;
    cg_battle_entry *effects_entry;
    int32_t *damage;
    uint32_t sum;
    int32_t amount;
    double adjusted;
    int factor = 1;
    int status;
    int field;
    int attacker;
    int target;

    if (!valid(actors) || calculated == NULL || result == NULL || application == NULL ||
        scratch == NULL || application->skills != actors->skills) return -1;
    attacker = calculated->attacker.actor.number;
    target = calculated->original.actor.number;
    damage = &calculated->strike.damage;
    if (cg_battle_character_read(actors->targets->characters, attacker, &view) != 1 ||
        cg_battle_actor_read(actors->skills->actors, attacker, &source) != 1) return -1;
    memset(result, 0, sizeof(*result));
    if (view.kind != 1 || (uint32_t)source.tech[0] - UINT32_C(0x30e08) > 10u) return 0;
    if (!cg_battle_physical_projectile_options_read(actors->items, source.target[0], &options) ||
        cg_battle_actor_read(actors->skills->actors, target, &state) != 1) return -1;
    if (!cg_battle_status_application_character_read(actors->skills->actors->characters, target, &victim) &&
        !cg_battle_enemy_status_application_read(actors->enemies, tactics, target, &victim)) return -1;
    effects_entry = resource_hit_effects_entry(actors, target, victim.kind, &state);
    if (state.battle != actors->battle->number ||
        !cg_battle_status_application_bind(&victim, actors->battle, state.side,
                                            actors->targets->characters, effects_entry)) return -1;
    result->applied = 1;
    result->preserve_sleep = options.parse_status && options.ailment == 1;
    if (options.parse_status) {
        sum = (uint32_t)options.ailment + 1u;
        result->status = sum <= INT32_MAX ? (int32_t)sum : -1 - (int32_t)(UINT32_MAX - sum);
    }
    if (effects_entry != NULL) {
        if (effects_entry->fields[65] > 0) {
            result->status = 1;
            goto damage_bonus;
        }
        if (effects_entry->fields[66] > 0) {
            if (options.parse_status && options.ailment == 1) {
                result->status = 2;
                goto damage_bonus;
            }
            if (!options.parse_status) {
                result->applied = 0;
                goto damage_bonus;
            }
            goto inflict;
        }
        if (effects_entry->fields[67] > 0) {
            if (options.parse_status && options.ailment == 2) {
                effects_entry->fields[67] = 0;
                result->status = result->applied = 0;
                factor = 2;
                state.pending_status = 0;
                if (cg_battle_actor_write(actors->skills->actors, target, &state) != 1) return -1;
            }
            else result->status = 3;
            goto damage_bonus;
        }
        for (field = 68; field <= 70; ++field) {
            if (effects_entry->fields[field] > 0) {
                result->status = field - 64;
                goto damage_bonus;
            }
        }
    }
    if (!options.parse_status) {
        state.pending_status = 0;
        if (cg_battle_actor_write(actors->skills->actors, target, &state) != 1) return -1;
        result->applied = 0;
        goto damage_bonus;
    }
inflict:
    state.pending_status = 0;
    if (cg_battle_actor_write(actors->skills->actors, target, &state) != 1) return -1;
    status = cg_battle_status_inflict(&victim, options.ailment, options.chance, *damage, scratch, application);
    if (status < 0) return -1;
    result->applied = status;
    if (status == 1) {
        if (cg_battle_actor_read(actors->skills->actors, target, &state) != 1) return -1;
        sum = (uint32_t)options.ailment + 1u;
        state.pending_status = sum <= INT32_MAX ? (int32_t)sum : -1 - (int32_t)(UINT32_MAX - sum);
        state.pending_status_rate = 0;
        if (cg_battle_actor_write(actors->skills->actors, target, &state) != 1) return -1;
    }
damage_bonus:
    sum = (uint32_t)*damage + (uint32_t)options.damage_bonus;
    amount = sum <= INT32_MAX ? (int32_t)sum : -1 - (int32_t)(UINT32_MAX - sum);
    adjusted = (double)amount * factor;
    *damage = adjusted >= INT32_MIN && adjusted < 2147483648.0 ? (int32_t)adjusted : INT32_MIN;
    if (calculated->attacker.actor.entry != NULL)
        cg_battle_entry_effects(calculated->attacker.actor.entry, &calculated->attacker.effects);
    if (effects_entry != NULL) cg_battle_entry_effects(effects_entry, &calculated->original.effects);
    if (calculated->covered.actor.entry != NULL)
        cg_battle_entry_effects(calculated->covered.actor.entry, &calculated->covered.effects);
    return 1;
}

int cg_battle_physical_output_projectile(int target_position, int status, int applied, uint32_t flags,
                                            const cg_battle_physical_hit_result *hit,
                                            const cg_battle_physical_actor_context *context,
                                            cg_battle_output *output)
{
    cg_battle_actor_state state;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    cg_character_inventory_entry *item;
    const char *name;
    char copied[33];
    int item_id = -1;

    if (!valid(context) || hit == NULL || output == NULL || hit->hit_result < 0 ||
        cg_battle_actor_read(context->skills->actors, hit->attacker.number, &state) != 1) return -1;
    if ((uint32_t)state.tech[0] - UINT32_C(0x30e08) > 10u)
        return cg_battle_physical_output(-1, target_position, 3, flags, hit, output);
    owner = cg_character_pool_get(context->skills->actors->characters, hit->attacker.number);
    if (owner != NULL) name = owner->state.name;
    else {
        pet = cg_character_pool_pet_by_number(context->skills->actors->characters, hit->attacker.number);
        if (pet != NULL) name = pet->pet.strings[0];
        else {
            enemy = cg_battle_enemy_get(context->enemies, hit->attacker.number);
            if (enemy == NULL) return -1;
            name = enemy->state.name;
        }
    }
    memcpy(copied, name, 32);
    copied[32] = '\0';
    item = cg_item_pool_get(context->items, state.target[0]);
    if (item != NULL) item_id = item->item.fields[0];
    return cg_battle_output_append(output, "d%X|%X|%X|%X|%X|%s|%X|", (unsigned)target_position,
                                    (unsigned)flags, (unsigned)hit->damage, (unsigned)status,
                                    (unsigned)applied, copied, (unsigned)item_id) < 0 ? -1 : 1;
}

int cg_battle_physical_output_cover(int cover_position, uint32_t flags, cg_battle_output *output)
{
    int result = 0;

    if (output == NULL || cover_position < -2 || cover_position >= 20) return -1;
    if (cover_position >= 0) {
        if (cg_battle_output_append(output, "%X|", (unsigned)cover_position) < 0) return -1;
        if ((flags & UINT32_C(4)) == 0) result = 2;
    }
    if ((flags & UINT32_C(0x800000)) != 0) result = 3;
    return result;
}

int cg_battle_physical_combination_output(int position, uint32_t flags,
                                             const cg_battle_physical_combination_hit_result *hit,
                                             const cg_battle_physical_actor_context *actors,
                                             const cg_battle_physical_equipment_context *equipment,
                                             cg_battle_output *output,
                                             cg_battle_physical_equipment_result *restored,
                                             cg_battle_equipment_aftermath_result *aftermath)
{
    const cg_battle_combination_hit_result *roles;
    cg_character_pool *characters;

    if (!valid(actors) || hit == NULL || equipment == NULL || output == NULL || restored == NULL ||
        aftermath == NULL || equipment->wear == NULL || equipment->floors == NULL || equipment->hints == NULL ||
        equipment->protection == NULL || equipment->types == NULL || equipment->aftermath == NULL) return -1;
    roles = &hit->hit;
    if ((roles->source != &hit->attacker && roles->source != &hit->defender) ||
        (roles->victim != &hit->attacker && roles->victim != &hit->defender)) return -1;
    characters = actors->skills->actors->characters;
    if (equipment->hints->characters != characters || equipment->protection->characters != characters ||
        equipment->types->characters != characters || equipment->protection->enemies != actors->enemies ||
        equipment->types->enemies != actors->enemies || equipment->protection->items != actors->items ||
        equipment->types->items != actors->items || equipment->hints->output != output ||
        equipment->protection->output != output || equipment->aftermath->enemies != actors->enemies ||
        equipment->aftermath->floors != equipment->floors || equipment->aftermath->broken == NULL ||
        equipment->aftermath->broken->removal == NULL ||
        equipment->aftermath->broken->removal->skills != actors->skills) return -1;
    memset(restored, 0, sizeof(*restored));
    memset(aftermath, 0, sizeof(*aftermath));
    restored->flags = flags;
    if (roles->wear) {
        if (cg_battle_equipment_wear_hit_output(characters, roles->victim->number,
                equipment->wear, equipment->floors, equipment->hints, restored->scans, &restored->count) < 0 ||
            cg_battle_equipment_restore_actors(roles->source->number, roles->victim->number, actors->enemies,
                equipment->floors, equipment->protection, equipment->types,
                &restored->restored, &restored->durability) < 0) return -1;
        restored->flags |= restored->durability.flags;
    }
    if (cg_battle_output_append(output, "a%X|f%X|d%X|", (unsigned)position, restored->flags,
                                   (unsigned)roles->amount) < 0) return -1;
    return cg_battle_equipment_aftermath(roles->source->number, roles->victim->number,
                                           equipment->aftermath, aftermath) < 0 ? -1 : 1;
}

static int equipment_roles(const cg_battle_physical_hit_result *hit, const cg_battle_physical_death_result *death,
                            const cg_battle_hit_actor **attacker, const cg_battle_hit_actor **victim)
{
    if (hit == NULL || death == NULL || hit->hit_result < 0) return -1;
    if (hit->resolution.victim == &hit->attacker) {
        *attacker = &hit->defender;
        *victim = &hit->attacker;
    }
    else if (hit->resolution.victim == &hit->defender) {
        *attacker = &hit->attacker;
        *victim = &hit->defender;
    }
    else return -1;
    if (hit->resolution.outcome == 3 || hit->damage < 1 ||
        (death->resolution.removed && (*victim)->kind != 1 && (*victim)->kind != 3)) return 0;
    if (hit->flags == INT32_C(0x2000))
        return !hit->attacker.ranged && hit->attacker.action != 18 && hit->attacker.action != 4000;
    return hit->flags != INT32_C(0x10000000) && hit->flags != INT32_C(0x20000000) &&
            hit->flags != INT32_C(0x4000) && hit->flags != INT32_C(0x8000);
}

int cg_battle_physical_equipment_restore(const cg_battle_physical_calculation_result *calculated,
                                        const cg_battle_physical_hit_result *hit,
                                        const cg_battle_physical_death_result *death,
                                        const cg_battle_physical_actor_context *actors,
                                        const cg_battle_physical_equipment_context *equipment,
                                        cg_battle_physical_equipment_result *result)
{
    const cg_battle_hit_actor *attacker;
    const cg_battle_hit_actor *victim;
    cg_battle_actor_state state;
    cg_character_pool *characters;
    int status;

    if (!valid(actors) || calculated == NULL || result == NULL || death == NULL) return -1;
    memset(result, 0, sizeof(*result));
    result->flags = death->flags;
    status = equipment_roles(hit, death, &attacker, &victim);
    if (status != 1) return status;
    if (cg_battle_actor_read(actors->skills->actors, victim->number, &state) != 1) return -1;
    if (hit->flags != INT32_C(0x2000) && calculated->strike.cover_position >= 0 && state.action[0] == 2502) return 0;
    if (equipment == NULL || equipment->wear == NULL || equipment->floors == NULL || equipment->hints == NULL ||
        equipment->protection == NULL || equipment->types == NULL) return -1;
    characters = actors->skills->actors->characters;
    if (equipment->hints->characters != characters || equipment->protection->characters != characters ||
        equipment->types->characters != characters || equipment->hints->output != equipment->protection->output)
        return -1;
    if (victim->kind == 1 || victim->kind == 3) {
        if (cg_battle_equipment_wear_hit_output(characters, victim->number, equipment->wear, equipment->floors,
                                                equipment->hints, result->scans, &result->count) < 0) return -1;
    }
    else if (equipment->protection->enemies != actors->enemies || equipment->types->enemies != actors->enemies ||
        equipment->protection->items != actors->items || equipment->types->items != actors->items) return -1;
    status = cg_battle_equipment_restore_actors(attacker->number, victim->number, actors->enemies, equipment->floors,
                                                equipment->protection, equipment->types,
                                                &result->restored, &result->durability);
    if (status < 0) return -1;
    result->flags += result->durability.flags;
    return 1;
}

int cg_battle_physical_riding_equipment(cg_battle_riding_hit_result *hit,
                                           const cg_battle_physical_death_result *death,
                                           const cg_battle_physical_actor_context *actors,
                                           const cg_battle_physical_equipment_context *equipment,
                                           cg_battle_physical_equipment_result *result)
{
    cg_battle_actor_state state;
    cg_character_pool *characters;
    int victim;
    int kind;

    if (!valid(actors) || hit == NULL || death == NULL || result == NULL) return -1;
    memset(result, 0, sizeof(*result));
    result->flags = hit->classification.flags;
    if (!hit->performed || !hit->classification.aftermath) return 0;
    victim = hit->calculated.original.actor.number;
    kind = hit->calculated.original.actor.damage.kind;
    if (death->resolution.removed && kind != 1 && kind != 3) return 0;
    if (cg_battle_actor_read(actors->skills->actors, victim, &state) != 1) return -1;
    if (hit->calculated.strike.cover_position >= 0 && state.action[0] == 2502) return 0;
    if (equipment == NULL || equipment->wear == NULL || equipment->floors == NULL || equipment->hints == NULL ||
        equipment->protection == NULL || equipment->types == NULL) return -1;
    characters = actors->skills->actors->characters;
    if (equipment->hints->characters != characters || equipment->protection->characters != characters ||
        equipment->types->characters != characters || equipment->hints->output != equipment->protection->output)
        return -1;
    if (kind == 1 || kind == 3) {
        if (cg_battle_equipment_wear_hit_output(characters, victim, equipment->wear, equipment->floors,
            equipment->hints, result->scans, &result->count) < 0) return -1;
    } else if (equipment->protection->enemies != actors->enemies || equipment->types->enemies != actors->enemies ||
        equipment->protection->items != actors->items || equipment->types->items != actors->items) return -1;
    if (cg_battle_equipment_restore_actors(hit->calculated.attacker.actor.number, victim, actors->enemies,
        equipment->floors, equipment->protection, equipment->types, &result->restored, &result->durability) < 0)
        return -1;
    result->flags += result->durability.flags;
    hit->classification.flags = result->flags;
    return 1;
}

int cg_battle_physical_experience_equipment_restore(int attacker, const cg_battle_experience_hit_result *hit,
                                                    uint32_t flags, const cg_battle_physical_actor_context *actors,
                                                    const cg_battle_physical_equipment_context *equipment,
                                                    cg_battle_physical_equipment_result *result)
{
    cg_battle_character_view victim;
    cg_character_pool *characters;

    if (!valid(actors) || hit == NULL || result == NULL) return -1;
    memset(result, 0, sizeof(*result));
    result->flags = flags;
    if (hit->amount < 1) return 0;
    if (equipment == NULL || equipment->wear == NULL || equipment->floors == NULL || equipment->hints == NULL ||
        equipment->protection == NULL || equipment->types == NULL ||
        cg_battle_character_read(actors->targets->characters, hit->target, &victim) != 1) return -1;
    characters = actors->skills->actors->characters;
    if (equipment->hints->characters != characters || equipment->protection->characters != characters ||
        equipment->types->characters != characters || equipment->hints->output != equipment->protection->output ||
        equipment->protection->enemies != actors->enemies || equipment->types->enemies != actors->enemies ||
        equipment->protection->items != actors->items || equipment->types->items != actors->items) return -1;
    if ((victim.kind == 1 || victim.kind == 3) &&
        cg_battle_equipment_wear_hit_output(characters, hit->target, equipment->wear, equipment->floors,
                                            equipment->hints, result->scans, &result->count) < 0) return -1;
    if (cg_battle_equipment_restore_actors(attacker, hit->target, actors->enemies, equipment->floors,
                                            equipment->protection, equipment->types,
                                            &result->restored, &result->durability) < 0) return -1;
    result->flags += result->durability.flags;
    return 1;
}

int cg_battle_physical_gold_equipment_restore(const cg_battle_gold_execution_result *hit,
                                                const cg_battle_physical_actor_context *actors,
                                                const cg_battle_physical_equipment_context *equipment,
                                                cg_battle_physical_equipment_result *result)
{
    const cg_battle_strike_actor *victim;
    cg_character_pool *characters;

    if (hit == NULL || !hit->finished || !valid(actors) || result == NULL) return -1;
    memset(result, 0, sizeof(*result));
    result->flags = hit->classification.flags;
    if (hit->calculated.strike.outcome == 3) return 0;
    victim = hit->calculated.strike.defender;
    if ((victim != &hit->calculated.original.actor && victim != &hit->calculated.covered.actor) ||
        equipment == NULL || equipment->floors == NULL || equipment->protection == NULL || equipment->types == NULL)
        return -1;
    characters = actors->skills->actors->characters;
    if (equipment->protection->characters != characters || equipment->types->characters != characters ||
        equipment->protection->enemies != actors->enemies || equipment->types->enemies != actors->enemies ||
        equipment->protection->items != actors->items || equipment->types->items != actors->items) return -1;
    if (cg_battle_equipment_restore_actors(hit->calculated.attacker.actor.number, victim->number, actors->enemies,
                                            equipment->floors, equipment->protection, equipment->types,
                                            &result->restored, &result->durability) < 0) return -1;
    result->flags += result->durability.flags;
    return 1;
}

static int fp_equipment_restore(const cg_battle_fp_execution_result *hit,
                                const cg_battle_physical_actor_context *actors,
                                const cg_battle_physical_equipment_context *equipment,
                                cg_battle_physical_equipment_result *result)
{
    const cg_battle_hit_actor *victim = hit->hit.resolution.victim;
    const cg_battle_hit_actor *attacker;
    cg_character_pool *characters = actors->skills->actors->characters;
    cg_battle_actor_state state;

    memset(result, 0, sizeof(*result));
    result->flags = hit->flags;
    if (hit->calculated.strike.outcome == 3 || hit->hit.damage < 1) return 0;
    if (victim != &hit->hit.attacker && victim != &hit->hit.defender) return -1;
    attacker = victim == &hit->hit.attacker ? &hit->hit.defender : &hit->hit.attacker;
    if (cg_battle_actor_read(actors->skills->actors, victim->number, &state) != 1) return -1;
    if (hit->calculated.strike.cover_position >= 0 && state.action[0] == 2502) return 0;
    if (equipment == NULL || equipment->wear == NULL || equipment->floors == NULL || equipment->hints == NULL ||
        equipment->protection == NULL || equipment->types == NULL) return -1;
    if (equipment->hints->characters != characters || equipment->protection->characters != characters ||
        equipment->types->characters != characters || equipment->hints->output != equipment->protection->output ||
        equipment->protection->enemies != actors->enemies || equipment->types->enemies != actors->enemies ||
        equipment->protection->items != actors->items || equipment->types->items != actors->items) return -1;
    if (victim->kind == 1 || victim->kind == 3) {
        if (cg_battle_equipment_wear_hit_output(characters, victim->number, equipment->wear, equipment->floors,
                                                equipment->hints, result->scans, &result->count) < 0) return -1;
    }
    if (cg_battle_equipment_restore_actors(attacker->number, victim->number, actors->enemies, equipment->floors,
                                            equipment->protection, equipment->types,
                                            &result->restored, &result->durability) < 0) return -1;
    result->flags |= result->durability.flags;
    return 1;
}

int cg_battle_physical_fp_execute(int position, int target, int format,
                                    const cg_battle_physical_execution_context *context, cg_battle_fp_result *result)
{
    const cg_battle_physical_actor_context *actors;
    const cg_battle_physical_equipment_context *equipment;
    const cg_battle_hit_actor *victim;
    const cg_battle_hit_actor *attacker;
    uint32_t effect;

    if (context == NULL || context->resolution == NULL || context->resolution->hit == NULL ||
        context->resolution->hit->calculation == NULL || context->finish == NULL ||
        context->finish->output == NULL || result == NULL) return -1;
    actors = context->resolution->hit->calculation->actors;
    if (!valid(actors) || context->finish->actors != actors) return -1;
    memset(result, 0, sizeof(*result));
    if (cg_battle_physical_fp_resolve(position, target, context->resolution->hit, &result->hit) != 1) return -1;
    equipment = context->finish->equipment;
    if (fp_equipment_restore(&result->hit, actors, equipment, &result->equipment) < 0) return -1;
    result->hit.flags = result->equipment.flags;
    if (cg_battle_physical_output(position, target, format == 6 ? 3 : format, result->hit.flags,
                                    &result->hit.hit, context->finish->output) != 1) return -1;
    effect = result->hit.resource.effect;
    if (result->hit.calculated.strike.outcome != 3 && effect != UINT32_C(0x4000) &&
        effect != UINT32_C(0x8000) && effect != UINT32_C(0x10000000) && effect != UINT32_C(0x20000000)) {
        victim = result->hit.hit.resolution.victim;
        attacker = victim == &result->hit.hit.attacker ? &result->hit.hit.defender : &result->hit.hit.attacker;
        if (equipment == NULL || equipment->aftermath == NULL || equipment->aftermath->enemies != actors->enemies ||
            equipment->aftermath->floors != equipment->floors || equipment->aftermath->broken == NULL ||
            equipment->aftermath->broken->removal == NULL ||
            equipment->aftermath->broken->removal->skills != actors->skills) return -1;
        if (cg_battle_equipment_aftermath(attacker->number, victim->number, equipment->aftermath,
                                            &result->aftermath) < 0) return -1;
    }
    if (result->hit.calculated.strike.cover_position >= 0 &&
        cg_battle_output_append(context->finish->output, "%X|",
                                (unsigned)result->hit.calculated.strike.cover_position) < 0) return -1;
    result->finished = 1;
    return result->hit.code;
}

int cg_battle_physical_pierce_equipment_restore(const cg_battle_pierce_resolution_result *hit, int secondary,
                                        const cg_battle_physical_actor_context *actors,
                                        const cg_battle_physical_equipment_context *equipment,
                                        cg_battle_physical_equipment_result *result)
{
    const cg_battle_hit_actor *victim;
    const cg_battle_hit_actor *attacker;
    cg_character_pool *characters;
    cg_battle_actor_state state;
    uint32_t effect;

    if (hit == NULL || !hit->finished || !valid(actors) || result == NULL) return -1;
    memset(result, 0, sizeof(*result));
    result->flags = hit->flags;
    if (hit->intercepted || hit->calculated.strike.outcome == 3 || hit->hit.damage < 1) return 0;
    effect = (uint32_t)hit->hit.flags;
    if (secondary && effect == UINT32_C(0x2000)) return 0;
    victim = hit->hit.resolution.victim;
    if (victim != &hit->hit.attacker && victim != &hit->hit.defender) return -1;
    attacker = victim == &hit->hit.attacker ? &hit->hit.defender : &hit->hit.attacker;
    if (effect != UINT32_C(0x2000)) {
        if (effect == UINT32_C(0x10000000) || effect == UINT32_C(0x20000000) ||
            effect == UINT32_C(0x4000) || effect == UINT32_C(0x8000)) return 0;
        if (cg_battle_actor_read(actors->skills->actors, victim->number, &state) != 1) return -1;
        if (hit->calculated.strike.cover_position >= 0 && state.action[0] == 2502) return 0;
    }
    if (equipment == NULL || equipment->wear == NULL || equipment->floors == NULL || equipment->hints == NULL ||
        equipment->protection == NULL || equipment->types == NULL) return -1;
    characters = actors->skills->actors->characters;
    if (equipment->hints->characters != characters || equipment->protection->characters != characters ||
        equipment->types->characters != characters || equipment->hints->output != equipment->protection->output ||
        equipment->protection->enemies != actors->enemies || equipment->types->enemies != actors->enemies ||
        equipment->protection->items != actors->items || equipment->types->items != actors->items) return -1;
    if (victim->kind == 1 || victim->kind == 3) {
        if (cg_battle_equipment_wear_hit_output(characters, victim->number, equipment->wear, equipment->floors,
                                                equipment->hints, result->scans, &result->count) < 0) return -1;
    }
    if (cg_battle_equipment_restore_actors(attacker->number, victim->number, actors->enemies, equipment->floors,
                                            equipment->protection, equipment->types,
                                            &result->restored, &result->durability) < 0) return -1;
    result->flags |= result->durability.flags;
    return 1;
}

int cg_battle_physical_pierce_segment(int position, int target, int original_target, int secondary, int code,
                                        const cg_battle_physical_execution_context *context,
                                        cg_battle_pierce_segment_result *result)
{
    const cg_battle_physical_calculation_context *calculation;
    const cg_battle_physical_actor_context *actors;
    const cg_battle_physical_equipment_context *equipment;
    const cg_battle_hit_actor *victim;
    const cg_battle_hit_actor *attacker;
    uint32_t effect;

    if (context == NULL || context->resolution == NULL || context->resolution->hit == NULL ||
        context->resolution->hit->calculation == NULL || context->finish == NULL ||
        context->finish->output == NULL || result == NULL) return -1;
    calculation = context->resolution->hit->calculation;
    actors = calculation->actors;
    if (!valid(actors) || context->finish->actors != actors) return -1;
    memset(result, 0, sizeof(*result));
    result->next = -1;
    if (cg_battle_physical_pierce_resolve(position, target, original_target, secondary, code,
                                        context->resolution, &result->hit) != 1) return -1;
    if (result->hit.intercepted) {
        result->finished = 1;
        return result->hit.code;
    }
    equipment = context->finish->equipment;
    if (cg_battle_physical_pierce_equipment_restore(&result->hit, secondary, actors, equipment,
                                                    &result->equipment) < 0) return -1;
    result->hit.flags = result->equipment.flags;
    if (cg_battle_physical_pierce_next(position, target, secondary, &result->hit.calculated, &result->hit.hit,
                                        calculation, &result->hit.flags, &result->next) < 0 ||
        cg_battle_physical_output(position, target, 3, result->hit.flags, &result->hit.hit,
                                    context->finish->output) != 1) return -1;
    effect = (uint32_t)result->hit.hit.flags;
    if (result->hit.calculated.strike.outcome != 3 && result->hit.hit.damage > 0 &&
        !(secondary && effect == UINT32_C(0x2000)) && effect != UINT32_C(0x4000) &&
        effect != UINT32_C(0x8000) && effect != UINT32_C(0x10000000) && effect != UINT32_C(0x20000000)) {
        victim = result->hit.hit.resolution.victim;
        attacker = victim == &result->hit.hit.attacker ? &result->hit.hit.defender : &result->hit.hit.attacker;
        if (equipment == NULL || equipment->aftermath == NULL || equipment->aftermath->enemies != actors->enemies ||
            equipment->aftermath->floors != equipment->floors || equipment->aftermath->broken == NULL ||
            equipment->aftermath->broken->removal == NULL ||
            equipment->aftermath->broken->removal->skills != actors->skills) return -1;
        if (cg_battle_equipment_aftermath(attacker->number, victim->number, equipment->aftermath,
                                            &result->aftermath) < 0) return -1;
    }
    if (result->hit.calculated.strike.cover_position >= 0 &&
        cg_battle_output_append(context->finish->output, "%X|",
                                (unsigned)result->hit.calculated.strike.cover_position) < 0) return -1;
    result->finished = 1;
    return result->hit.code;
}

int cg_battle_physical_pierce_execute(int position, int target,
                                        const cg_battle_physical_execution_context *context,
                                        cg_battle_pierce_result *result)
{
    const cg_battle_physical_actor_context *actors;
    cg_battle_pierce_segment_result *segment;
    int attacker;
    int defender;
    int original_target = target;
    int secondary;
    int status;

    if (context == NULL || context->resolution == NULL || context->resolution->hit == NULL ||
        context->resolution->hit->calculation == NULL || result == NULL) return -1;
    actors = context->resolution->hit->calculation->actors;
    if (!valid(actors)) return -1;
    memset(result, 0, sizeof(*result));
    for (secondary = 0; secondary < 2; ++secondary) {
        status = cg_battle_physical_attack_allowed(position, target, actors, &attacker, &defender);
        if (status < 0 || (status == 0 && !secondary)) return -1;
        if (status == 0) break;
        segment = &result->segments[secondary];
        status = cg_battle_physical_pierce_segment(position, target, original_target, secondary, result->code,
                                                    context, segment);
        if (status < 0) return -1;
        result->code = status;
        ++result->count;
        if (segment->hit.intercepted || segment->next < 0) break;
        target = segment->next;
    }
    result->finished = 1;
    return result->code;
}

static int life_drain_equipment_restore(const cg_battle_life_drain_resolution_result *hit,
                                        const cg_battle_physical_actor_context *actors,
                                        const cg_battle_physical_equipment_context *equipment,
                                        cg_battle_physical_equipment_result *result)
{
    const cg_battle_hit_actor *victim;
    const cg_battle_hit_actor *attacker;
    cg_character_pool *characters;
    cg_battle_actor_state state;
    uint32_t effect;

    memset(result, 0, sizeof(*result));
    result->flags = hit->flags;
    if (hit->calculated.strike.outcome == 3 || hit->hit.damage < 1) return 0;
    effect = (uint32_t)hit->hit.flags;
    victim = hit->hit.resolution.victim;
    if (victim != &hit->hit.attacker && victim != &hit->hit.defender) return -1;
    attacker = &hit->hit.attacker;
    victim = &hit->hit.defender;
    if (effect != UINT32_C(0x2000)) {
        if (effect == UINT32_C(0x10000000) || effect == UINT32_C(0x20000000) ||
            effect == UINT32_C(0x4000) || effect == UINT32_C(0x8000)) return 0;
        if (cg_battle_actor_read(actors->skills->actors, victim->number, &state) != 1) return -1;
        if (hit->calculated.strike.cover_position >= 0 && state.action[0] == 2502) return 0;
    }
    if (equipment == NULL || equipment->wear == NULL || equipment->floors == NULL || equipment->hints == NULL ||
        equipment->protection == NULL || equipment->types == NULL) return -1;
    characters = actors->skills->actors->characters;
    if (equipment->hints->characters != characters || equipment->protection->characters != characters ||
        equipment->types->characters != characters || equipment->hints->output != equipment->protection->output ||
        equipment->protection->enemies != actors->enemies || equipment->types->enemies != actors->enemies ||
        equipment->protection->items != actors->items || equipment->types->items != actors->items) return -1;
    if (victim->kind == 1 || victim->kind == 3) {
        if (cg_battle_equipment_wear_hit_output(characters, victim->number, equipment->wear, equipment->floors,
                                                equipment->hints, result->scans, &result->count) < 0) return -1;
    }
    if (cg_battle_equipment_restore_actors(attacker->number, victim->number, actors->enemies, equipment->floors,
                                            equipment->protection, equipment->types,
                                            &result->restored, &result->durability) < 0) return -1;
    result->flags += result->durability.flags;
    return 1;
}

int cg_battle_physical_life_drain_execute(int position, int target, int format,
                                            const cg_battle_physical_execution_context *context,
                                            cg_battle_life_drain_result *result)
{
    const cg_battle_physical_actor_context *actors;
    const cg_battle_physical_equipment_context *equipment;
    const cg_battle_hit_actor *victim;
    const cg_battle_hit_actor *attacker;
    uint32_t effect;
    int status;

    if (context == NULL || context->resolution == NULL || context->resolution->hit == NULL ||
        context->resolution->hit->calculation == NULL || context->finish == NULL ||
        context->finish->output == NULL || result == NULL) return -1;
    actors = context->resolution->hit->calculation->actors;
    if (!valid(actors) || context->finish->actors != actors) return -1;
    memset(result, 0, sizeof(*result));
    status = cg_battle_physical_life_drain_resolve(position, target, context->resolution, &result->hit);
    if (status != 1) return -1;
    equipment = context->finish->equipment;
    if (life_drain_equipment_restore(&result->hit, actors, equipment, &result->equipment) < 0) return -1;
    result->hit.flags = result->equipment.flags;
    if (cg_battle_physical_output(position, target, format == 6 ? 3 : format, result->hit.flags,
                                    &result->hit.hit, context->finish->output) != 1 ||
        cg_battle_output_append(context->finish->output, "b%X|",
                                (unsigned)(result->hit.calculated.strike.outcome == 3 ? 0 : result->hit.recovered)) < 0)
        return -1;
    effect = (uint32_t)result->hit.hit.flags;
    if (result->hit.calculated.strike.outcome != 3 && effect != UINT32_C(0x4000) &&
        effect != UINT32_C(0x8000) && effect != UINT32_C(0x10000000) && effect != UINT32_C(0x20000000)) {
        victim = result->hit.hit.resolution.victim;
        attacker = victim == &result->hit.hit.attacker ? &result->hit.hit.defender : &result->hit.hit.attacker;
        if (equipment == NULL || equipment->aftermath == NULL || equipment->aftermath->enemies != actors->enemies ||
            equipment->aftermath->floors != equipment->floors || equipment->aftermath->broken == NULL ||
            equipment->aftermath->broken->removal == NULL ||
            equipment->aftermath->broken->removal->skills != actors->skills) return -1;
        if (cg_battle_equipment_aftermath(attacker->number, victim->number, equipment->aftermath,
                                            &result->aftermath) < 0) return -1;
    }
    if (result->hit.calculated.strike.cover_position >= 0 &&
        cg_battle_output_append(context->finish->output, "%X|",
                                (unsigned)result->hit.calculated.strike.cover_position) < 0) return -1;
    result->finished = 1;
    return result->hit.code;
}

int cg_battle_physical_gold_execute(int position, int target, int format,
                                    const cg_battle_gold_finish_context *context, cg_battle_gold_result *result)
{
    const cg_battle_physical_actor_context *actors;
    const cg_battle_physical_equipment_context *equipment;
    const cg_battle_strike_actor *victim;
    cg_battle_entry *entry;
    cg_battle_actor_state state;
    cg_battle_physical_hit_result fragment = {0};
    int attacker;

    if (context == NULL || context->hit == NULL || context->hit->calculation == NULL || context->output == NULL ||
        context->message == NULL || result == NULL ||
        (format != 0 && format != 1 && format != 2 && format != 3 && format != 5 && format != 6)) return -1;
    actors = context->hit->calculation->actors;
    if (!valid(actors)) return -1;
    memset(result, 0, sizeof(*result));
    if (cg_battle_physical_gold_execute_resource(position, target, context->hit, &result->hit) != 1) return -1;
    if (context->message(context->context, actors->battle->number, &result->hit) != 1) return -1;
    victim = result->hit.calculated.strike.defender;
    attacker = result->hit.calculated.attacker.actor.number;
    if (cg_battle_actor_read(actors->skills->actors, victim->number, &state) != 1) return -1;
    entry = victim->entry;
    if (victim->damage.kind == 1 || victim->damage.kind == 3)
        entry = resource_hit_effects_entry(actors, victim->number, victim->damage.kind, &state);
    if (cg_battle_physical_gold_status(state.action[0], entry, result->hit.classification.wake,
                                        &result->hit.classification.flags, &result->hit.code) < 0) return -1;
    if (cg_battle_physical_gold_equipment_restore(&result->hit, actors, context->equipment,
                                                &result->equipment) < 0) return -1;
    result->hit.classification.flags = result->equipment.flags;
    fragment.damage = result->hit.classification.display_amount;
    if (cg_battle_physical_output(position, target, format == 6 ? 3 : format, result->hit.classification.flags,
                                    &fragment, context->output) != 1) return -1;
    if (result->hit.classification.aftermath) {
        equipment = context->equipment;
        if (equipment == NULL || equipment->aftermath == NULL || equipment->aftermath->enemies != actors->enemies ||
            equipment->aftermath->floors != equipment->floors || equipment->aftermath->broken == NULL ||
            equipment->aftermath->broken->removal == NULL ||
            equipment->aftermath->broken->removal->skills != actors->skills) return -1;
        if (cg_battle_equipment_aftermath(attacker, victim->number, equipment->aftermath, &result->aftermath) < 0)
            return -1;
    }
    if (result->hit.calculated.strike.cover_position >= 0 &&
        cg_battle_output_append(context->output, "%X|", (unsigned)result->hit.calculated.strike.cover_position) < 0)
        return -1;
    result->finished = 1;
    return result->hit.code;
}

int cg_battle_physical_experience_execute(int position, int target, int format,
                                        const cg_battle_experience_execution_context *context,
                                        const cg_battle_physical_equipment_context *equipment,
                                        cg_battle_output *output, cg_battle_experience_result *result)
{
    const cg_battle_physical_actor_context *actors;
    cg_battle_physical_hit_result fragment = {0};
    int attacker;
    int repeats;
    int i;

    if (context == NULL || context->calculation == NULL || result == NULL || output == NULL ||
        (format != 0 && format != 1 && format != 2 && format != 3 && format != 5 && format != 6)) return -1;
    actors = context->calculation->actors;
    if (!valid(actors)) return -1;
    memset(result, 0, sizeof(*result));
    attacker = cg_battle_roster_character(&actors->battle->roster, position, actors->targets->characters);
    if (cg_battle_physical_experience_execute_hit(position, target, context, &result->hit) != 1) return -1;
    if (cg_battle_physical_experience_equipment_restore(attacker, &result->hit.resource, result->hit.flags,
                                                        actors, equipment, &result->equipment) < 0) return -1;
    result->hit.flags = result->equipment.flags;
    fragment.damage = result->hit.resource.amount;
    if (cg_battle_physical_output(position, target, format == 6 ? 3 : format, result->hit.flags,
                                    &fragment, output) != 1) return -1;
    if (result->hit.resource.amount > 0) {
        if (equipment == NULL || equipment->aftermath == NULL ||
            equipment->aftermath->enemies != actors->enemies || equipment->aftermath->floors != equipment->floors ||
            equipment->aftermath->broken == NULL || equipment->aftermath->broken->removal == NULL ||
            equipment->aftermath->broken->removal->skills != actors->skills) return -1;
        repeats = (result->hit.flags & UINT32_C(0x10000000)) == 0 ? 2 : 1;
        for (i = 0; i < repeats; ++i) {
            if (cg_battle_equipment_aftermath(attacker, result->hit.resource.target, equipment->aftermath,
                                                &result->aftermath[i]) < 0) return -1;
            ++result->aftermath_count;
        }
    }
    if (result->hit.cover_position >= 0 &&
        cg_battle_output_append(output, "%X|", (unsigned)result->hit.cover_position) < 0) return -1;
    result->finished = 1;
    return result->hit.cover_position >= 0 ? 2 : 0;
}

int cg_battle_physical_equipment_aftermath(const cg_battle_physical_hit_result *hit,
                                            const cg_battle_physical_death_result *death,
                                            const cg_battle_physical_actor_context *actors,
                                            const cg_battle_physical_equipment_context *equipment,
                                            cg_battle_equipment_aftermath_result *result)
{
    const cg_battle_hit_actor *attacker;
    const cg_battle_hit_actor *victim;
    int status;

    if (!valid(actors) || result == NULL) return -1;
    memset(result, 0, sizeof(*result));
    status = equipment_roles(hit, death, &attacker, &victim);
    if (status != 1) return status;
    if (equipment == NULL || equipment->aftermath == NULL || equipment->aftermath->enemies != actors->enemies ||
        equipment->aftermath->floors != equipment->floors || equipment->aftermath->broken == NULL ||
        equipment->aftermath->broken->removal == NULL ||
        equipment->aftermath->broken->removal->skills != actors->skills) return -1;
    return cg_battle_equipment_aftermath(attacker->number, victim->number, equipment->aftermath, result);
}

static int counter_equipment_victim(const cg_battle_physical_hit_result *hit,
                                    const cg_battle_physical_death_result *death,
                                    const cg_battle_hit_actor **victim)
{
    if (hit == NULL || death == NULL || hit->hit_result < 0) return -1;
    *victim = hit->resolution.victim;
    if (*victim != &hit->attacker && *victim != &hit->defender) return -1;
    if (hit->resolution.outcome == 3 ||
        (death->resolution.removed && (*victim)->kind != 1 && (*victim)->kind != 3)) return 0;
    return hit->flags != INT32_C(0x10000000) && hit->flags != INT32_C(0x20000000) &&
            hit->flags != INT32_C(0x4000) && hit->flags != INT32_C(0x8000);
}

int cg_battle_physical_counter_equipment_restore(const cg_battle_physical_hit_result *hit,
                                                const cg_battle_physical_death_result *death,
                                                const cg_battle_physical_actor_context *actors,
                                                const cg_battle_physical_equipment_context *equipment,
                                                cg_battle_physical_equipment_result *result)
{
    const cg_battle_hit_actor *victim;
    cg_character_pool *characters;
    int status;

    if (!valid(actors) || result == NULL || death == NULL) return -1;
    memset(result, 0, sizeof(*result));
    result->flags = death->flags;
    status = counter_equipment_victim(hit, death, &victim);
    if (status != 1 || hit->damage < 1) return status < 0 ? status : 0;
    if (equipment == NULL || equipment->wear == NULL || equipment->floors == NULL || equipment->hints == NULL ||
        equipment->protection == NULL || equipment->types == NULL) return -1;
    characters = actors->skills->actors->characters;
    if (equipment->hints->characters != characters || equipment->protection->characters != characters ||
        equipment->types->characters != characters || equipment->hints->output != equipment->protection->output)
        return -1;
    if (victim->kind == 1 || victim->kind == 3) {
        if (cg_battle_equipment_wear_hit_output(characters, victim->number, equipment->wear, equipment->floors,
                                                equipment->hints, result->scans, &result->count) < 0) return -1;
    }
    else if (equipment->protection->enemies != actors->enemies || equipment->types->enemies != actors->enemies ||
        equipment->protection->items != actors->items || equipment->types->items != actors->items) return -1;
    status = cg_battle_equipment_restore_actors(hit->attacker.number, victim->number, actors->enemies, equipment->floors,
                                                equipment->protection, equipment->types,
                                                &result->restored, &result->durability);
    if (status < 0) return -1;
    result->flags |= result->durability.flags;
    return 1;
}

int cg_battle_physical_counter_equipment_aftermath(const cg_battle_physical_hit_result *hit,
                                                    const cg_battle_physical_death_result *death,
                                                    const cg_battle_physical_actor_context *actors,
                                                    const cg_battle_physical_equipment_context *equipment,
                                                    cg_battle_equipment_aftermath_result *result)
{
    const cg_battle_hit_actor *victim;
    int status;

    if (!valid(actors) || result == NULL) return -1;
    memset(result, 0, sizeof(*result));
    status = counter_equipment_victim(hit, death, &victim);
    if (status != 1) return status;
    if (equipment == NULL || equipment->aftermath == NULL || equipment->aftermath->enemies != actors->enemies ||
        equipment->aftermath->floors != equipment->floors || equipment->aftermath->broken == NULL ||
        equipment->aftermath->broken->removal == NULL ||
        equipment->aftermath->broken->removal->skills != actors->skills) return -1;
    return cg_battle_equipment_aftermath(hit->attacker.number, victim->number, equipment->aftermath, result);
}

int cg_battle_physical_status_options_read(int attacker, int weather, uint32_t packet_flags,
                                            const cg_battle_physical_actor_context *context,
                                            int32_t *scratch, cg_battle_physical_status_options *options)
{
    static const char *keys[4] = {"SR:", "CH:", "MD:", "SK:"};
    cg_battle_actor_state state;
    cg_character_runtime *owner;
    cg_character_skill_option_context suits = {0};
    const cg_tech_record *tech = NULL;
    const char *text = "";
    const char *marker;
    int32_t values[4] = {0, 0, -1, -1};
    uint32_t product;
    int parsed;
    int selected;
    int index;
    int i;

    if (!valid(context) || scratch == NULL || options == NULL ||
        (context->skills->techs->count != 0 && context->skills->techs->entries == NULL) ||
        cg_battle_actor_read(context->skills->actors, attacker, &state) != 1) return 0;
    options->ailment = -1;
    options->chance = options->duration = 0;
    index = cg_tech_find_index(context->skills->techs, state.tech[0]);
    if (index >= 0) {
        tech = context->skills->techs->entries + index;
        if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return 0;
        text = (const char *)tech->text[2];
    }
    owner = cg_character_pool_get(context->skills->actors->characters, attacker);
    if (owner != NULL && owner->state.integers[0] == 1) {
        if (owner->active_suit_count > 16) return 0;
        suits.suits = context->skills->suits;
        suits.active = owner->active_suits;
        suits.count = owner->active_suit_count;
        suits.random = context->skills->random;
        suits.context = context->skills->random_context;
    }
    else owner = NULL;
    for (i = 0; i < 4; ++i) {
        marker = strstr(text, keys[i]);
        if (marker != NULL) {
            parsed = i < 2 ? *scratch : -1;
            sscanf(marker + 3, "%d", &parsed);
            values[i] = parsed;
            if (i < 2) *scratch = parsed;
        }
        if (owner != NULL && tech != NULL && (i >= 2 || marker != NULL)) {
            if (!cg_character_skill_option_value(&owner->state, tech, keys[i], values[i], &suits,
                                                    values + i, &selected)) return 0;
            if (selected >= 0) owner->work_a94 = selected;
            if (i < 2) *scratch = values[i];
        }
        if (i == 2 && values[i] == 255) {
            if (context->skills->random == NULL) return 0;
            values[i] = context->skills->random(context->skills->random_context, 0, 5);
            if (values[i] < 0 || values[i] > 5) return 0;
        }
    }
    if (values[3] < 0 && tech != NULL) values[3] = tech->fields[2];
    options->ailment = values[2];
    options->chance = values[0];
    options->duration = values[1];
    switch (values[3]) {
    case 75: case 110: case 1003:
        if (options->ailment < 0) options->ailment = 0;
        break;
    case 76: case 77: case 78: case 79: case 80:
        if (options->ailment < 0) options->ailment = values[3] - 75;
        break;
    }
    if (values[3] == 1003) {
        if ((packet_flags & UINT32_C(2)) != 0) options->chance = 70;
        else if (weather == 6 || weather == 5) {
            product = (uint32_t)options->chance * (weather == 6 ? 3u : 81u);
            options->chance = (product <= INT32_MAX ? (int32_t)product :
                                -1 - (int32_t)(UINT32_MAX - product)) / (weather == 6 ? 4 : 100);
        }
    }
    return 1;
}

int cg_battle_physical_status_attack(int target, cg_battle_entry *effects_entry,
                                        cg_battle_physical_hit_result *hit, int weather,
                                        const cg_enemy_ai_table *tactics,
                                        const cg_battle_physical_actor_context *actors,
                                        const cg_battle_status_application_context *application,
                                        int32_t *scratch, uint32_t *packet_flags)
{
    cg_battle_status_application_actor victim;
    cg_battle_physical_status_options options;
    cg_battle_character_view view;
    cg_battle_actor_state source;
    cg_battle_actor_state state;
    cg_battle_hit_actor *hp_victim;
    int status;
    int i;

    if (!valid(actors) || hit == NULL || application == NULL || packet_flags == NULL ||
        scratch == NULL || application->skills != actors->skills || hit->hit_result < 0) return -1;
    if (hit->resolution.outcome == 3 || hit->flags == INT32_C(0x20000000) ||
        hit->flags == INT32_C(0x10000000)) return 0;
    hp_victim = hit->resolution.victim;
    if (hp_victim != &hit->attacker && hp_victim != &hit->defender) return -1;
    if (hp_victim->hp < 1) return 0;
    if (cg_battle_actor_read(actors->skills->actors, hit->attacker.number, &source) != 1) return -1;
    if (source.action[0] != 74 && source.action[0] != 32) return 0;
    if (hit->flags == INT32_C(0x2000) && hit->attacker.ranged) return 0;
    if (cg_battle_character_read(actors->targets->characters, target, &view) != 1 ||
        cg_battle_actor_read(actors->skills->actors, target, &state) != 1) return -1;
    if (view.type_state == 2 || effects_entry == NULL) return 0;
    if (state.battle != actors->battle->number || state.side < 0 || state.side > 1) return -1;
    for (i = 65; i <= 70; ++i) {
        if (effects_entry->fields[i] > 0) return 0;
    }
    if (!cg_battle_status_application_character_read(actors->skills->actors->characters, target, &victim) &&
        !cg_battle_enemy_status_application_read(actors->enemies, tactics, target, &victim)) return -1;
    if (!cg_battle_status_application_bind(&victim, actors->battle, state.side,
                                            actors->targets->characters, effects_entry)) return -1;
    if (!cg_battle_physical_status_options_read(hit->attacker.number, weather, *packet_flags,
                                                actors, scratch, &options)) return -1;
    if (options.ailment < 0) return 0;
    status = cg_battle_status_inflict(&victim, options.ailment, options.chance, options.duration,
                                        scratch, application);
    if (status == 1) {
        *packet_flags |= UINT32_C(0x80000);
        if (target == hit->attacker.number && hit->attacker.effects != NULL)
            cg_battle_entry_effects(effects_entry, hit->attacker.effects);
        if (target == hit->defender.number && hit->defender.effects != NULL)
            cg_battle_entry_effects(effects_entry, hit->defender.effects);
    }
    return status;
}

int cg_battle_physical_provoke_options_read(int attacker, const cg_battle_physical_actor_context *context,
                                            int32_t *scratch, cg_battle_physical_provoke_options *options)
{
    static const char *keys[4] = {"SR:", "SR2:", "CH:", "DD2:"};
    cg_battle_actor_state state;
    cg_character_runtime *owner;
    cg_character_skill_option_context suits = {0};
    const cg_tech_record *tech;
    const char *marker;
    int32_t *values[4];
    int parsed;
    int selected;
    int index;
    int i;

    if (!valid(context) || scratch == NULL || options == NULL ||
        (context->skills->techs->count != 0 && context->skills->techs->entries == NULL) ||
        cg_battle_actor_read(context->skills->actors, attacker, &state) != 1) return 0;
    memset(options, 0, sizeof(*options));
    index = cg_tech_find_index(context->skills->techs, state.tech[0]);
    if (index < 0) return 1;
    tech = context->skills->techs->entries + index;
    if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return 0;
    owner = cg_character_pool_get(context->skills->actors->characters, attacker);
    if (owner != NULL && owner->state.integers[0] == 1) {
        if (owner->active_suit_count > 16) return 0;
        suits.suits = context->skills->suits;
        suits.active = owner->active_suits;
        suits.count = owner->active_suit_count;
        suits.random = context->skills->random;
        suits.context = context->skills->random_context;
    }
    else owner = NULL;
    values[0] = &options->chance;
    values[1] = &options->trigger_rate;
    values[2] = &options->duration;
    values[3] = &options->parameter;
    for (i = 0; i < 4; ++i) {
        marker = strstr((const char *)tech->text[2], keys[i]);
        if (marker == NULL) continue;
        parsed = *scratch;
        sscanf(marker + 3, "%d", &parsed);
        *scratch = parsed;
        if (owner != NULL) {
            if (!cg_character_skill_option_value(&owner->state, tech, keys[i], *scratch, &suits, scratch, &selected))
                return 0;
            if (selected >= 0) owner->work_a94 = selected;
        }
        *values[i] = *scratch;
    }
    return 1;
}

static int provoke_entry(int attacker, int target, const cg_battle_physical_actor_context *context,
                            cg_battle_entry **entry)
{
    cg_battle_character_view source;
    cg_battle_character_view victim;
    cg_battle_actor_state state;
    int slot;

    if (!valid(context) || context->skills->random == NULL ||
        cg_battle_character_read(context->targets->characters, attacker, &source) != 1 ||
        cg_battle_character_read(context->targets->characters, target, &victim) != 1 ||
        cg_battle_actor_read(context->skills->actors, target, &state) != 1) return -1;
    if (victim.type_state == 2) return 0;
    slot = cg_battle_roster_slot(context->targets->roster, target, context->targets->characters);
    if (state.side < 0 || state.side > 1 || slot < 0 || slot >= 10) return 0;
    *entry = &context->battle->roster.entries[state.side][slot];
    return (*entry)->fields[50] > 0 ? 0 : 1;
}

static int provoke_roll(int attacker, cg_battle_entry *entry, const cg_battle_physical_provoke_options *options,
                            const cg_battle_physical_actor_context *context)
{
    int draw = context->skills->random(context->skills->random_context, 0, 9999);

    if (draw < 0 || draw > 9999) return -1;
    if (draw >= options->chance) return 0;
    entry->fields[49] = attacker;
    entry->fields[50] = options->duration;
    entry->fields[51] = options->trigger_rate;
    entry->fields[52] = options->parameter;
    entry->fields[53] = 0;
    return 1;
}

int cg_battle_physical_provoke(int attacker, int target,
                                const cg_battle_physical_provoke_options *options,
                                const cg_battle_physical_actor_context *context)
{
    cg_battle_entry *entry;
    int status;

    if (options == NULL) return -1;
    status = provoke_entry(attacker, target, context, &entry);
    if (status != 1) return status;
    return provoke_roll(attacker, entry, options, context);
}

int cg_battle_physical_provoke_skill(int attacker, int target,
                                    const cg_battle_physical_actor_context *context, int32_t *scratch)
{
    cg_battle_entry *entry;
    cg_battle_physical_provoke_options options;
    int status;

    if (scratch == NULL) return -1;
    status = provoke_entry(attacker, target, context, &entry);
    if (status != 1) return status;
    if (!cg_battle_physical_provoke_options_read(attacker, context, scratch, &options)) return -1;
    return provoke_roll(attacker, entry, &options, context);
}

int cg_battle_physical_provoke_hit(int target, const cg_battle_physical_hit_result *hit,
                                    const cg_battle_physical_actor_context *context, int32_t *scratch)
{
    cg_battle_actor_state source;
    const cg_battle_hit_actor *victim;

    if (!valid(context) || hit == NULL || scratch == NULL || hit->hit_result < 0) return -1;
    if (hit->resolution.outcome == 3 || hit->flags == INT32_C(0x20000000) ||
        hit->flags == INT32_C(0x10000000)) return 0;
    victim = hit->resolution.victim;
    if (victim != &hit->attacker && victim != &hit->defender) return -1;
    if (victim->hp < 1) return 0;
    if (cg_battle_actor_read(context->skills->actors, hit->attacker.number, &source) != 1) return -1;
    if (source.action[0] != 4001 || (hit->flags == INT32_C(0x2000) && hit->attacker.ranged)) return 0;
    return cg_battle_physical_provoke_skill(hit->attacker.number, target, context, scratch);
}

static int panic_option(cg_character_runtime *owner, const cg_tech_record *tech, const char *key,
                            const cg_battle_skill_context *skills, int32_t *scratch, int32_t *value)
{
    cg_character_skill_option_context suits = {0};
    const char *marker;
    int parsed;
    int selected;

    if (tech == NULL) return 1;
    marker = strstr((const char *)tech->text[2], key);
    if (marker == NULL) return 1;
    parsed = *scratch;
    sscanf(marker + 3, "%d", &parsed);
    *scratch = parsed;
    if (owner != NULL) {
        if (owner->active_suit_count > 16) return 0;
        suits.suits = skills->suits;
        suits.active = owner->active_suits;
        suits.count = owner->active_suit_count;
        suits.random = skills->random;
        suits.context = skills->random_context;
        if (!cg_character_skill_option_value(&owner->state, tech, key, *scratch, &suits,
                                                scratch, &selected)) return 0;
        if (selected >= 0) owner->work_a94 = selected;
    }
    *value = *scratch;
    return 1;
}

int cg_battle_physical_pierce_next(int position, int target, int secondary,
                                    const cg_battle_physical_calculation_result *calculated,
                                    const cg_battle_physical_hit_result *hit,
                                    const cg_battle_physical_calculation_context *context,
                                    uint32_t *flags, int *next)
{
    const cg_battle_physical_actor_context *actors;
    cg_battle_character_view view;
    cg_battle_actor_state source;
    cg_character_runtime *owner;
    const cg_tech_record *tech = NULL;
    int32_t scratch = 0;
    int32_t rate = 0;
    int number;
    int index;

    if (calculated == NULL || hit == NULL || context == NULL || context->damage_factor == NULL ||
        flags == NULL || next == NULL || position < 0 || position >= 20 || target < 0 || target >= 20) return -1;
    actors = context->actors;
    if (!valid(actors)) return -1;
    *next = -1;
    if (secondary || target % 10 < 5 || calculated->strike.cover_position >= 0 ||
        hit->resolution.outcome == 3 || hit->flags == INT32_C(0x2000) || hit->flags == INT32_C(0x4000) ||
        hit->flags == INT32_C(0x8000) || hit->flags == INT32_C(0x10000000) ||
        hit->flags == INT32_C(0x20000000) || position == target - 5) return 0;
    number = cg_battle_roster_character(&actors->battle->roster, target - 5, actors->targets->characters);
    if (cg_battle_character_read(actors->targets->characters, number, &view) != 1 ||
        (view.flags & 1u) != 0 || view.state == 5) return 0;
    if (cg_battle_actor_read(actors->skills->actors, calculated->attacker.actor.number, &source) != 1) return -1;
    index = cg_tech_find_index(actors->skills->techs, source.tech[0]);
    if (index >= 0) {
        tech = actors->skills->techs->entries + index;
        if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return -1;
    }
    owner = cg_character_pool_get(actors->skills->actors->characters, calculated->attacker.actor.number);
    if (owner != NULL && owner->state.integers[0] != 1) owner = NULL;
    if (!panic_option(owner, tech, "SR:", actors->skills, &scratch, &rate)) return -1;
    *flags |= UINT32_C(0x80000);
    *context->damage_factor = (float)((double)(float)rate / 100.0);
    *next = target - 5;
    return 1;
}

int cg_battle_physical_panic_hit(int target, cg_battle_entry *effects_entry,
                                    cg_battle_physical_hit_result *hit, const cg_enemy_ai_table *tactics,
                                    const cg_battle_physical_actor_context *actors,
                                    const cg_battle_status_application_context *application,
                                    int32_t *scratch, uint32_t *packet_flags, uint32_t *extra_value)
{
    static const int ailments[5] = {-1, 1, 3, 4, 5};
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    cg_battle_actor_state source;
    cg_battle_actor_state state;
    cg_battle_character_view view;
    cg_battle_status_application_actor victim;
    const cg_battle_hit_actor *hp_victim;
    const cg_tech_record *tech = NULL;
    int32_t chance = 0;
    int32_t duration = 3;
    int32_t cost;
    int32_t fp;
    uint32_t product;
    uint32_t sealed = 0;
    int index;
    int choice;
    int status;
    int i;

    if (!valid(actors) || hit == NULL || application == NULL || packet_flags == NULL || extra_value == NULL ||
        scratch == NULL || application->skills != actors->skills || hit->hit_result < 0 ||
        actors->skills->random == NULL) return -1;
    *extra_value = 0;
    if (hit->resolution.outcome == 3 || hit->flags == INT32_C(0x20000000) ||
        hit->flags == INT32_C(0x10000000)) return 0;
    hp_victim = hit->resolution.victim;
    if (hp_victim != &hit->attacker && hp_victim != &hit->defender) return -1;
    if (hp_victim->hp < 1) return 0;
    if (cg_battle_actor_read(actors->skills->actors, hit->attacker.number, &source) != 1) return -1;
    if (source.action[0] != 25) return 0;
    owner = cg_character_pool_get(actors->skills->actors->characters, hit->attacker.number);
    if (owner != NULL && owner->state.integers[0] == 1) fp = owner->state.integers[10];
    else {
        owner = NULL;
        pet = cg_character_pool_pet_by_number(actors->skills->actors->characters, hit->attacker.number);
        if (pet != NULL) fp = pet->pet.fields[10];
        else {
            enemy = cg_battle_enemy_get(actors->enemies, hit->attacker.number);
            if (enemy == NULL) return -1;
            fp = enemy->state.integers[10];
        }
    }
    if (!cg_battle_skill_fp_cost(hit->attacker.number, actors->skills, &cost)) return -1;
    if (cost > fp) return 0;
    index = cg_tech_find_index(actors->skills->techs, source.tech[0]);
    if (index >= 0) {
        tech = actors->skills->techs->entries + index;
        if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return -1;
    }
    if (!panic_option(owner, tech, "SR:", actors->skills, scratch, &chance)) return -1;
    if (cg_battle_character_read(actors->targets->characters, target, &view) != 1 ||
        cg_battle_actor_read(actors->skills->actors, target, &state) != 1) return -1;
    if (view.type_state == 2 || effects_entry == NULL) return 0;
    for (i = 65; i <= 70; ++i) {
        if (effects_entry->fields[i] > 0) return 0;
    }
    if (!cg_battle_status_application_character_read(actors->skills->actors->characters, target, &victim) &&
        !cg_battle_enemy_status_application_read(actors->enemies, tactics, target, &victim)) return -1;
    if (state.battle != actors->battle->number ||
        !cg_battle_status_application_bind(&victim, actors->battle, state.side,
                                            actors->targets->characters, effects_entry)) return -1;
    victim.slot = cg_battle_roster_position(&actors->battle->roster, target, actors->targets->characters);
    if (!panic_option(owner, tech, "CH:", actors->skills, scratch, &duration)) return -1;
    choice = actors->skills->random(actors->skills->random_context, 0, 4);
    if (choice < 0 || choice > 4) return -1;
    if (choice == 0) return 0;
    if (choice == 4) {
        if (victim.roster_entry == NULL ||
            (victim.roster_entry->character != target &&
             (victim.kind != 3 || victim.rider < 0 || victim.roster_entry->character != victim.rider))) return 0;
        if (application->select_sealed != NULL) sealed = application->select_sealed(application->context, target);
        else if (cg_battle_skill_select_sealed(target, victim.kind, victim.techs, victim.tactics,
                                                actors->skills, &sealed) < 0) return -1;
        if (sealed == 0) return 0;
    }
    product = (uint32_t)chance * 100u;
    chance = product <= INT32_MAX ? (int32_t)product : -1 - (int32_t)(UINT32_MAX - product);
    status = cg_battle_status_panic_inflict(&victim, ailments[choice], chance, duration, sealed, scratch, application);
    if (status == 1) {
        *extra_value = (uint32_t)ailments[choice] + 1u;
        *packet_flags |= UINT32_C(0x80000);
        if (target == hit->attacker.number && hit->attacker.effects != NULL)
            cg_battle_entry_effects(effects_entry, hit->attacker.effects);
        if (target == hit->defender.number && hit->defender.effects != NULL)
            cg_battle_entry_effects(effects_entry, hit->defender.effects);
    }
    return status;
}

int cg_battle_physical_counter_trigger(int position, int target_position,
                                        const cg_battle_physical_actor_context *context,
                                        cg_battle_physical_counter_trigger_result *result)
{
    cg_battle_physical_actor actor;
    cg_battle_physical_actor target;
    cg_battle_character_view source_view;
    cg_battle_character_view target_view;
    cg_battle_actor_state state;
    cg_battle_entry *entry;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    const cg_tech_record *tech;
    int32_t base;
    int32_t bonus;
    int32_t level;
    int32_t parsed = 50;
    int number;
    int victim;
    int index;

    if (!valid(context) || result == NULL ||
        (context->targets->random_u32 == NULL && context->skills->random == NULL)) return -1;
    memset(result, 0, sizeof(*result));
    result->actor = result->target = result->draw = -1;
    number = cg_battle_roster_character(&context->battle->roster, position, context->targets->characters);
    victim = cg_battle_roster_character(&context->battle->roster, target_position, context->targets->characters);
    if (cg_battle_character_read(context->targets->characters, number, &source_view) != 1 ||
        cg_battle_character_read(context->targets->characters, victim, &target_view) != 1 ||
        source_view.hp < 1 || target_view.hp < 1) return 0;
    if (!cg_battle_physical_actor_read(number, context, &actor) ||
        !cg_battle_physical_actor_read(victim, context, &target)) return -1;
    result->actor = number;
    result->target = victim;
    if (source_view.kind == 1 || source_view.kind == 3) {
        if (cg_battle_actor_read(context->skills->actors, number, &state) != 1) return -1;
        entry = resource_hit_effects_entry(context, number, source_view.kind, &state);
        cg_battle_entry_effects(entry, &actor.effects);
        actor.actor.damage.effects = entry == NULL ? NULL : &actor.effects;
    }
    if (!cg_battle_strike_counter_allowed(&actor.actor, &target.actor, source_view.hp, target_view.hp)) return 0;
    result->against_steal = target.actor.damage.action == 64;
    if (result->against_steal) {
        result->rate = 50;
        if (cg_battle_actor_read(context->skills->actors, victim, &state) != 1) return -1;
        index = cg_tech_find_index(context->skills->techs, state.tech[0]);
        if (index >= 0) {
            tech = context->skills->techs->entries + index;
            if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return -1;
            owner = cg_character_pool_get(context->skills->actors->characters, victim);
            if (owner != NULL && owner->state.integers[0] != 1) owner = NULL;
            if (!panic_option(owner, tech, "AR:", context->skills, &parsed, &result->rate)) return -1;
        }
    }
    else {
        owner = cg_character_pool_get(context->skills->actors->characters, number);
        if (owner != NULL && owner->state.integers[0] == 1) {
            base = owner->details.fields[1];
            bonus = owner->work_730;
        }
        else {
            pet = cg_character_pool_pet_by_number(context->skills->actors->characters, number);
            if (pet != NULL) {
                base = pet->status.combat[1];
                bonus = pet->work_730;
            }
            else {
                enemy = cg_battle_enemy_get(context->enemies, number);
                if (enemy == NULL) return -1;
                base = enemy->details.fields[1];
                bonus = enemy->modifiers[7];
            }
        }
        if (cg_battle_actor_read(context->skills->actors, number, &state) != 1) return -1;
        index = cg_tech_find_index(context->skills->techs, state.tech[0]);
        level = index < 0 ? -1 : context->skills->techs->entries[index].fields[3];
        result->rate = cg_battle_strike_counter_rate(&actor.actor, base, bonus, context->battle->work_70, level);
    }
    if (context->targets->random_u32 != NULL) {
        if (!cg_battle_skill_reverse_draw(context->targets->random_u32,
                context->targets->random_context, &result->draw)) return -1;
    } else result->draw = context->skills->random(context->skills->random_context, 0, 99);
    if (result->draw < 0 || result->draw > 99) return -1;
    if (result->rate <= result->draw + !result->against_steal) return 0;
    if (cg_battle_actor_read(context->skills->actors, number, &state) != 1) return -1;
    return (state.flags & UINT32_C(0x80)) == 0;
}

typedef struct {
    int32_t *attack;
    int32_t *defense;
    int32_t *critical;
    int32_t *accuracy;
} counter_modifiers;

static int counter_fields(int number, const cg_battle_physical_actor_context *context, counter_modifiers *out)
{
    cg_character_runtime *owner = cg_character_pool_get(context->skills->actors->characters, number);
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;

    if (owner != NULL) {
        out->attack = &owner->work_70c;
        out->defense = &owner->work_710;
        out->critical = &owner->work_724;
        out->accuracy = &owner->work_728;
    }
    else {
        pet = cg_character_pool_pet_by_number(context->skills->actors->characters, number);
        if (pet != NULL) {
            out->attack = &pet->work_70c;
            out->defense = &pet->work_710;
            out->critical = &pet->work_724;
            out->accuracy = &pet->work_728;
        }
        else {
            enemy = cg_battle_enemy_get(context->enemies, number);
            if (enemy == NULL) return 0;
            out->attack = enemy->modifiers;
            out->defense = enemy->modifiers + 1;
            out->critical = enemy->modifiers + 4;
            out->accuracy = enemy->modifiers + 5;
        }
    }
    return 1;
}

int cg_battle_physical_counter_prepare(int actor, int target,
                                        const cg_battle_physical_actor_context *context,
                                        float *damage_factor, int *weather,
                                        cg_battle_physical_counter_override *saved)
{
    cg_battle_actor_state state;
    cg_battle_magic_weapon weapon = {0};
    counter_modifiers source;
    counter_modifiers victim;
    volatile float percent;

    if (!valid(context) || damage_factor == NULL || weather == NULL || saved == NULL ||
        cg_battle_actor_read(context->skills->actors, actor, &state) != 1 ||
        !cg_battle_magic_weapon_read(actor, context->ai, &weapon) ||
        !counter_fields(actor, context, &source) || !counter_fields(target, context, &victim)) return -1;
    memset(saved, 0, sizeof(*saved));
    saved->actor = actor;
    saved->target = target;
    saved->action = state.action[0];
    *weather = weapon.type;
    if ((uint32_t)state.action[0] - 41u < 2u) return 1;
    saved->changed = 1;
    saved->attack_bonus = *source.attack;
    saved->critical_bonus = *source.critical;
    saved->accuracy_bonus = *source.accuracy;
    percent = (float)((double)*damage_factor * 100.0);
    saved->factor_percent = percent >= INT32_MIN && (double)percent < 2147483648.0 ? (int32_t)percent : INT32_MIN;
    *source.attack = *source.critical = *source.accuracy = 0;
    *victim.defense = 0;
    *damage_factor = 1.0f;
    state.action[0] = 4;
    return cg_battle_actor_write(context->skills->actors, actor, &state) == 1 ? 1 : -1;
}

int cg_battle_physical_counter_restore(const cg_battle_physical_counter_override *saved,
                                        const cg_battle_physical_actor_context *context,
                                        float *damage_factor, int32_t *damage)
{
    cg_battle_actor_state state;
    counter_modifiers source;
    counter_modifiers victim;
    double adjusted;

    if (!valid(context) || saved == NULL || damage_factor == NULL || damage == NULL) return -1;
    if (saved->changed) {
        if (!counter_fields(saved->actor, context, &source) || !counter_fields(saved->target, context, &victim) ||
            cg_battle_actor_read(context->skills->actors, saved->actor, &state) != 1) return -1;
        *source.attack = saved->attack_bonus;
        *source.critical = saved->critical_bonus;
        *source.accuracy = saved->accuracy_bonus;
        *victim.defense = 0;
        *damage_factor = (float)((double)saved->factor_percent * 0.01);
        state.action[0] = saved->action;
        if (cg_battle_actor_write(context->skills->actors, saved->actor, &state) != 1) return -1;
    }
    if (*damage < 1) *damage = 0;
    else if (saved->action != 42) {
        adjusted = (double)*damage * 0.75;
        *damage = adjusted < 1.0 ? 1 : (int32_t)adjusted;
    }
    return 1;
}

int cg_battle_physical_counter_calculate(const cg_battle_physical_counter_trigger_result *trigger,
                                            const cg_battle_physical_calculation_context *context,
                                            float *damage_factor, int *weather,
                                            cg_battle_physical_calculation_result *result)
{
    cg_battle_physical_counter_override saved;
    cg_battle_strike_context strike;
    int position;
    float secondary = 1.0f;
    int status;
    int restored;

    if (trigger == NULL || context == NULL || !valid(context->actors) || context->strike == NULL ||
        context->tribes == NULL || context->tribes->characters != context->actors->skills->actors->characters ||
        damage_factor == NULL || weather == NULL || result == NULL) return -1;
    memset(result, 0, sizeof(*result));
    if (cg_battle_physical_counter_prepare(trigger->actor, trigger->target, context->actors,
                                            damage_factor, weather, &saved) != 1) return -1;
    if (!cg_battle_physical_actor_read(trigger->actor, context->actors, &result->attacker) ||
        !cg_battle_physical_actor_read(trigger->target, context->actors, &result->original)) {
        cg_battle_physical_counter_restore(&saved, context->actors, damage_factor, &result->strike.damage);
        return -1;
    }
    position = cg_battle_roster_position(&context->actors->battle->roster, trigger->actor,
                                         context->actors->targets->characters);
    if (cg_battle_turn_secondary_factor(&context->actors->battle->roster, position,
            context->actors->targets->characters, &secondary) < 0) {
        cg_battle_physical_counter_restore(&saved, context->actors, damage_factor, &result->strike.damage);
        return -1;
    }
    if (context->secondary_factor != NULL) *context->secondary_factor = secondary;
    strike_weapon_class(&result->attacker.actor, context->actors->ai, weather);
    strike = strike_with_field(context);
    strike.skills = context->actors->skills;
    strike.damage_factor = *damage_factor;
    strike.secondary_factor = secondary;
    strike.tribe_rate = cg_battle_strike_tribe_rate;
    strike.tribe_context = (void *)context->tribes;
    result->strike.cover_position = -2;
    status = cg_battle_strike_calculate(&result->attacker.actor, &result->original.actor, -1, &strike, &result->strike);
    *damage_factor = strike.damage_factor;
    if (status && context->dodge_rate != NULL) *context->dodge_rate = result->strike.dodge_rate;
    if (!cg_battle_physical_strike_write(&result->original.actor, context->actors)) status = 0;
    if (status && !damage_modifier(trigger->actor, context->actors, &result->strike.damage)) status = 0;
    restored = cg_battle_physical_counter_restore(&saved, context->actors, damage_factor, &result->strike.damage);
    if (saved.changed) {
        result->attacker.actor.damage.action = saved.action;
        result->attacker.actor.damage.attack_bonus = saved.attack_bonus;
        result->attacker.actor.critical_bonus = saved.critical_bonus;
        result->attacker.actor.accuracy_bonus = saved.accuracy_bonus;
    }
    return status && restored == 1 ? 1 : -1;
}

int cg_battle_physical_counter_settle(cg_battle_physical_hit_result *hit, uint32_t display_flags,
                                        const cg_battle_physical_actor_context *actors,
                                        const cg_battle_death_resolution_context *death,
                                        const cg_battle_magic_death_notifications *notifications,
                                        cg_battle_physical_death_result *result)
{
    const cg_battle_death_context *context;
    const cg_battle_hit_actor *victim;
    int32_t work_830;
    int source_position;
    int target_position;
    int draw;

    if (!valid(actors) || hit == NULL || result == NULL || hit->hit_result < 0 || hit->hit_result > 2 ||
        death == NULL || death->settlement == NULL || death->settlement->death == NULL) return -1;
    context = death->settlement->death;
    if (context->battle != actors->battle || context->characters != actors->targets->characters ||
        context->skills != actors->skills || death->settlement->enemies != actors->enemies) return -1;
    victim = hit->resolution.victim;
    if (victim != &hit->attacker && victim != &hit->defender) return -1;
    memset(result, 0, sizeof(*result));
    result->flags = display_flags | hit->resolution.status_flags;
    result->pet_change.owner = result->pet_change.previous_pet = -1;
    if (victim->hp > 0) return 0;
    if (!cg_battle_settlement_credit_tag((void *)death->settlement, victim->number, &work_830)) return -1;
    source_position = cg_battle_roster_position(&actors->battle->roster, hit->attacker.number, context->characters);
    target_position = cg_battle_roster_position(&actors->battle->roster, victim->number, context->characters);
    if (cg_battle_skill_kill_fame(actors->battle, source_position, target_position, work_830,
                                    context->characters, actors->skills->jobs, context->fame) != 1) return -1;
    if ((victim->flags & UINT32_C(0x40)) != 0) hit->hit_result = 1;
    else if (victim->kind != 1 && (result->flags & UINT32_C(2)) != 0) {
        if (actors->skills->random == NULL) return -1;
        draw = actors->skills->random(actors->skills->random_context, 1, 100);
        if (draw < 1 || draw > 100) return -1;
        if (draw < 50) hit->hit_result = 1;
    }
    return cg_battle_settlement_counter_death(victim->number, hit->attacker.number, hit->hit_result == 0 ? 0 : 1,
                                                result->flags, work_830, death, notifications, result);
}

int cg_battle_physical_counter_execute(int position, int target_position,
                                        const cg_battle_physical_counter_execution_context *context,
                                        cg_battle_physical_counter_execution_result *result)
{
    const cg_battle_physical_calculation_context *calculation;
    const cg_battle_physical_actor_context *actors;
    cg_battle_entry *entry;
    uint32_t flags;
    int status;
    int side;
    int slot;

    if (context == NULL || result == NULL || context->calculation == NULL || context->output == NULL ||
        context->damage_factor == NULL || context->weather == NULL ||
        (context->messages_enabled && (context->message_prepare == NULL || context->broadcast == NULL))) return -1;
    calculation = context->calculation;
    actors = calculation->actors;
    if (!valid(actors)) return -1;
    memset(result, 0, sizeof(*result));
    if ((position < 0 || (position >= 20 && position != 50 && position != 51)) ||
        target_position < 0 || target_position >= 20) return 0;
    status = cg_battle_physical_counter_trigger(position, target_position, actors, &result->trigger);
    if (status != 1) return status;
    if (cg_battle_physical_counter_calculate(&result->trigger, calculation, context->damage_factor,
                                            context->weather, &result->calculated) != 1) return -1;
    status = cg_battle_physical_counter_apply(&result->calculated, actors, context->gates,
                                                context->injury, &result->hit);
    result->performed = 1;
    if (status != 1) return status;
    status = cg_battle_physical_counter_flags(&result->calculated, &result->hit, calculation, &flags);
    if (status != 1) return status;
    if (context->messages_enabled &&
        (context->message_prepare(context->context, &result->trigger, &result->hit,
                                    result->message, sizeof(result->message)) != 1 ||
         memchr(result->message, '\0', sizeof(result->message)) == NULL)) return -1;
    status = cg_battle_physical_counter_settle(&result->hit, flags, actors, context->death,
                                                context->notifications, &result->death);
    if (status < 0) return status;
    if (cg_battle_physical_counter_equipment_restore(&result->hit, &result->death, actors,
                                                        context->equipment, &result->equipment) < 0) return -1;
    if (cg_battle_physical_output(position, target_position, 2, result->equipment.flags,
                                    &result->hit, context->output) != 1) return -1;
    if (cg_battle_physical_counter_equipment_aftermath(&result->hit, &result->death, actors,
                                                        context->equipment, &result->aftermath) < 0) return -1;
    if (context->messages_enabled &&
        context->broadcast(context->context, actors->battle->number, result->message) != 1) return -1;
    if (result->hit.hit_result != 0) {
        side = target_position >= 10;
        slot = target_position - side * 10;
        entry = &actors->battle->roster.entries[side][slot];
        entry->fields[3] |= 1;
    }
    result->finished = 1;
    return result->hit.resolution.victim->hp > 0;
}

int cg_battle_physical_counter_callback(void *context, int position, int target_position)
{
    cg_battle_physical_counter_execution_result result;

    return cg_battle_physical_counter_execute(position, target_position, context, &result);
}

int cg_battle_physical_command_counter_allowed(int action, int weather, uint32_t weather_flags)
{
    if ((uint32_t)weather - 4u < 3u || (weather_flags & UINT32_C(0x70)) != 0) return 0;
    switch (action) {
    case 18: case 24: case 27: case 28: case 33: case 38: case 4000:
        return 0;
    default:
        return 1;
    }
}

int cg_battle_physical_command_counters(int position, int *target_position, int limit,
                                        const cg_battle_physical_header_context *header,
                                        const cg_battle_physical_counter_execution_context *counter,
                                        cg_battle_physical_command_counter_result *result)
{
    const cg_battle_physical_actor_context *actors;
    cg_battle_actor_state source;
    uint32_t flags;
    int number;
    int temporary;
    int status;

    if (header == NULL || counter == NULL || counter->calculation == NULL || target_position == NULL ||
        result == NULL || !valid(header->actors) || header->actors != counter->calculation->actors ||
        header->weather == NULL || header->weather != counter->weather || header->weather_flags == NULL)
        return -1;
    actors = header->actors;
    number = cg_battle_roster_character(&actors->battle->roster, position, actors->targets->characters);
    memset(result, 0, sizeof(*result));
    result->position = position;
    while (result->continuations < limit) {
        if (actors->battle->work_1e70 != 0 && actors->battle->work_1e6c <= result->continuations) break;
        if (cg_battle_actor_read(actors->skills->actors, number, &source) != 1) break;
        if ((uint32_t)*header->weather - 4u < 3u) break;
        if (!header->weather_flags(header->context, *header->weather, &flags)) return -1;
        if (!cg_battle_physical_command_counter_allowed(source.action[0], *header->weather, flags)) break;
        status = cg_battle_physical_counter_execute(*target_position, result->position, counter, &result->last);
        ++result->attempts;
        if (status < 0) return -1;
        if (status == 0) break;
        ++result->continuations;
        temporary = *target_position;
        *target_position = result->position;
        result->position = temporary;
    }
    result->finished = 1;
    return 1;
}

int cg_battle_physical_bind_steal_counter(cg_battle_physical_counter_execution_context *counter,
                                            cg_battle_steal_execution_context *steal)
{
    const cg_battle_physical_actor_context *actors;
    const cg_battle_steal_start_context *start;

    if (counter == NULL || steal == NULL || counter->calculation == NULL || steal->start == NULL) return 0;
    actors = counter->calculation->actors;
    start = steal->start;
    if (!valid(actors) || start->loot == NULL || start->loot->battle != actors->battle ||
        start->loot->characters != actors->targets->characters || start->loot->items != actors->items ||
        start->skills != actors->skills || start->targets != actors->targets || start->enemies != actors->enemies ||
        start->output != counter->output || steal->damage_factor != counter->damage_factor ||
        steal->weather != counter->weather) return 0;
    steal->counter = cg_battle_physical_counter_callback;
    steal->counter_context = counter;
    return 1;
}

int cg_battle_physical_bind_extort_counter(cg_battle_physical_counter_execution_context *counter,
                                            cg_battle_extort_context *extort)
{
    const cg_battle_physical_actor_context *actors;
    const cg_battle_steal_start_context *start;

    if (counter == NULL || extort == NULL || counter->calculation == NULL || extort->start == NULL ||
        (extort->context != NULL && extort->context != counter)) return 0;
    actors = counter->calculation->actors;
    start = extort->start;
    if (!valid(actors) || start->loot == NULL || start->loot->battle != actors->battle ||
        start->loot->characters != actors->targets->characters || start->loot->items != actors->items ||
        start->skills != actors->skills || start->targets != actors->targets || start->enemies != actors->enemies ||
        start->output != counter->output) return 0;
    extort->counter = cg_battle_physical_counter_callback;
    extort->context = counter;
    return 1;
}

int cg_battle_physical_finish(const cg_battle_physical_calculation_result *calculated,
                                const cg_battle_physical_hit_result *hit,
                                const cg_battle_physical_death_result *death,
                                const cg_battle_physical_finish_options *options,
                                const cg_battle_physical_finish_context *context,
                                cg_battle_physical_finish_result *result)
{
    int status;

    if (calculated == NULL || hit == NULL || death == NULL || options == NULL || context == NULL ||
        result == NULL || !valid(context->actors) || context->output == NULL || hit->hit_result < 0 ||
        calculated->strike.cover_position < -2 || calculated->strike.cover_position >= 20) return -1;
    if (options->format != 0 && options->format != 1 && options->format != 2 &&
        options->format != 3 && options->format != 5 && options->format != 6) return -1;
    memset(result, 0, sizeof(*result));
    result->code = -1;
    if (cg_battle_physical_equipment_restore(calculated, hit, death, context->actors,
                                            context->equipment, &result->equipment) < 0) return -1;
    if (options->format == 6) {
        status = cg_battle_physical_output_projectile(options->target_position, options->projectile.status,
                                                        options->projectile.applied, result->equipment.flags,
                                                        hit, context->actors, context->output);
    }
    else {
        status = cg_battle_physical_output(options->position, options->target_position, options->format,
                                            result->equipment.flags, hit, context->output);
    }
    if (status != 1) return -1;
    if (cg_battle_physical_equipment_aftermath(hit, death, context->actors, context->equipment,
                                                &result->aftermath) < 0) return -1;
    status = cg_battle_physical_output_cover(calculated->strike.cover_position, result->equipment.flags,
                                            context->output);
    if (status < 0) return -1;
    if (options->extra_tail &&
        cg_battle_output_append(context->output, "%X|", (unsigned)options->extra_value) < 0) return -1;
    result->code = status;
    result->finished = 1;
    return status;
}

int cg_battle_physical_execute(int position, int target_position, int format,
                                const cg_battle_physical_execution_context *context,
                                int32_t *scratch, cg_battle_physical_execution_result *result)
{
    const cg_battle_physical_hit_execution_context *execution;
    cg_battle_physical_resolution_context resolution;
    cg_battle_physical_finish_options options = {0};

    if (context == NULL || context->resolution == NULL || context->resolution->hit == NULL ||
        context->resolution->hit->calculation == NULL || context->finish == NULL ||
        result == NULL || scratch == NULL) return -1;
    execution = context->resolution->hit;
    if (context->finish->actors != execution->calculation->actors || context->finish->output == NULL ||
        (format != 0 && format != 1 && format != 2 && format != 3 && format != 5 && format != 6)) return -1;
    memset(result, 0, sizeof(*result));
    if (cg_battle_physical_execute_hit(position, target_position, execution, scratch, &result->hit) != 1)
        return -1;
    resolution = *context->resolution;
    if (execution->calculation->weather != NULL) resolution.weather = *execution->calculation->weather;
    if (cg_battle_physical_resolve_hit(&result->hit, &resolution, scratch, &result->death) != 1)
        return -1;
    options.position = position;
    options.target_position = target_position;
    options.format = format;
    options.projectile = result->hit.projectile;
    options.extra_tail = result->hit.hit.attacker.action == 25;
    options.extra_value = result->hit.extra_value;
    return cg_battle_physical_finish(&result->hit.calculated, &result->hit.hit, &result->death,
                                        &options, context->finish, &result->finish);
}

int cg_battle_physical_retry(const cg_battle_physical_retry_options *options,
                            const cg_battle_physical_retry_context *context,
                            cg_battle_physical_retry_result *result)
{
    const cg_battle_physical_actor_context *actors;
    const cg_battle_physical_calculation_context *calculation;
    cg_battle_actor_state state;
    cg_battle_character_view view;
    int32_t rate;
    uint32_t sum;
    int number;
    int attacker;
    int defender;
    int replacement;
    int accepted;
    int status;
    int i;

    if (options == NULL || context == NULL || result == NULL || context->attack == NULL ||
        context->attack->resolution == NULL || context->attack->resolution->hit == NULL ||
        context->attack->resolution->hit->calculation == NULL || context->fame_accepted == NULL ||
        context->scratch == NULL || options->targets == NULL || options->count < 1 || options->count > 40 ||
        options->groups < 0 || options->groups > 40 ||
        options->index < 0 || options->index >= options->count ||
        (options->format != 0 && options->format != 1 && options->format != 2 && options->format != 3 &&
         options->format != 5 && options->format != 6)) return -1;
    calculation = context->attack->resolution->hit->calculation;
    actors = calculation->actors;
    if (!valid(actors)) return -1;
    number = cg_battle_roster_character(&actors->battle->roster, options->position, actors->targets->characters);
    memset(result, 0, sizeof(*result));
    result->last_result = -1;
    while (result->attempts < 200) {
        status = cg_battle_physical_attack_allowed(options->position, options->targets[options->index], actors,
                                                    &attacker, &defender);
        if (status < 0) return -1;
        result->last_result = -1;
        if (status == 1) {
            result->last_result = cg_battle_physical_execute(options->position, options->targets[options->index],
                                                            options->format, context->attack, context->scratch,
                                                            &result->last);
            if (result->last_result < 0) return -1;
        }
        ++result->attempts;
        if (cg_battle_actor_read(actors->skills->actors, number, &state) != 1 ||
            cg_battle_character_read(actors->targets->characters, number, &view) != 1) {
            result->stopped = 1;
            break;
        }
        if (state.action[0] == 33) {
            if (result->last_result == 2) break;
            if (calculation->damage_factor == NULL ||
                !cg_battle_skill_damage_rate(number, NULL, actors->skills, &rate)) return -1;
            sum = (uint32_t)rate + 100u;
            rate = sum <= INT32_MAX ? (int32_t)sum : -1 - (int32_t)(UINT32_MAX - sum);
            *calculation->damage_factor = (float)((double)rate * 0.01);
        }
        if ((view.flags & 1u) != 0 || view.hp < 1) {
            result->stopped = 1;
            break;
        }
        if (result->last_result != -1 || state.action[0] == 18 || state.action[0] == 4000) break;
        replacement = cg_battle_target_retarget(actors->targets, options->position, options->original_target);
        if (replacement == -2) return -1;
        options->targets[options->index] = replacement;
        if (replacement < 0) {
            result->last_result = 0;
            result->retarget_failed = 1;
            break;
        }
        if (options->format == 0) {
            for (i = options->index + 1; i < options->groups; ++i) options->targets[i] = replacement;
        }
        if (!*context->fame_accepted) {
            if (cg_battle_skill_attack_fame(actors->battle, options->position, replacement, options->source_job,
                                            actors->targets->characters, context->fame, &accepted) != 1) return -1;
        }
        *context->fame_accepted = 1;
        if (result->attempts == 200) result->exhausted = 1;
    }
    result->finished = 1;
    return 1;
}

int cg_battle_physical_pierce_retry(const cg_battle_physical_retry_options *options,
                                    const cg_battle_physical_retry_context *context,
                                    cg_battle_pierce_retry_result *result)
{
    const cg_battle_physical_actor_context *actors;
    cg_battle_character_view source;
    int number;
    int attacker;
    int defender;
    int status;
    int replacement;

    if (options == NULL || context == NULL || result == NULL || context->attack == NULL ||
        context->attack->resolution == NULL || context->attack->resolution->hit == NULL ||
        context->attack->resolution->hit->calculation == NULL || options->targets == NULL ||
        options->count < 1 || options->count > 40 || options->index < 0 || options->index >= options->count ||
        options->format != 6) return -1;
    actors = context->attack->resolution->hit->calculation->actors;
    if (!valid(actors)) return -1;
    number = cg_battle_roster_character(&actors->battle->roster, options->position, actors->targets->characters);
    memset(result, 0, sizeof(*result));
    result->last_result = -1;
    while (result->attempts < 200) {
        status = cg_battle_physical_attack_allowed(options->position, options->targets[options->index], actors,
                                                    &attacker, &defender);
        if (status < 0) return -1;
        result->last_result = -1;
        if (status == 1) {
            result->last_result = cg_battle_physical_pierce_execute(options->position,
                                    options->targets[options->index], context->attack, &result->last);
            if (result->last_result < 0) return -1;
        }
        ++result->attempts;
        if (cg_battle_character_read(actors->targets->characters, number, &source) != 1 ||
            (source.flags & 1u) != 0 || source.hp < 1) {
            result->stopped = 1;
            break;
        }
        if (result->last_result != -1) {
            if (result->attempts == 200 && result->last_result != 3) result->exhausted = 1;
            break;
        }
        replacement = cg_battle_target_retarget(actors->targets, options->position, options->original_target);
        if (replacement == -2) return -1;
        options->targets[options->index] = replacement;
        if (replacement < 0) {
            result->last_result = 0;
            result->retarget_failed = 1;
            break;
        }
        if (result->attempts == 200) result->exhausted = 1;
    }
    result->finished = 1;
    return 1;
}

int cg_battle_physical_fp_retry(const cg_battle_physical_retry_options *options,
                                        const cg_battle_physical_retry_context *context,
                                        cg_battle_fp_retry_result *result)
{
    const cg_battle_physical_actor_context *actors;
    int attacker;
    int defender;
    int replacement;
    int accepted;
    int status;
    int i;

    if (options == NULL || context == NULL || result == NULL || context->attack == NULL ||
        context->attack->resolution == NULL || context->attack->resolution->hit == NULL ||
        context->attack->resolution->hit->calculation == NULL || context->attack->finish == NULL ||
        context->fame_accepted == NULL || options->targets == NULL || options->count < 1 || options->count > 40 ||
        options->index < 0 || options->index >= options->count || options->groups < 0 || options->groups > 40 ||
        (options->format != 0 && options->format != 1 && options->format != 2 && options->format != 3 &&
         options->format != 5 && options->format != 6)) return -1;
    actors = context->attack->resolution->hit->calculation->actors;
    if (!valid(actors) || context->attack->finish->actors != actors) return -1;
    memset(result, 0, sizeof(*result));
    for (;;) {
        status = cg_battle_physical_attack_allowed(options->position, options->targets[options->index], actors,
                                                    &attacker, &defender);
        if (status < 0) return -1;
        result->last_result = -1;
        if (status == 1) {
            result->last_result = cg_battle_physical_fp_execute(options->position,
                                    options->targets[options->index], options->format, context->attack, &result->last);
            if (result->last_result < 0) return -1;
        }
        if (result->attempts < INT_MAX) ++result->attempts;
        if (result->last_result != -1) break;
        replacement = cg_battle_target_retarget(actors->targets, options->position, options->original_target);
        if (replacement == -2) return -1;
        options->targets[options->index] = replacement;
        if (replacement < 0) {
            result->last_result = 0;
            result->retarget_failed = 1;
            break;
        }
        if (options->format == 0) {
            for (i = options->index + 1; i < options->groups; ++i) options->targets[i] = replacement;
        }
        if (!*context->fame_accepted &&
            cg_battle_skill_attack_fame(actors->battle, options->position, replacement, options->source_job,
                                        actors->targets->characters, context->fame, &accepted) != 1) return -1;
        *context->fame_accepted = 1;
    }
    result->finished = 1;
    return 1;
}

int cg_battle_physical_life_drain_retry(const cg_battle_physical_retry_options *options,
                                        const cg_battle_physical_retry_context *context,
                                        cg_battle_life_drain_retry_result *result)
{
    const cg_battle_physical_actor_context *actors;
    int attacker;
    int defender;
    int replacement;
    int accepted;
    int status;
    int i;

    if (options == NULL || context == NULL || result == NULL || context->attack == NULL ||
        context->attack->resolution == NULL || context->attack->resolution->hit == NULL ||
        context->attack->resolution->hit->calculation == NULL || context->attack->finish == NULL ||
        context->fame_accepted == NULL || options->targets == NULL || options->count < 1 || options->count > 40 ||
        options->index < 0 || options->index >= options->count || options->groups < 0 || options->groups > 40 ||
        (options->format != 0 && options->format != 1 && options->format != 2 && options->format != 3 &&
         options->format != 5 && options->format != 6)) return -1;
    actors = context->attack->resolution->hit->calculation->actors;
    if (!valid(actors) || context->attack->finish->actors != actors) return -1;
    memset(result, 0, sizeof(*result));
    for (;;) {
        status = cg_battle_physical_attack_allowed(options->position, options->targets[options->index], actors,
                                                    &attacker, &defender);
        if (status < 0) return -1;
        result->last_result = -1;
        if (status == 1) {
            result->last_result = cg_battle_physical_life_drain_execute(options->position,
                                    options->targets[options->index], options->format, context->attack, &result->last);
            if (result->last_result < 0) return -1;
        }
        if (result->attempts < INT_MAX) ++result->attempts;
        if (result->last_result != -1) break;
        replacement = cg_battle_target_retarget(actors->targets, options->position, options->original_target);
        if (replacement == -2) return -1;
        options->targets[options->index] = replacement;
        if (replacement < 0) {
            result->last_result = 0;
            result->retarget_failed = 1;
            break;
        }
        if (options->format == 0) {
            for (i = options->index + 1; i < options->groups; ++i) options->targets[i] = replacement;
            if (!*context->fame_accepted &&
                cg_battle_skill_attack_fame(actors->battle, options->position, replacement, options->source_job,
                                            actors->targets->characters, context->fame, &accepted) != 1) return -1;
            *context->fame_accepted = 1;
        }
    }
    result->finished = 1;
    return 1;
}

int cg_battle_physical_gold_retry(const cg_battle_physical_retry_options *options,
                                    const cg_battle_physical_retry_context *context,
                                    const cg_battle_gold_finish_context *gold,
                                    cg_battle_gold_retry_result *result)
{
    const cg_battle_physical_actor_context *actors;
    int attacker;
    int defender;
    int replacement;
    int accepted;
    int status;
    int i;

    if (options == NULL || context == NULL || result == NULL || gold == NULL || gold->hit == NULL ||
        gold->hit->calculation == NULL || context->fame_accepted == NULL || options->targets == NULL ||
        options->count < 1 || options->count > 40 || options->index < 0 || options->index >= options->count ||
        options->groups < 0 || options->groups > 40 ||
        (options->format != 0 && options->format != 1 && options->format != 2 && options->format != 3 &&
         options->format != 5 && options->format != 6)) return -1;
    actors = gold->hit->calculation->actors;
    if (!valid(actors)) return -1;
    memset(result, 0, sizeof(*result));
    for (;;) {
        status = cg_battle_physical_attack_allowed(options->position, options->targets[options->index], actors,
                                                    &attacker, &defender);
        if (status < 0) return -1;
        result->last_result = -1;
        if (status == 1) {
            result->last_result = cg_battle_physical_gold_execute(options->position,
                                    options->targets[options->index], options->format, gold, &result->last);
            if (result->last_result < 0) return -1;
        }
        if (result->attempts < INT_MAX) ++result->attempts;
        if (result->last_result != -1) break;
        replacement = cg_battle_target_retarget(actors->targets, options->position, options->original_target);
        if (replacement == -2) return -1;
        options->targets[options->index] = replacement;
        if (replacement < 0) {
            result->last_result = 0;
            result->retarget_failed = 1;
            break;
        }
        if (options->format == 0) {
            for (i = options->index + 1; i < options->groups; ++i) options->targets[i] = replacement;
            if (!*context->fame_accepted &&
                cg_battle_skill_attack_fame(actors->battle, options->position, replacement, options->source_job,
                                            actors->targets->characters, context->fame, &accepted) != 1) return -1;
            *context->fame_accepted = 1;
        }
    }
    result->finished = 1;
    return 1;
}

int cg_battle_physical_experience_retry(const cg_battle_physical_retry_options *options,
                                        const cg_battle_physical_retry_context *context,
                                        const cg_battle_experience_execution_context *experience,
                                        cg_battle_experience_retry_result *result)
{
    const cg_battle_physical_actor_context *actors;
    int attacker;
    int defender;
    int replacement;
    int accepted;
    int status;
    int i;

    if (options == NULL || context == NULL || result == NULL || experience == NULL ||
        experience->calculation == NULL || context->attack == NULL || context->attack->finish == NULL ||
        context->fame_accepted == NULL || options->targets == NULL || options->count < 1 || options->count > 40 ||
        options->index < 0 || options->index >= options->count || options->groups < 0 || options->groups > 40 ||
        (options->format != 0 && options->format != 1 && options->format != 2 && options->format != 3 &&
         options->format != 5 && options->format != 6)) return -1;
    actors = experience->calculation->actors;
    if (!valid(actors) || context->attack->finish->actors != actors) return -1;
    memset(result, 0, sizeof(*result));
    for (;;) {
        status = cg_battle_physical_attack_allowed(options->position, options->targets[options->index], actors,
                                                    &attacker, &defender);
        if (status < 0) return -1;
        result->last_result = -1;
        if (status == 1) {
            result->last_result = cg_battle_physical_experience_execute(options->position,
                                    options->targets[options->index], options->format, experience,
                                    context->attack->finish->equipment, context->attack->finish->output,
                                    &result->last);
            if (result->last_result < 0) return -1;
        }
        if (result->attempts < INT_MAX) ++result->attempts;
        if (result->last_result != -1) break;
        replacement = cg_battle_target_retarget(actors->targets, options->position, options->original_target);
        if (replacement == -2) return -1;
        options->targets[options->index] = replacement;
        if (replacement < 0) {
            result->last_result = 0;
            result->retarget_failed = 1;
            break;
        }
        if (options->format == 0) {
            for (i = options->index + 1; i < options->groups; ++i) options->targets[i] = replacement;
            if (!*context->fame_accepted &&
                cg_battle_skill_attack_fame(actors->battle, options->position, replacement, options->source_job,
                                            actors->targets->characters, context->fame, &accepted) != 1) return -1;
            *context->fame_accepted = 1;
        }
    }
    result->finished = 1;
    return 1;
}

int cg_battle_physical_normal_retry(const cg_battle_physical_retry_options *options,
                                    const cg_battle_physical_retry_context *context,
                                    cg_battle_physical_retry_result *result)
{
    const cg_battle_physical_actor_context *actors;
    int attacker;
    int defender;
    int replacement;
    int accepted;
    int status;

    if (options == NULL || context == NULL || result == NULL || context->attack == NULL ||
        context->attack->resolution == NULL || context->attack->resolution->hit == NULL ||
        context->attack->resolution->hit->calculation == NULL || context->scratch == NULL ||
        context->fame_accepted == NULL || options->targets == NULL || options->count < 1 || options->count > 40 ||
        options->index < 0 || options->index >= options->count ||
        (options->format != 0 && options->format != 1)) return -1;
    actors = context->attack->resolution->hit->calculation->actors;
    if (!valid(actors)) return -1;
    memset(result, 0, sizeof(*result));
    for (;;) {
        status = cg_battle_physical_attack_allowed(options->position, options->targets[options->index], actors,
                                                    &attacker, &defender);
        if (status < 0) return -1;
        result->last_result = -1;
        if (status == 1) {
            result->last_result = cg_battle_physical_execute(options->position, options->targets[options->index],
                                                            options->format, context->attack, context->scratch,
                                                            &result->last);
            if (result->last_result < 0) return -1;
        }
        if (result->attempts < INT_MAX) ++result->attempts;
        if (result->last_result == 3) {
            result->stopped = 1;
            break;
        }
        if (result->last_result != -1) {
            if (options->format == 0 && !*context->fame_accepted) {
                if (cg_battle_skill_attack_fame(actors->battle, options->position, options->targets[options->index],
                                                options->source_job, actors->targets->characters,
                                                context->fame, &accepted) != 1) return -1;
                *context->fame_accepted = 1;
            }
            break;
        }
        replacement = cg_battle_target_retarget(actors->targets, options->position, options->original_target);
        if (replacement == -2) return -1;
        options->targets[options->index] = replacement;
        if (replacement < 0) {
            result->last_result = 0;
            result->retarget_failed = 1;
            break;
        }
        if (options->format == 0) {
            if (!*context->fame_accepted &&
                cg_battle_skill_attack_fame(actors->battle, options->position, replacement, options->source_job,
                                            actors->targets->characters, context->fame, &accepted) != 1) return -1;
            *context->fame_accepted = 1;
        }
    }
    result->finished = 1;
    return 1;
}

int cg_battle_physical_normal_start(const cg_battle_physical_groups_options *options,
                                    const cg_battle_physical_groups_context *context)
{
    const cg_battle_physical_actor_context *actors;

    if (options == NULL || options->prepared == NULL || options->prepared->positions == NULL ||
        context == NULL || context->header == NULL ||
        context->retry == NULL || context->retry->fame_accepted == NULL || context->started == NULL ||
        (options->prepared->format != 0 && options->prepared->format != 1)) return -1;
    actors = context->header->actors;
    if (!valid(actors)) return -1;
    *context->started = 0;
    if (cg_battle_skill_attack_fame(actors->battle, options->position, options->original_target,
                                    options->source_job, actors->targets->characters, context->retry->fame,
                                    context->retry->fame_accepted) != 1) return -1;
    if (cg_battle_physical_header(options->position, options->prepared->positions[0],
                                    options->prepared->format, context->header) == -1) return 0;
    *context->started = 1;
    return 1;
}

int cg_battle_physical_normal_targets(const cg_battle_physical_groups_options *options,
                                        const cg_battle_physical_groups_context *context,
                                        cg_battle_physical_groups_result *result)
{
    cg_battle_physical_retry_options retry = {0};
    int status;
    int i;

    if (options == NULL || options->prepared == NULL || options->prepared->positions == NULL ||
        context == NULL || result == NULL ||
        context->retry == NULL || context->retry->attack == NULL || context->retry->attack->resolution == NULL ||
        context->retry->attack->resolution->hit == NULL ||
        context->retry->attack->resolution->hit->calculation == NULL || context->header == NULL ||
        context->retry->attack->resolution->hit->calculation->actors != context->header->actors) return -1;
    memset(result, 0, sizeof(*result));
    result->last_result = result->last_index = -1;
    for (i = 0; i < 80; ++i) result->history[i] = -1;
    status = cg_battle_physical_normal_start(options, context);
    if (status < 0) return -1;
    if (status == 0) {
        result->header_failed = 1;
        result->finished = 1;
        return 0;
    }
    retry.position = options->position;
    retry.original_target = options->original_target;
    retry.targets = options->prepared->positions;
    retry.count = 40;
    retry.format = options->prepared->format;
    retry.source_job = options->source_job;
    for (i = 0; i < 40 && retry.targets[i] != -1; ++i) {
        retry.index = i;
        if (cg_battle_physical_normal_retry(&retry, context->retry, &result->last) != 1) return -1;
        result->last_index = i;
        result->last_result = result->last.last_result;
        if (result->last_result == 2 || result->last_result == 3) result->skip_counter = 1;
        if (result->last.stopped) {
            result->stopped = 1;
            break;
        }
    }
    result->groups_completed = 1;
    result->finished = 1;
    return 1;
}

int cg_battle_physical_groups(const cg_battle_physical_groups_options *options,
                                const cg_battle_physical_groups_context *context,
                                cg_battle_physical_groups_result *result)
{
    const cg_battle_physical_actor_context *actors;
    cg_battle_physical_retry_options retry = {0};
    cg_battle_actor_state source;
    int number;
    int accepted;
    int group;
    int i;
    int j;

    if (options == NULL || context == NULL || result == NULL || options->prepared == NULL ||
        options->prepared->positions == NULL ||
        options->groups < -1 || options->groups > 40 || context->retry == NULL ||
        context->retry->attack == NULL || context->retry->attack->resolution == NULL ||
        context->retry->attack->resolution->hit == NULL ||
        context->retry->attack->resolution->hit->calculation == NULL ||
        context->retry->fame_accepted == NULL || context->header == NULL || context->started == NULL)
        return -1;
    actors = context->retry->attack->resolution->hit->calculation->actors;
    if (!valid(actors) || context->header->actors != actors) return -1;
    retry.position = options->position;
    retry.original_target = options->original_target;
    retry.targets = options->prepared->positions;
    retry.count = 40;
    retry.groups = options->groups;
    retry.format = options->prepared->format;
    retry.source_job = options->source_job;
    if (options->groups > 0 && retry.format != 0 && retry.format != 1 && retry.format != 2 &&
        retry.format != 3 && retry.format != 5 && retry.format != 6) return -1;
    number = cg_battle_roster_character(&actors->battle->roster, options->position, actors->targets->characters);
    memset(result, 0, sizeof(*result));
    result->last_result = result->last_index = -1;
    for (i = 0; i < 80; ++i) result->history[i] = -1;
    for (group = 0; group < options->groups; ++group) {
        if (cg_battle_physical_header(options->position, retry.targets[0], retry.format, context->header) == -1) {
            result->header_failed = 1;
            break;
        }
        *context->started = 1;
        result->history_count = 0;
        result->last_index = -1;
        for (i = 0; i < 40 && retry.targets[i] != -1; ++i) {
            retry.index = i;
            if (cg_battle_physical_retry(&retry, context->retry, &result->last) != 1) return -1;
            result->last_index = i;
            result->last_result = result->last.last_result;
            if (result->last.stopped || result->last.exhausted) {
                result->stopped = 1;
                result->finished = 1;
                return 1;
            }
            if (result->last.retarget_failed) continue;
            if (cg_battle_actor_read(actors->skills->actors, number, &source) != 1) {
                result->stopped = 1;
                result->finished = 1;
                return 1;
            }
            if (source.action[0] == 33 && result->last_result == 2) continue;
            if (result->last_result == 3) {
                result->skip_counter = 1;
                continue;
            }
            if (result->last_result == -1) continue;
            result->history[result->history_count++] = retry.targets[i];
            if (result->last_result == 2) result->skip_counter = 1;
            if (retry.format == 0) {
                for (j = i + 1; j < options->groups; ++j) retry.targets[j] = retry.targets[i];
                if (!*context->retry->fame_accepted &&
                    cg_battle_skill_attack_fame(actors->battle, options->position, retry.targets[i],
                                                options->source_job, actors->targets->characters,
                                                context->retry->fame, &accepted) != 1) return -1;
                *context->retry->fame_accepted = 1;
            }
            if (result->last.attempts == 200) {
                result->stopped = 1;
                result->finished = 1;
                return 1;
            }
        }
        ++result->groups_completed;
    }
    result->finished = 1;
    return 1;
}

int cg_battle_physical_pierce_groups(const cg_battle_physical_groups_options *options,
                                    const cg_battle_physical_groups_context *context,
                                    cg_battle_pierce_groups_result *result)
{
    cg_battle_physical_retry_options retry = {0};
    int group;
    int i;

    if (options == NULL || options->prepared == NULL || options->prepared->positions == NULL ||
        options->groups < -1 || options->groups > 40 || context == NULL || context->retry == NULL ||
        context->header == NULL || context->started == NULL || result == NULL ||
        options->prepared->format != 6) return -1;
    memset(result, 0, sizeof(*result));
    result->last_index = result->last_result = -1;
    retry.position = options->position;
    retry.original_target = options->original_target;
    retry.targets = options->prepared->positions;
    retry.count = 40;
    retry.format = 6;
    for (group = 0; group < options->groups; ++group) {
        if (cg_battle_physical_header(options->position, retry.targets[0], 6, context->header) == -1) {
            result->header_failed = result->finished = 1;
            return 1;
        }
        *context->started = 1;
        result->last_index = -1;
        for (i = 0; i < 40 && retry.targets[i] != -1; ++i) {
            retry.index = i;
            if (cg_battle_physical_pierce_retry(&retry, context->retry, &result->last) != 1) return -1;
            result->last_index = i;
            result->last_result = result->last.last_result;
            if (result->last.stopped || (result->last.exhausted &&
                (result->last_result != 2 || result->skip_counter))) {
                result->last_index = i - 1;
                result->stopped = result->finished = 1;
                return 1;
            }
            if (result->last_result == 2 || result->last_result == 3) result->skip_counter = 1;
        }
        ++result->groups_completed;
    }
    result->finished = 1;
    return 1;
}

int cg_battle_physical_fp_groups(const cg_battle_physical_groups_options *options,
                                        const cg_battle_physical_groups_context *context,
                                        const cg_battle_physical_command_tail_context *tail,
                                        int counter_limit, int *empty_target,
                                        cg_battle_fp_groups_result *result)
{
    cg_battle_physical_retry_options retry = {0};
    cg_battle_physical_command_tail_options finish = {0};
    const cg_battle_physical_actor_context *actors;
    int accepted;
    int clear_skip;
    int group;
    int i;
    int j;

    if (options == NULL || options->prepared == NULL || options->prepared->positions == NULL ||
        options->groups < -1 || options->groups > 40 || context == NULL || context->retry == NULL ||
        context->retry->fame_accepted == NULL || context->header == NULL || context->started == NULL ||
        context->retry->attack == NULL || context->retry->attack->finish == NULL || tail == NULL || result == NULL ||
        tail->header != context->header || tail->started != context->started || empty_target == NULL) return -1;
    actors = context->header->actors;
    if (!valid(actors) || context->retry->attack->finish->actors != actors ||
        context->retry->attack->finish->output != context->header->output) return -1;
    memset(result, 0, sizeof(*result));
    result->last_index = result->last_result = -1;
    retry.position = options->position;
    retry.original_target = options->original_target;
    retry.targets = options->prepared->positions;
    retry.count = 40;
    retry.groups = options->groups;
    retry.source_job = options->source_job;
    retry.format = options->prepared->format;
    for (group = 0; group < options->groups; ++group) {
        if (cg_battle_physical_header(options->position, retry.targets[0], retry.format, context->header) == -1) {
            result->header_failed = result->finished = 1;
            return 0;
        }
        *context->started = 1;
        result->last_index = -1;
        for (i = 0; i < 40 && retry.targets[i] != -1; ++i) {
            retry.index = i;
            if (cg_battle_physical_fp_retry(&retry, context->retry, &result->last) != 1) return -1;
            result->last_index = i;
            result->last_result = result->last.last_result;
            if (!result->last.retarget_failed && result->last_result != 3) {
                if (retry.format == 0) {
                    for (j = i + 1; j < options->groups; ++j) retry.targets[j] = retry.targets[i];
                }
                if (!*context->retry->fame_accepted &&
                    cg_battle_skill_attack_fame(actors->battle, options->position, retry.targets[i], options->source_job,
                                                actors->targets->characters, context->retry->fame, &accepted) != 1)
                    return -1;
                *context->retry->fame_accepted = 1;
            }
            if (result->last_result == 2 || result->last_result == 3) result->skip_counter = 1;
        }
        finish.position = options->position;
        finish.last_result = result->last_result;
        finish.skip_counter = result->skip_counter;
        finish.last_target = result->last_index < 0 ? empty_target : &retry.targets[result->last_index];
        finish.counter_limit = counter_limit;
        clear_skip = (result->last_result == 2 && actors->battle->work_70 != -1) ||
                        (counter_limit > 0 && !result->skip_counter);
        if (cg_battle_physical_normal_tail(&finish, tail, &result->tail) != 1) return -1;
        if (clear_skip) result->skip_counter = 0;
        ++result->groups_completed;
    }
    result->finished = 1;
    return 1;
}

int cg_battle_physical_life_drain_groups(const cg_battle_physical_groups_options *options,
                                        const cg_battle_physical_groups_context *context,
                                        const cg_battle_physical_command_tail_context *tail,
                                        int counter_limit, int *empty_target,
                                        cg_battle_life_drain_groups_result *result)
{
    cg_battle_physical_retry_options retry = {0};
    cg_battle_physical_command_tail_options finish = {0};
    const cg_battle_physical_actor_context *actors;
    int accepted;
    int clear_skip;
    int group;
    int i;
    int j;

    if (options == NULL || options->prepared == NULL || options->prepared->positions == NULL ||
        options->groups < -1 || options->groups > 40 || context == NULL || context->retry == NULL ||
        context->retry->fame_accepted == NULL || context->header == NULL || context->started == NULL ||
        context->retry->attack == NULL || context->retry->attack->finish == NULL || tail == NULL || result == NULL ||
        tail->header != context->header || tail->started != context->started || empty_target == NULL) return -1;
    actors = context->header->actors;
    if (!valid(actors) || context->retry->attack->finish->actors != actors ||
        context->retry->attack->finish->output != context->header->output) return -1;
    memset(result, 0, sizeof(*result));
    result->last_index = result->last_result = -1;
    retry.position = options->position;
    retry.original_target = options->original_target;
    retry.targets = options->prepared->positions;
    retry.count = 40;
    retry.groups = options->groups;
    retry.source_job = options->source_job;
    retry.format = options->prepared->format;
    for (group = 0; group < options->groups; ++group) {
        if (cg_battle_physical_header(options->position, retry.targets[0], retry.format, context->header) == -1) {
            result->header_failed = result->finished = 1;
            return 0;
        }
        *context->started = 1;
        result->last_index = -1;
        for (i = 0; i < 40 && retry.targets[i] != -1; ++i) {
            retry.index = i;
            if (cg_battle_physical_life_drain_retry(&retry, context->retry, &result->last) != 1) return -1;
            result->last_index = i;
            result->last_result = result->last.last_result;
            if (result->last_result == 2 || result->last_result == 3) result->skip_counter = 1;
            if (!result->last.retarget_failed && retry.format == 0 && result->last_result != 3) {
                for (j = i + 1; j < options->groups; ++j) retry.targets[j] = retry.targets[i];
                if (!*context->retry->fame_accepted &&
                    cg_battle_skill_attack_fame(actors->battle, options->position, retry.targets[i], options->source_job,
                                                actors->targets->characters, context->retry->fame, &accepted) != 1)
                    return -1;
                *context->retry->fame_accepted = 1;
            }
        }
        finish.position = options->position;
        finish.last_result = result->last_result;
        finish.skip_counter = result->skip_counter;
        finish.last_target = result->last_index < 0 ? empty_target : &retry.targets[result->last_index];
        finish.counter_limit = counter_limit;
        clear_skip = (result->last_result == 2 && actors->battle->work_70 != -1) ||
                        (counter_limit > 0 && !result->skip_counter);
        if (cg_battle_physical_normal_tail(&finish, tail, &result->tail) != 1) return -1;
        if (clear_skip) result->skip_counter = 0;
        ++result->groups_completed;
    }
    result->finished = 1;
    return 1;
}

int cg_battle_physical_gold_groups(const cg_battle_physical_groups_options *options,
                                    const cg_battle_physical_groups_context *context,
                                    const cg_battle_physical_command_tail_context *tail,
                                    const cg_battle_gold_finish_context *gold,
                                    int counter_limit, int *empty_target, cg_battle_gold_groups_result *result)
{
    cg_battle_physical_retry_options retry = {0};
    cg_battle_physical_command_tail_options finish = {0};
    const cg_battle_physical_actor_context *actors;
    int accepted;
    int clear_skip;
    int group;
    int i;
    int j;

    if (options == NULL || options->prepared == NULL || options->prepared->positions == NULL ||
        options->groups < -1 || options->groups > 40 || context == NULL || context->retry == NULL ||
        context->retry->fame_accepted == NULL || context->header == NULL || context->started == NULL ||
        gold == NULL || gold->hit == NULL || gold->hit->calculation == NULL || tail == NULL || result == NULL ||
        tail->header != context->header || tail->started != context->started || empty_target == NULL) return -1;
    actors = gold->hit->calculation->actors;
    if (!valid(actors) || context->header->actors != actors || gold->output != context->header->output) return -1;
    memset(result, 0, sizeof(*result));
    result->last_index = result->last_result = -1;
    retry.position = options->position;
    retry.original_target = options->original_target;
    retry.targets = options->prepared->positions;
    retry.count = 40;
    retry.groups = options->groups;
    retry.source_job = options->source_job;
    retry.format = options->prepared->format;
    for (group = 0; group < options->groups; ++group) {
        if (cg_battle_physical_header(options->position, retry.targets[0], retry.format, context->header) == -1) {
            result->header_failed = result->finished = 1;
            return 0;
        }
        *context->started = 1;
        result->last_index = -1;
        for (i = 0; i < 40 && retry.targets[i] != -1; ++i) {
            retry.index = i;
            if (cg_battle_physical_gold_retry(&retry, context->retry, gold, &result->last) != 1) return -1;
            result->last_index = i;
            result->last_result = result->last.last_result;
            if (result->last_result == 2 || result->last_result == 3) result->skip_counter = 1;
            if (!result->last.retarget_failed && retry.format == 0 && result->last_result != 3) {
                for (j = i + 1; j < options->groups; ++j) retry.targets[j] = retry.targets[i];
                if (!*context->retry->fame_accepted &&
                    cg_battle_skill_attack_fame(actors->battle, options->position, retry.targets[i], options->source_job,
                                                actors->targets->characters, context->retry->fame, &accepted) != 1)
                    return -1;
                *context->retry->fame_accepted = 1;
            }
        }
        finish.position = options->position;
        finish.last_result = result->last_result;
        finish.skip_counter = result->skip_counter;
        finish.last_target = result->last_index < 0 ? empty_target : &retry.targets[result->last_index];
        finish.counter_limit = counter_limit;
        clear_skip = (result->last_result == 2 && actors->battle->work_70 != -1) ||
                        (counter_limit > 0 && !result->skip_counter);
        if (cg_battle_physical_normal_tail(&finish, tail, &result->tail) != 1) return -1;
        if (clear_skip) result->skip_counter = 0;
        ++result->groups_completed;
    }
    result->finished = 1;
    return 1;
}

int cg_battle_physical_experience_groups(const cg_battle_physical_groups_options *options,
                                        const cg_battle_physical_groups_context *context,
                                        const cg_battle_physical_command_tail_context *tail,
                                        const cg_battle_experience_execution_context *experience,
                                        int counter_limit, int *empty_target,
                                        cg_battle_experience_groups_result *result)
{
    cg_battle_physical_retry_options retry = {0};
    cg_battle_physical_command_tail_options finish = {0};
    const cg_battle_physical_actor_context *actors;
    int accepted;
    int clear_skip;
    int group;
    int i;
    int j;

    if (options == NULL || options->prepared == NULL || options->prepared->positions == NULL ||
        options->groups < -1 || options->groups > 40 || context == NULL || context->retry == NULL ||
        context->retry->fame_accepted == NULL || context->header == NULL || context->started == NULL ||
        experience == NULL || experience->calculation == NULL || tail == NULL || result == NULL ||
        tail->header != context->header || tail->started != context->started || empty_target == NULL) return -1;
    actors = experience->calculation->actors;
    if (!valid(actors) || context->header->actors != actors) return -1;
    memset(result, 0, sizeof(*result));
    result->last_index = result->last_result = -1;
    retry.position = options->position;
    retry.original_target = options->original_target;
    retry.targets = options->prepared->positions;
    retry.count = 40;
    retry.groups = options->groups;
    retry.source_job = options->source_job;
    retry.format = options->prepared->format;
    for (group = 0; group < options->groups; ++group) {
        if (cg_battle_physical_header(options->position, retry.targets[0], retry.format, context->header) == -1) {
            result->header_failed = result->finished = 1;
            return 0;
        }
        *context->started = 1;
        result->last_index = -1;
        for (i = 0; i < 40 && retry.targets[i] != -1; ++i) {
            retry.index = i;
            if (cg_battle_physical_experience_retry(&retry, context->retry, experience, &result->last) != 1) return -1;
            result->last_index = i;
            result->last_result = result->last.last_result;
            if (result->last_result == 2 || result->last_result == 3) result->skip_counter = 1;
            if (!result->last.retarget_failed && retry.format == 0 && result->last_result != 3) {
                for (j = i + 1; j < options->groups; ++j) retry.targets[j] = retry.targets[i];
                if (!*context->retry->fame_accepted &&
                    cg_battle_skill_attack_fame(actors->battle, options->position, retry.targets[i], options->source_job,
                                                actors->targets->characters, context->retry->fame, &accepted) != 1)
                    return -1;
                *context->retry->fame_accepted = 1;
            }
        }
        finish.position = options->position;
        finish.last_result = result->last_result;
        finish.skip_counter = result->skip_counter;
        finish.last_target = result->last_index < 0 ? empty_target : &retry.targets[result->last_index];
        finish.counter_limit = counter_limit;
        clear_skip = (result->last_result == 2 && actors->battle->work_70 != -1) ||
                        (counter_limit > 0 && !result->skip_counter);
        if (cg_battle_physical_normal_tail(&finish, tail, &result->tail) != 1) return -1;
        if (clear_skip) result->skip_counter = 0;
        ++result->groups_completed;
    }
    result->finished = 1;
    return 1;
}

int cg_battle_physical_command_attacks(const cg_battle_physical_groups_options *options,
                                        int character, int counter_limit, int *empty_target,
                                        const cg_battle_skill_experience_context *experience,
                                        const cg_battle_physical_groups_context *groups,
                                        const cg_battle_physical_command_tail_context *tail,
                                        cg_battle_physical_command_attacks_result *result)
{
    cg_battle_physical_command_tail_options finish = {0};
    int status;

    if (options == NULL || groups == NULL || tail == NULL || result == NULL || empty_target == NULL ||
        groups->header == NULL || groups->retry == NULL || groups->retry->fame_accepted == NULL ||
        options->prepared == NULL || options->prepared->positions == NULL ||
        (options->groups == -1 && !options->prepared->rejected) ||
        options->groups < -1 || options->groups > 40 ||
        groups->header != tail->header || groups->started != tail->started) return -1;
    memset(result, 0, sizeof(*result));
    if (options->groups == 0) {
        result->finished = 1;
        return 0;
    }
    status = cg_battle_physical_command_charge(character, options->position, options->original_target,
                                                options->source_job, groups->header->actors, experience,
                                                groups->retry->fame, groups->started,
                                                groups->retry->fame_accepted);
    if (status < 0) return -1;
    if (status == 0) {
        result->finished = 1;
        return 0;
    }
    if (cg_battle_physical_groups(options, groups, &result->groups) != 1) return -1;
    finish.position = options->position;
    finish.last_result = result->groups.last_result;
    finish.skip_counter = result->groups.skip_counter;
    finish.last_target = result->groups.last_index < 0 ? empty_target :
                            &options->prepared->positions[result->groups.last_index];
    finish.history = result->groups.history;
    finish.groups = options->groups;
    finish.counter_limit = counter_limit;
    if (cg_battle_physical_command_tail(&finish, tail, &result->tail) != 1) return -1;
    result->finished = 1;
    return 1;
}

int cg_battle_physical_command(const cg_battle_physical_groups_options *options,
                                int character, int counter_limit, int *empty_target,
                                const cg_battle_physical_preparation_context *preparation,
                                const cg_battle_skill_experience_context *experience,
                                const cg_battle_physical_groups_context *groups,
                                const cg_battle_physical_command_tail_context *tail,
                                cg_battle_physical_command_attacks_result *result)
{
    cg_battle_physical_groups_options prepared;
    cg_battle_physical_command_tail_options finish = {0};
    cg_battle_actor_state source;
    cg_battle_character_view view;
    cg_battle_character_view mount;
    cg_character_pet_slot *pet;
    cg_battle_ai_actor weapon;
    const cg_battle_physical_actor_context *actors;
    cg_battle_entry *entry;
    size_t i;
    int32_t wait;
    int member;
    int convert;
    int attacks;
    int reachable;
    int target;
    int status;

    if (options == NULL || options->prepared == NULL || options->prepared->positions == NULL || preparation == NULL ||
        preparation->calculation == NULL || groups == NULL || groups->header == NULL ||
        groups->retry == NULL || groups->retry->attack == NULL ||
        groups->retry->attack->resolution == NULL || groups->retry->attack->resolution->hit == NULL ||
        groups->retry->attack->resolution->hit->calculation != preparation->calculation ||
        preparation->calculation->actors != groups->header->actors || tail == NULL || result == NULL ||
        tail->counter == NULL || tail->counter->calculation == NULL ||
        preparation->calculation->damage_factor == NULL || preparation->calculation->weather == NULL ||
        preparation->calculation->secondary_factor == NULL || preparation->calculation->dodge_rate == NULL ||
        preparation->calculation->damage_factor != tail->counter->damage_factor ||
        preparation->calculation->weather != tail->counter->weather ||
        preparation->calculation->weather != tail->counter->calculation->weather ||
        preparation->calculation->secondary_factor != tail->counter->calculation->secondary_factor ||
        preparation->calculation->dodge_rate != tail->counter->calculation->dodge_rate ||
        groups->header != tail->header || groups->started != tail->started || empty_target == NULL) return -1;
    memset(result, 0, sizeof(*result));
    prepared = *options;
    actors = preparation->calculation->actors;
    if (!valid(actors) || cg_battle_actor_read(actors->skills->actors, character, &source) != 1) return -1;
    if (preparation->calculation->weather == NULL ||
        groups->header->weather != preparation->calculation->weather ||
        cg_battle_ai_read_actor(character, actors->ai, &weapon) != 1 ||
        cg_battle_physical_weather_resolve(weapon.weapon_type, groups->header,
                                            preparation->calculation->weather) != 1) return -1;
    if (source.action[0] == 24 && *preparation->calculation->weather != 4) {
        if (cg_battle_character_read(actors->targets->characters, character, &view) != 1) return -1;
        convert = view.kind == 1;
        if (view.kind == 3 && preparation->combo_pet_mode == 0) {
            if (preparation->combo_pet_base_count != 0 && preparation->combo_pet_bases == NULL) return -1;
            pet = cg_character_pool_pet_by_number(actors->skills->actors->characters, character);
            if (pet == NULL) return -1;
            for (i = 0; i < preparation->combo_pet_base_count; ++i) {
                if (preparation->combo_pet_bases[i] == pet->pet.fields[69]) {
                    convert = 1;
                    break;
                }
            }
        }
        if (convert) {
            source.action[0] = 4;
            source.tech[0] = -1;
            if (cg_battle_actor_write(actors->skills->actors, character, &source) != 1) return -1;
        }
        else *preparation->calculation->weather = 4;
    }
    if (cg_battle_enemy_get(actors->enemies, character) != NULL) {
        if (!cg_battle_enemy_skill_modifiers(actors->enemies, character, actors->skills, &attacks)) return -1;
    }
    else if (!cg_battle_skill_character_modifiers(character, actors->skills, &attacks)) return -1;
    *preparation->calculation->damage_factor = 1.0f;
    if (source.action[0] == 2503) {
        if (source.side < 0 || source.side > 1) return -1;
        for (i = 0; i < 10; ++i) {
            entry = &actors->battle->roster.entries[source.side][i];
            member = entry->character;
            if (cg_battle_character_read(actors->targets->characters, member, &view) != 1) continue;
            if (view.kind == 1 &&
                cg_battle_character_read(actors->targets->characters, view.mount, &mount) == 1) member = view.mount;
            if (member == character) {
                if (!cg_battle_skill_option(character, "WT:", 1, actors->skills, &wait)) return -1;
                entry->fields[48] = wait;
            }
        }
        if (cg_battle_actor_read(actors->skills->actors, character, &source) != 1) return -1;
        if (source.action[1] != -1) {
            source.action[1] = 2504;
            if (cg_battle_actor_write(actors->skills->actors, character, &source) != 1) return -1;
        }
    }
    target = options->original_target;
    options->prepared->positions[0] = target;
    switch (source.action[0]) {
    case 18: case 28: case 33: case 38: case 4000:
        break;
    default:
        reachable = cg_battle_target_reachable(actors->targets, character, target);
        if (reachable < 0) return -1;
        if (!reachable) {
            target = cg_battle_target_retarget(actors->targets, options->position, target);
            if (target == -2) return -1;
            options->prepared->positions[0] = target;
            prepared.original_target = target;
        }
        break;
    }
    if (source.action[0] == 4 || source.action[0] == 41) {
        status = cg_battle_physical_normal_prepare(character, options->position, preparation, options->prepared);
        if (status < 0) return -1;
        if (status == 0) {
            result->finished = 1;
            return 0;
        }
        status = cg_battle_physical_normal_targets(&prepared, groups, &result->groups);
        if (status < 0) return -1;
        if (status == 0) {
            result->finished = 1;
            return 0;
        }
        finish.position = options->position;
        finish.last_result = result->groups.last_result;
        finish.skip_counter = result->groups.skip_counter;
        finish.last_target = result->groups.last_index < 0 ? empty_target :
                                &options->prepared->positions[result->groups.last_index];
        finish.counter_limit = counter_limit;
        if (cg_battle_physical_normal_tail(&finish, tail, &result->tail) != 1) return -1;
        result->finished = 1;
        return 1;
    }
    prepared.groups = cg_battle_physical_prepare(options->position, attacks, preparation,
                                                options->prepared);
    if (prepared.groups < 0 && !options->prepared->rejected) return -1;
    if (source.action[0] == 2501) {
        if (prepared.groups == 0) {
            result->finished = 1;
            return 0;
        }
        options->prepared->format = 6;
        status = cg_battle_physical_command_charge(character, options->position, prepared.original_target,
                                                    options->source_job, actors, experience, groups->retry->fame,
                                                    groups->started, groups->retry->fame_accepted);
        if (status < 0) return -1;
        if (status == 0) {
            result->finished = 1;
            return 0;
        }
        if (cg_battle_physical_pierce_groups(&prepared, groups, &result->pierce) != 1) return -1;
        finish.position = options->position;
        finish.last_result = result->pierce.last_result;
        finish.skip_counter = result->pierce.skip_counter;
        finish.last_target = result->pierce.last_index < 0 ? empty_target :
                                &options->prepared->positions[result->pierce.last_index];
        finish.counter_limit = counter_limit;
        if (cg_battle_physical_normal_tail(&finish, tail, &result->tail) != 1) return -1;
        result->finished = 1;
        return 1;
    }
    if (source.action[0] == 23 || source.action[0] == 76 || source.action[0] == 77 || source.action[0] == 80) {
        if (source.action[0] == 76) {
            if (preparation->gold_hit == NULL || preparation->gold_hit->hit == NULL ||
                preparation->gold_hit->hit->calculation != preparation->calculation) return -1;
        } else if (source.action[0] == 77 && (preparation->experience_hit == NULL ||
                    preparation->experience_hit->calculation != preparation->calculation)) return -1;
        status = cg_battle_physical_command_charge(character, options->position, prepared.original_target,
                                                    options->source_job, actors, experience, groups->retry->fame,
                                                    groups->started, groups->retry->fame_accepted);
        if (status < 0) return -1;
        if (status == 0) {
            result->finished = 1;
            return 0;
        }
        if (source.action[0] == 76)
            status = cg_battle_physical_gold_groups(&prepared, groups, tail, preparation->gold_hit,
                                                    counter_limit, empty_target, &result->gold);
        else if (source.action[0] == 77)
            status = cg_battle_physical_experience_groups(&prepared, groups, tail, preparation->experience_hit,
                                                        counter_limit, empty_target, &result->experience);
        else if (source.action[0] == 80)
            status = cg_battle_physical_life_drain_groups(&prepared, groups, tail, counter_limit, empty_target,
                                                        &result->life_drain);
        else
            status = cg_battle_physical_fp_groups(&prepared, groups, tail, counter_limit, empty_target, &result->fp);
        if (status >= 0) result->finished = 1;
        return status;
    }
    return cg_battle_physical_command_attacks(&prepared, character, counter_limit, empty_target,
                                            experience, groups, tail, result);
}

int cg_battle_physical_attack_callback(void *context, int position, int target_position, int format)
{
    cg_battle_physical_execution_result result;
    int32_t scratch = 0;

    return cg_battle_physical_execute(position, target_position, format, context, &scratch, &result);
}

int cg_battle_physical_bind_steal_attack(cg_battle_physical_execution_context *attack,
                                        cg_battle_steal_execution_context *steal)
{
    const cg_battle_physical_calculation_context *calculation;
    const cg_battle_physical_actor_context *actors;
    const cg_battle_steal_start_context *start;

    if (attack == NULL || attack->resolution == NULL || attack->resolution->hit == NULL ||
        attack->resolution->hit->calculation == NULL || attack->finish == NULL ||
        steal == NULL || steal->start == NULL) return 0;
    calculation = attack->resolution->hit->calculation;
    actors = calculation->actors;
    start = steal->start;
    if (!valid(actors) || start->loot == NULL || start->loot->battle != actors->battle ||
        start->loot->characters != actors->targets->characters || start->loot->items != actors->items ||
        start->skills != actors->skills || start->targets != actors->targets || start->enemies != actors->enemies ||
        attack->finish->actors != actors || start->output != attack->finish->output ||
        calculation->damage_factor == NULL || calculation->weather == NULL ||
        calculation->damage_factor != steal->damage_factor || calculation->weather != steal->weather) return 0;
    steal->attack = cg_battle_physical_attack_callback;
    steal->attack_context = attack;
    return 1;
}

static int physical_settle(const cg_battle_physical_hit_result *hit, uint32_t display_flags,
                                const cg_battle_physical_actor_context *actors,
                                const cg_battle_death_resolution_context *death,
                                const cg_battle_magic_death_notifications *notifications,
                                cg_battle_physical_death_result *result, int collateral)
{
    const cg_battle_hit_actor *victim;
    const cg_battle_hit_actor *attacker;
    const cg_battle_death_context *context;
    int32_t work_830;
    int source_position;
    int target_position;

    if (!valid(actors) || hit == NULL || result == NULL || hit->hit_result < 0 || death == NULL ||
        death->settlement == NULL || death->settlement->death == NULL) return -1;
    context = death->settlement->death;
    if (context->battle != actors->battle || context->characters != actors->targets->characters ||
        context->skills != actors->skills || death->settlement->enemies != actors->enemies) return -1;
    if (hit->resolution.victim == &hit->attacker) {
        victim = &hit->attacker;
        attacker = &hit->defender;
    }
    else if (hit->resolution.victim == &hit->defender) {
        victim = &hit->defender;
        attacker = &hit->attacker;
    }
    else return -1;
    memset(result, 0, sizeof(*result));
    result->flags = display_flags | hit->resolution.status_flags;
    result->pet_change.owner = -1;
    result->pet_change.previous_pet = -1;
    if (victim->hp > 0) return 0;
    if (!cg_battle_settlement_credit_tag((void *)death->settlement, victim->number, &work_830)) return -1;
    source_position = cg_battle_roster_position(&actors->battle->roster, attacker->number, context->characters);
    target_position = cg_battle_roster_position(&actors->battle->roster, victim->number, context->characters);
    if (cg_battle_skill_kill_fame(actors->battle, source_position, target_position, work_830,
                                    context->characters, actors->skills->jobs, context->fame) != 1) return -1;
    if (collateral)
        return cg_battle_settlement_collateral_death(victim->number, attacker->number,
                                                    hit->hit_result == 0 ? 0 : 1, result->flags,
                                                    work_830, death, notifications, result);
    return cg_battle_settlement_physical_death(victim->number, attacker->number, hit->hit_result == 0 ? 0 : 1,
                                                result->flags, work_830, death, notifications, result);
}

int cg_battle_physical_riding_settle(cg_battle_riding_hit_result *hit,
                                        const cg_battle_physical_resolution_context *context,
                                        cg_battle_physical_death_result *result)
{
    const cg_battle_physical_actor_context *actors;
    const cg_battle_death_context *death;
    cg_battle_character_view view;
    int32_t work_830;
    int attacker;
    int victim;
    int source_position;
    int target_position;
    int status;

    if (hit == NULL || context == NULL || context->hit == NULL || context->hit->calculation == NULL ||
        context->death == NULL || context->death->settlement == NULL ||
        context->death->settlement->death == NULL || result == NULL) return -1;
    actors = context->hit->calculation->actors;
    death = context->death->settlement->death;
    if (!valid(actors) || death->battle != actors->battle || death->characters != actors->targets->characters ||
        death->skills != actors->skills || context->death->settlement->enemies != actors->enemies) return -1;
    memset(result, 0, sizeof(*result));
    result->flags = hit->classification.flags;
    result->pet_change.owner = result->pet_change.previous_pet = -1;
    if (!hit->performed || !hit->classification.aftermath) return 0;
    attacker = hit->calculated.attacker.actor.number;
    victim = hit->calculated.original.actor.number;
    if (cg_battle_character_read(death->characters, victim, &view) != 1) return -1;
    if (view.hp > 0) return 0;
    if (cg_battle_settlement_credit_tag((void *)context->death->settlement, victim, &work_830) != 1) return -1;
    source_position = cg_battle_roster_position(&actors->battle->roster, attacker, death->characters);
    target_position = cg_battle_roster_position(&actors->battle->roster, victim, death->characters);
    if (cg_battle_skill_kill_fame(actors->battle, source_position, target_position, work_830,
        death->characters, actors->skills->jobs, death->fame) != 1) return -1;
    status = cg_battle_settlement_riding_death(victim, attacker, hit->hit.hit_result == 0 ? 0 : 1,
        result->flags, work_830, context->death, context->notifications, result);
    hit->classification.flags = result->flags;
    return status;
}

int cg_battle_physical_riding_targets(const cg_battle_riding_attack_preparation *prepared,
                                          const cg_battle_riding_targets_context *context,
                                          cg_battle_riding_targets_result *result)
{
    const cg_battle_physical_actor_context *actors;
    const cg_battle_physical_hit_execution_context *execution;
    const cg_battle_equipment_aftermath_context *aftermath;
    cg_battle_character_view view;
    uint32_t raw;
    int position;
    int victim;
    int status;
    int i;

    if (prepared == NULL || prepared->count < 0 || prepared->count > 20 || context == NULL ||
        context->resolution == NULL || context->resolution->hit == NULL ||
        context->resolution->hit->calculation == NULL || context->equipment == NULL ||
        context->output == NULL || result == NULL) return -1;
    execution = context->resolution->hit;
    actors = execution->calculation->actors;
    if (!valid(actors) || cg_battle_character_read(actors->targets->characters, prepared->pet, &view) != 1 ||
        view.kind != 3 || view.rider != prepared->rider) return -1;
    position = cg_battle_roster_position(&actors->battle->roster, prepared->pet, actors->targets->characters);
    if (position < 0 || position >= 20) return -1;
    aftermath = context->equipment->aftermath;
    if (aftermath == NULL || aftermath->enemies != actors->enemies ||
        aftermath->floors != context->equipment->floors || aftermath->broken == NULL ||
        aftermath->broken->output != context->output || aftermath->broken->removal == NULL ||
        aftermath->broken->removal->skills != actors->skills || context->equipment->hints == NULL ||
        context->equipment->hints->output != context->output) return -1;
    memset(result, 0, sizeof(*result));
    for (i = 0; i < prepared->count; ++i) {
        status = cg_battle_physical_riding_hit(position, prepared->positions[i], execution, &result->last);
        if (status < 0) return -1;
        if (status == 0) { ++result->skipped; continue; }
        if (result->last.classification.reflected) {
            raw = (uint32_t)result->reflected_damage + (uint32_t)result->last.hit.damage;
            result->reflected_damage = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
            result->reflected_positions[result->reflection_count++] = prepared->positions[i];
            if (result->last.hit.attacker.ranged || result->last.hit.attacker.action == 4000 ||
                result->last.hit.attacker.action == 18)
                position_count(prepared->pet, actors, execution->calculation->position_values);
        }
        if (cg_battle_physical_riding_status(execution, &result->last) < 0 ||
            cg_battle_physical_riding_settle(&result->last, context->resolution, &result->death) < 0 ||
            cg_battle_physical_riding_equipment(&result->last, &result->death, actors, context->equipment,
                &result->equipment) < 0) return -1;
        if (cg_battle_output_append(context->output, "%X|f%X|d%X|", (unsigned)prepared->positions[i],
            (unsigned)result->last.classification.flags, (unsigned)result->last.classification.display_damage) < 0)
            return -1;
        victim = result->last.calculated.original.actor.number;
        if (result->last.classification.aftermath &&
            (!result->death.resolution.removed || result->last.calculated.original.actor.damage.kind == 1 ||
                result->last.calculated.original.actor.damage.kind == 3)) {
            if (cg_battle_equipment_aftermath(prepared->pet, victim, aftermath, &result->aftermath) < 0) return -1;
        }
        ++result->processed;
    }
    return 1;
}

int cg_battle_physical_riding_reflection(const cg_battle_riding_attack_preparation *prepared,
                                            const cg_battle_riding_targets_result *targets,
                                            const cg_battle_physical_hit_execution_context *context,
                                            cg_battle_riding_reflection_result *result)
{
    const cg_battle_physical_actor_context *actors;
    cg_character_pet_slot *pet;
    cg_battle_hit_context hit = {0};
    physical_hit_context access;
    uint32_t raw;
    int32_t lost;
    int injured;

    if (prepared == NULL || targets == NULL || context == NULL || context->calculation == NULL ||
        result == NULL || targets->reflection_count < 0 || targets->reflection_count > 20) return -1;
    actors = context->calculation->actors;
    if (!valid(actors) || context->gates == NULL || context->gates->barrier == NULL ||
        context->gates->guard_rate == NULL || context->injury == NULL ||
        context->injury->battle != actors->battle || context->injury->characters != actors->targets->characters)
        return -1;
    memset(result, 0, sizeof(*result));
    result->flags = UINT32_C(0x80000);
    if (targets->reflection_count == 0) return 0;
    pet = cg_character_pool_pet_by_number(actors->skills->actors->characters, prepared->pet);
    if (pet == NULL || pet->pet.fields[0] != 3) return -1;
    result->hp_before = pet->work_860;
    pet->work_858 = 0;
    pet->work_85c = 0;
    pet->pet.fields[9] = result->hp_before;
    if (!cg_battle_physical_actor_read(prepared->pet, actors, &result->source) ||
        !hit_read(&result->source, actors, &result->hit)) return -1;
    access.actors = actors;
    access.gates = context->gates;
    access.synchronized = NULL;
    hit.barrier = hit_barrier;
    hit.guard_rate = hit_guard;
    hit.synchronize = hit_synchronize;
    hit.context = &access;
    result->damage = targets->reflected_damage;
    result->effect = -1;
    result->outcome = cg_battle_hit_physical(&result->hit, &result->hit, &result->damage,
        &result->effect, 0, &hit);
    if (result->outcome < 0 || !cg_battle_hit_character_write(actors->skills->actors->characters, &result->hit))
        return -1;
    effects_write(&result->source);
    result->hp_after = pet->pet.fields[9];
    pet->work_860 = result->hp_after;
    raw = (uint32_t)result->hp_before - (uint32_t)result->hp_after;
    lost = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
    raw = (uint32_t)prepared->hp_before - (uint32_t)lost;
    pet->pet.fields[9] = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
    if (result->hp_before < 1) {
        injured = cg_battle_injury_apply(prepared->pet, prepared->pet, result->outcome == 0 ? 1 : 0,
            0, context->injury);
        if (injured == -2) return -1;
        if (result->outcome != 0) result->flags |= UINT32_C(0x40);
        if (injured != -1) result->flags |= UINT32_C(0x200000);
    }
    return 1;
}

int cg_battle_physical_riding_separate(const cg_battle_riding_attack_preparation *prepared,
                                           const cg_battle_riding_targets_result *targets,
                                           const cg_battle_riding_separation_context *context,
                                           cg_battle_riding_separation *result)
{
    const cg_battle_physical_hit_execution_context *execution;
    const cg_battle_physical_actor_context *actors;
    const cg_battle_riding_cleanup_context *riding;
    cg_character_pet_slot *pet;

    if (prepared == NULL || targets == NULL || context == NULL || context->targets == NULL ||
        context->targets->resolution == NULL || context->targets->resolution->hit == NULL ||
        context->targets->resolution->hit->calculation == NULL || context->experience == NULL ||
        context->riding == NULL || context->riding->entry == NULL || result == NULL) return -1;
    execution = context->targets->resolution->hit;
    actors = execution->calculation->actors;
    riding = context->riding;
    if (!valid(actors) || context->experience->skills != actors->skills ||
        riding->entry->battle != actors->battle || riding->entry->actors != actors->skills->actors ||
        riding->entry->characters != actors->targets->characters || riding->output != context->targets->output ||
        riding->dismount == NULL || riding->recalculate == NULL) return -1;
    pet = cg_character_pool_pet_by_number(actors->skills->actors->characters, prepared->pet);
    if (pet == NULL || pet->pet.fields[0] != 3) return -1;
    memset(result, 0, sizeof(*result));
    if (cg_battle_skill_use(actors->battle, prepared->pet, actors->skills, context->experience) < 0) return -1;
    pet->pet.fields[9] = prepared->hp_before;
    if (cg_battle_physical_riding_reflection(prepared, targets, execution, &result->reflection) < 0 ||
        cg_battle_entry_separate_pair(prepared->rider, prepared->pet, riding->entry, riding->dismount,
            riding->recalculate, riding->context, &result->separated) != 1 ||
        cg_battle_entry_riding_snapshot_flags(&result->separated, riding->entry, riding->output,
            result->reflection.flags) != 1) return -1;
    return 1;
}

static int riding_source_death(int pet, const cg_battle_riding_command_result *command,
                                  const cg_battle_physical_resolution_context *context)
{
    const cg_battle_settlement_context *settlement = context->death->settlement;
    const cg_battle_death_context *death = settlement->death;
    cg_battle_death_resolution_result resolution;
    cg_battle_settlement_result accounting;
    cg_battle_death_pet_change change;
    int positions[10];
    int position;
    int source;
    int severe = command->targets.reflection_count != 0 && command->separation.reflection.outcome != 0;
    int i;

    position = cg_battle_roster_position(&death->battle->roster, pet, death->characters);
    if (position < 0) return -1;
    for (i = 0; i < command->targets.reflection_count; ++i) {
        source = command->targets.reflected_positions[i];
        if (cg_battle_roster_character(&death->battle->roster, source, death->characters) < 0) continue;
        if (cg_battle_skill_kill_fame(death->battle, source, position, 0,
            death->characters, death->skills->jobs, death->fame) != 1) return -1;
    }
    /* The native accounting source is read past the initialized reflector list. */
    if (death->battle->accounting_mode == 1) {
        for (i = 0; i < 10; ++i) positions[i] = -1;
        positions[0] = position;
        if (cg_battle_settlement_account(pet, -1, positions, settlement, &accounting) != 1) return -1;
    }
    if (severe) {
        if (context->notifications == NULL || context->notifications->pet_changed == NULL ||
            !cg_battle_actor_death_prepare(death->characters->characters, pet, 1, &change)) return -1;
        context->notifications->pet_changed(context->notifications->context, change.owner,
                                           change.previous_pet, UINT32_C(0x1000000));
    }
    return cg_battle_settlement_resolve(pet, pet, severe, 0, context->death, &resolution);
}

int cg_battle_physical_riding_command(int position, const cg_battle_riding_command_context *context,
                                         cg_battle_riding_command_result *result)
{
    const cg_battle_riding_targets_context *targets;
    const cg_battle_physical_actor_context *actors;
    cg_character_pet_slot *pet;
    int status;

    if (context == NULL || context->separation == NULL || context->separation->targets == NULL ||
        context->action_factor == NULL || result == NULL) return -1;
    targets = context->separation->targets;
    if (targets->resolution == NULL || targets->resolution->death == NULL ||
        targets->resolution->death->settlement == NULL || targets->resolution->death->settlement->death == NULL ||
        targets->resolution->hit == NULL ||
        targets->resolution->hit->calculation == NULL || targets->output == NULL) return -1;
    actors = targets->resolution->hit->calculation->actors;
    if (!valid(actors)) return -1;
    memset(result, 0, sizeof(*result));
    status = cg_battle_physical_riding_start(position, context->animation, actors, targets->output,
        context->action_factor, &result->prepared);
    if (status != 1) return status;
    if (cg_battle_physical_riding_targets(&result->prepared, targets, &result->targets) < 0 ||
        cg_battle_physical_riding_separate(&result->prepared, &result->targets,
            context->separation, &result->separation) < 0) return -1;
    pet = cg_character_pool_pet_by_number(actors->skills->actors->characters, result->prepared.pet);
    if (pet == NULL) return -1;
    if (pet->pet.fields[9] <= 0 && riding_source_death(pet->number, result, targets->resolution) < 0) return -1;
    if (cg_battle_output_append_text(targets->output, "FF|") < 0) return -1;
    result->finished = 1;
    return 1;
}

int cg_battle_physical_settle(const cg_battle_physical_hit_result *hit, uint32_t display_flags,
                                const cg_battle_physical_actor_context *actors,
                                const cg_battle_death_resolution_context *death,
                                const cg_battle_magic_death_notifications *notifications,
                                cg_battle_physical_death_result *result)
{
    return physical_settle(hit, display_flags, actors, death, notifications, result, 0);
}

int cg_battle_physical_combination_execute(int positions[11], int target_position, int credit_index,
                                             const cg_battle_combination_execution_context *context,
                                             cg_battle_combination_execution_result *result)
{
    const cg_battle_physical_actor_context *actors;
    const cg_battle_death_context *death;
    cg_battle_physical_calculation_result calculated;
    cg_battle_physical_combination_hit_result hit;
    cg_battle_physical_equipment_result equipment;
    cg_battle_equipment_aftermath_result aftermath;
    cg_battle_character_view view;
    cg_character_runtime *owner;
    int original_target;
    int number;
    int current_target = target_position;
    int settlement_source;
    int accepted;
    int i;
    int last;
    uint32_t flags;

    if (context == NULL || context->calculation == NULL || !valid(context->calculation->actors) ||
        context->gates == NULL || context->injury == NULL || context->equipment == NULL || context->death == NULL ||
        context->death->settlement == NULL || context->death->settlement->death == NULL ||
        context->output == NULL || positions == NULL || result == NULL) return -1;
    actors = context->calculation->actors;
    death = context->death->settlement->death;
    if (death->battle != actors->battle || death->characters != actors->targets->characters ||
        death->skills != actors->skills || context->death->settlement->enemies != actors->enemies ||
        context->injury->battle != actors->battle || context->injury->characters != actors->targets->characters ||
        (context->messages_enabled && (context->start_message == NULL || context->member_message == NULL))) return -1;
    memset(result, 0, sizeof(*result));
    result->last_source = result->last_victim = result->reflected = -1;
    original_target = cg_battle_roster_character(&actors->battle->roster, target_position, actors->targets->characters);
    if (cg_battle_character_read(actors->targets->characters, original_target, &view) != 1) return 0;
    result->last_victim = original_target;
    while (result->members < 10 && positions[result->members] != -1) ++result->members;
    if (result->members == 0) return 0;
    if (positions[result->members] != -1) return -1;
    if (credit_index < 0 || credit_index >= result->members) return -1;
    if (context->messages_enabled) context->start_message(context->context, actors->battle->number);
    for (i = 0; i < result->members; ++i) {
        number = cg_battle_roster_character(&actors->battle->roster, positions[i], actors->targets->characters);
        result->last_source = number;
        result->last_victim = original_target;
        if (cg_battle_character_read(actors->targets->characters, number, &view) != 1 || view.hp < 1) continue;
        owner = cg_character_pool_get(actors->skills->actors->characters, number);
        if (cg_battle_skill_attack_fame(actors->battle, positions[i], current_target,
                owner == NULL ? 0 : owner->state.integers[50], actors->targets->characters, death->fame, &accepted) != 1)
            return -1;
        last = i == result->members - 1;
        if (cg_battle_physical_combination_calculate(number, original_target, context->calculation, &calculated) < 0 ||
            cg_battle_physical_combination_hp(&calculated, result->members, context->member_rate, last,
                &result->state, actors, context->gates, &hit) < 0 ||
            cg_battle_physical_combination_status(&calculated, &hit, last, &result->state,
                context->calculation, context->injury, &flags) < 0) return -1;
        result->last_source = hit.hit.source->number;
        result->last_victim = hit.hit.victim->number;
        if (hit.hit.effect == UINT32_C(0x2000)) result->reflected = hit.attacker.number;
        if (cg_battle_physical_combination_output(positions[i], flags, &hit, actors, context->equipment,
                context->output, &equipment, &aftermath) < 0) return -1;
        result->flags = equipment.flags;
        if (context->messages_enabled)
            context->member_message(context->context, actors->battle->number,
                                    &calculated, &hit, &result->state, equipment.flags);
        current_target = cg_battle_roster_position(&actors->battle->roster, result->last_victim,
                                                      actors->targets->characters);
        if (!cg_battle_roster_combination_mark(&actors->battle->roster, current_target,
                                                  result->state.severity, &result->side)) return -1;
        ++result->processed;
    }
    settlement_source = result->last_source;
    if (cg_battle_character_read(actors->targets->characters, result->last_victim, &view) == 1 && view.hp < 1) {
        if (cg_battle_settlement_combination_credit(result->last_victim, positions, credit_index,
                context->death->settlement, &result->credit) < 0) return -1;
        settlement_source = result->credit.last_member;
        if (cg_battle_settlement_combination_target_death(result->last_victim, settlement_source,
                result->state.severity, positions, context->death, context->notifications, &result->target_death) < 0)
            return -1;
    }
    if (cg_battle_settlement_combination_reflected_death(result->reflected, settlement_source,
            result->last_victim, result->state.severity, positions, context->death,
            context->notifications, &result->reflected_death) < 0) return -1;
    return 1;
}

int cg_battle_physical_pierce_settle(const cg_battle_physical_hit_result *hit, uint32_t display_flags,
                                    const cg_battle_physical_actor_context *actors,
                                    const cg_battle_death_resolution_context *death,
                                    const cg_battle_magic_death_notifications *notifications,
                                    cg_battle_physical_death_result *result)
{
    cg_battle_physical_hit_result ordinary;

    if (hit == NULL || hit->hit_result < 0) return -1;
    ordinary = *hit;
    if (hit->resolution.victim == &hit->attacker) ordinary.resolution.victim = &ordinary.attacker;
    else if (hit->resolution.victim == &hit->defender) ordinary.resolution.victim = &ordinary.defender;
    else return -1;
    ordinary.hit_result = 0;
    return physical_settle(&ordinary, display_flags, actors, death, notifications, result, 0);
}

int cg_battle_physical_self_execute(int position, const int *history, int count,
                                    const cg_battle_physical_collateral_execution_context *context,
                                    cg_battle_physical_collateral_execution_result *result, int *cover_position)
{
    const cg_battle_physical_resolution_context *resolution;
    const cg_battle_physical_hit_execution_context *execution;
    const cg_battle_physical_actor_context *actors;
    cg_battle_actor_state source;
    int number;
    int defender;

    if (context == NULL || context->resolution == NULL || context->resolution->hit == NULL ||
        context->resolution->hit->calculation == NULL || context->output == NULL || result == NULL ||
        cover_position == NULL) return -1;
    resolution = context->resolution;
    execution = resolution->hit;
    actors = execution->calculation->actors;
    if (!valid(actors) || execution->message == NULL) return -1;
    memset(result, 0, sizeof(*result));
    *cover_position = -1;
    number = cg_battle_roster_character(&actors->battle->roster, position, actors->targets->characters);
    if (cg_battle_actor_read(actors->skills->actors, number, &source) != 1) return 0;
    if (cg_battle_physical_self_target(position, history, count, execution->calculation,
                                        cover_position, &defender) != 1 ||
        cg_battle_physical_collateral_calculate(number, defender, execution->calculation->dodge_rate == NULL ?
                                                context->dodge_rate : *execution->calculation->dodge_rate,
                                                execution->calculation, &result->calculated) != 1 ||
        cg_battle_physical_collateral_apply(&result->calculated, actors, execution->gates,
                                            execution->injury, &result->hit) != 1 ||
        cg_battle_physical_result_flags(&result->calculated, &result->hit,
                                        execution->calculation, &result->flags) != 1) return -1;
    if (*cover_position >= 0) result->flags |= UINT32_C(0x200);
    if (execution->message(execution->context, actors->battle->number, &result->hit) != 1 ||
        cg_battle_physical_collateral_injury(&result->hit) < 0) return -1;
    if (physical_settle(&result->hit, result->flags, actors, resolution->death, resolution->notifications,
                        &result->death, 1) < 0) return -1;
    result->flags = result->death.flags;
    if (cg_battle_physical_output(position, position, 3, result->flags, &result->hit, context->output) != 1)
        return -1;
    if ((uint32_t)*cover_position < 20u &&
        cg_battle_output_append(context->output, "%X|", (unsigned)*cover_position) < 0) return -1;
    result->hits = 1;
    result->finished = 1;
    return 1;
}

int cg_battle_physical_normal_tail(const cg_battle_physical_command_tail_options *options,
                                    const cg_battle_physical_command_tail_context *context,
                                    cg_battle_physical_command_tail_result *result)
{
    const cg_battle_physical_actor_context *actors;
    int counter;
    int status;
    int temporary;

    if (options == NULL || context == NULL || result == NULL || options->last_target == NULL ||
        context->header == NULL || context->counter == NULL || context->counter->calculation == NULL ||
        context->header->output == NULL || context->counter->output != context->header->output ||
        context->started == NULL) return -1;
    actors = context->header->actors;
    if (!valid(actors) || context->counter->calculation->actors != actors) return -1;
    memset(result, 0, sizeof(*result));
    result->position = result->counters.position = options->position;
    result->cover_position = -1;
    counter = !options->skip_counter && options->last_result != 3;
    if (options->last_result == 2 && actors->battle->work_70 != -1) {
        *options->last_target = actors->battle->work_70;
        counter = 1;
    }
    while (counter && result->counters.continuations < options->counter_limit) {
        if (actors->battle->work_1e70 != 0 &&
            actors->battle->work_1e6c <= result->counters.continuations) break;
        status = cg_battle_physical_counter_execute(*options->last_target, result->position,
                                                    context->counter, &result->counters.last);
        ++result->counters.attempts;
        if (status < 0) return -1;
        if (status == 0) break;
        ++result->counters.continuations;
        temporary = *options->last_target;
        *options->last_target = result->position;
        result->position = temporary;
    }
    result->counters.position = result->position;
    result->counters.finished = 1;
    if (*context->started == 1) {
        if (cg_battle_output_append_text(context->header->output, "FF|") < 0) return -1;
        *context->started = 0;
    }
    result->finished = 1;
    return 1;
}

int cg_battle_physical_command_tail(const cg_battle_physical_command_tail_options *options,
                                    const cg_battle_physical_command_tail_context *context,
                                    cg_battle_physical_command_tail_result *result)
{
    const cg_battle_physical_actor_context *actors;
    const cg_battle_physical_calculation_context *calculation;
    cg_battle_actor_state source;
    int number;
    int counter;

    if (options == NULL || context == NULL || result == NULL || options->last_target == NULL ||
        options->groups < -1 || options->groups > 40 || (options->groups > 0 && options->history == NULL) ||
        context->header == NULL || context->counter == NULL || context->counter->calculation == NULL ||
        context->secondary == NULL || context->secondary->resolution == NULL ||
        context->secondary->resolution->hit == NULL || context->started == NULL) return -1;
    actors = context->header->actors;
    calculation = context->secondary->resolution->hit->calculation;
    if (!valid(actors) || calculation == NULL || calculation->actors != actors ||
        context->counter->calculation->actors != actors || context->header->output == NULL ||
        context->secondary->output != context->header->output ||
        context->counter->output != context->header->output ||
        calculation->damage_factor == NULL || calculation->weather == NULL || calculation->dodge_rate == NULL ||
        calculation->damage_factor != context->counter->damage_factor ||
        calculation->weather != context->counter->weather ||
        calculation->dodge_rate != context->counter->calculation->dodge_rate) return -1;
    memset(result, 0, sizeof(*result));
    result->position = options->position;
    result->cover_position = -1;
    number = cg_battle_roster_character(&actors->battle->roster, options->position, actors->targets->characters);
    counter = !options->skip_counter;
    if (options->last_result == 2 && actors->battle->work_70 != -1) {
        *options->last_target = actors->battle->work_70;
        counter = 1;
    }
    if (counter) {
        if (cg_battle_physical_command_counters(options->position, options->last_target, options->counter_limit,
                                                context->header, context->counter, &result->counters) != 1)
            return -1;
        result->position = result->counters.position;
    }
    if (cg_battle_actor_read(actors->skills->actors, number, &source) == 1 && source.action[0] == 2506) {
        if (cg_battle_physical_self_execute(result->position, options->history, options->groups,
                                            context->secondary, &result->secondary, &result->cover_position) < 0)
            return -1;
    }
    if (cg_battle_actor_read(actors->skills->actors, number, &source) == 1 && source.action[0] == 4002) {
        if (cg_battle_physical_collateral_execute(result->position, context->secondary, &result->secondary) < 0)
            return -1;
    }
    if (*context->started == 1) {
        if (cg_battle_output_append_text(context->header->output, "FF|") < 0) return -1;
        *context->started = 0;
    }
    result->finished = 1;
    return 1;
}

int cg_battle_physical_collateral_execute(int position,
                                            const cg_battle_physical_collateral_execution_context *context,
                                            cg_battle_physical_collateral_execution_result *result)
{
    const cg_battle_physical_resolution_context *resolution;
    const cg_battle_physical_hit_execution_context *execution;
    const cg_battle_physical_actor_context *actors;
    cg_battle_actor_state source;
    uint32_t flags;
    int number;
    int target;
    int defender;
    int i;

    if (context == NULL || context->resolution == NULL || context->resolution->hit == NULL ||
        context->resolution->hit->calculation == NULL || context->output == NULL || result == NULL) return -1;
    resolution = context->resolution;
    execution = resolution->hit;
    actors = execution->calculation->actors;
    if (!valid(actors) || execution->message == NULL) return -1;
    memset(result, 0, sizeof(*result));
    number = cg_battle_roster_character(&actors->battle->roster, position, actors->targets->characters);
    if (cg_battle_actor_read(actors->skills->actors, number, &source) != 1) return 0;
    if (source.side < 0 || source.side > 1) return -1;
    if (execution->calculation->position_values == NULL) return -1;
    position_count(number, actors, execution->calculation->position_values);
    for (i = 0; i < 5; ++i) {
        target = cg_battle_target_collateral(actors->targets, position, source.side, i);
        if (target == -2) return -1;
        if (target == -1) continue;
        defender = cg_battle_roster_character(&actors->battle->roster, target, actors->targets->characters);
        if (cg_battle_physical_collateral_calculate(number, defender, execution->calculation->dodge_rate == NULL ?
                                                    context->dodge_rate : *execution->calculation->dodge_rate,
                                                    execution->calculation, &result->calculated) != 1 ||
            cg_battle_physical_collateral_apply(&result->calculated, actors, execution->gates,
                                                execution->injury, &result->hit) != 1 ||
            cg_battle_physical_result_flags(&result->calculated, &result->hit,
                                            execution->calculation, &flags) != 1) return -1;
        result->flags |= flags;
        if (execution->message(execution->context, actors->battle->number, &result->hit) != 1 ||
            cg_battle_physical_collateral_injury(&result->hit) < 0) return -1;
        if (physical_settle(&result->hit, result->flags, actors, resolution->death, resolution->notifications,
                            &result->death, 1) < 0) return -1;
        result->flags = result->death.flags;
        if (cg_battle_physical_output(position, target, 3, result->flags, &result->hit, context->output) != 1)
            return -1;
        ++result->hits;
    }
    result->finished = 1;
    return 1;
}
