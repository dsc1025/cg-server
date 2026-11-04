#include "battle_hit.h"
#include "battle_status.h"

#include <limits.h>
#include <stddef.h>

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

static int integer(double value, int32_t *out)
{
    *out = value >= INT32_MIN && value < 2147483648.0 ? (int32_t)value : INT32_MIN;
    return 1;
}

static int guard_active(const cg_battle_hit_actor *actor)
{
    return actor->effects != NULL && cg_battle_effects_can_act(actor->effects) && actor->effects->work_11c < 1;
}

static int finish(cg_battle_hit_actor *actor, int32_t proposed, int32_t *damage,
                    const cg_battle_hit_context *context)
{
    int result;
    int32_t accumulated;
    double threshold = (double)actor->maximum_hp * 1.2 + 20.0;

    if (proposed < 0) {
        if (actor->kind == 70) *damage = signed_value((uint32_t)*damage - 1u);
        actor->hp = actor->maximum_hp > 0 ? actor->kind == 70 : actor->maximum_hp;
    }
    else if (actor->kind == 70 && proposed == 0) {
        *damage = signed_value((uint32_t)*damage - 1u);
        actor->hp = actor->maximum_hp > 0 ? 1 : actor->maximum_hp;
    }
    else actor->hp = proposed < actor->maximum_hp ? proposed : actor->maximum_hp;
    if (context->synchronize != NULL) context->synchronize(context->context, actor);
    actor->damage_count = signed_value((uint32_t)actor->damage_count + 1u);
    if (threshold <= (double)*damage) {
        actor->overkill = 0;
        return 2;
    }
    if (proposed < 0) {
        accumulated = signed_value((uint32_t)actor->overkill - (uint32_t)proposed);
        actor->overkill = accumulated;
        if (threshold <= (double)accumulated) {
            result = (actor->flags & UINT32_C(0x40)) != 0 ? 2 : 1;
            actor->overkill = 0;
            return result;
        }
    }
    if ((actor->flags & UINT32_C(0x40)) != 0) {
        actor->overkill = 0;
        return 2;
    }
    return 0;
}

int cg_battle_hit_life_drain_finish(cg_battle_hit_actor *actor, int32_t proposed, int32_t damage,
                                    const cg_battle_hit_context *context)
{
    int32_t accumulated;
    double threshold;

    if (actor == NULL || context == NULL) return -1;
    threshold = (double)actor->maximum_hp * 1.2 + 20.0;
    if (proposed < 0) actor->hp = actor->maximum_hp > 0 ? 0 : actor->maximum_hp;
    else actor->hp = proposed < actor->maximum_hp ? proposed : actor->maximum_hp;
    if (context->synchronize != NULL) context->synchronize(context->context, actor);
    actor->damage_count = signed_value((uint32_t)actor->damage_count + 1u);
    if (threshold <= (double)damage) {
        actor->overkill = 0;
        return 2;
    }
    if (proposed < 0) {
        accumulated = signed_value((uint32_t)actor->overkill - (uint32_t)proposed);
        actor->overkill = accumulated;
        if (threshold <= (double)accumulated) {
            actor->overkill = 0;
            return 1;
        }
    }
    return 0;
}

int cg_battle_hit_sacrifice(cg_battle_hit_actor *actor, int32_t damage,
                              cg_battle_sacrifice_hit_state *state,
                              const cg_battle_hit_context *context, uint32_t *flags)
{
    int32_t proposed;
    double threshold;

    if (actor == NULL || state == NULL || context == NULL || flags == NULL ||
        state->severity < 0 || state->severity > 2) return -1;
    proposed = signed_value((uint32_t)actor->hp - (uint32_t)damage);
    if (proposed < 0) {
        state->excess = signed_value((uint32_t)damage - (uint32_t)actor->hp);
        proposed = 0;
    }
    actor->hp = proposed < actor->maximum_hp ? proposed : actor->maximum_hp;
    threshold = (double)actor->maximum_hp * 1.2 + 20.0;
    if (context->synchronize != NULL) context->synchronize(context->context, actor);
    actor->damage_count = signed_value((uint32_t)actor->damage_count + 1u);
    if ((double)damage >= threshold) state->severity = 2;
    else if (state->excess > 0) {
        state->excess = signed_value((uint32_t)state->excess + (uint32_t)actor->overkill);
        actor->overkill = state->excess;
        if ((double)state->excess >= threshold) state->severity = 1;
    }
    if (state->severity != 0) actor->overkill = 0;
    *flags = 1;
    if (actor->effects != NULL && actor->effects->work_110 > 0) {
        actor->effects->work_110 = 0;
        *flags |= UINT32_C(0x100000);
    }
    return state->severity;
}

int cg_battle_hit_physical(cg_battle_hit_actor *attacker, cg_battle_hit_actor *defender,
                            int32_t *damage, int32_t *flags, int mode,
                            const cg_battle_hit_context *context)
{
    cg_battle_hit_actor *victim;
    uint32_t effect;
    int32_t amount;
    int32_t reduction = 0;
    int32_t proposed;
    int32_t reduced;
    int32_t parameter;
    int respects_effects;
    int special_guard;
    int barrier;
    float value;
    volatile float scaled;

    if (attacker == NULL || defender == NULL || damage == NULL || flags == NULL || context == NULL ||
        context->barrier == NULL || context->guard_rate == NULL) return -1;
    amount = *damage;
    if (amount < 0) return 0;
    if (mode == 0 && *flags != -1) {
        barrier = context->barrier(context->context, attacker->number, defender->number);
        if (barrier < 0) return -1;
        if (barrier) {
            *flags = INT32_C(0x20000000);
            return 0;
        }
    }
    effect = cg_battle_effects_physics(defender->effects, defender->type_state);
    if (*flags == -1) {
        if (effect != UINT32_C(0x10000000)) effect = UINT32_MAX;
    }
    else {
        if (amount == 0 && effect != 0) amount = attacker->action != 4003 && attacker->action != 22;
        if (effect == UINT32_C(0x2000) && *flags != -3) {
            if (!attacker->ranged) {
                if ((attacker->action == 18 || attacker->action == 28 || attacker->action == 33 ||
                     attacker->action == 4000) && mode != 1) *flags = -2;
            }
            else if (attacker->action != 64 || (attacker->weapon_flags & 1u) == 0) *flags = -2;
        }
    }
    special_guard = defender->action == 43 && attacker->action != 22 && attacker->action != 4003 &&
                        guard_active(defender);
    if (special_guard && *flags != -2 && mode != 2 &&
        !context->guard_rate(context->context, defender->number, &reduction)) return -1;
    respects_effects = (attacker->action != 22 && attacker->action != 4003) ||
                        defender->action == 43 || defender->action == 1;
    victim = defender;
    proposed = defender->hp;
    if (respects_effects && effect == UINT32_C(0x10000000)) {
        amount = 0;
        *flags = INT32_C(0x10000000);
    }
    else if (respects_effects && effect == UINT32_C(0x4000)) {
        if (*flags != -3) {
            if (!integer((double)reduction * -0.01 * amount + amount, &reduced)) return -1;
            value = (float)reduced;
            parameter = context->physical_effect_parameter == NULL ?
                        defender->effects->effect_parameter : *context->physical_effect_parameter;
            scaled = value * (float)((double)parameter * 0.01);
            if (!integer(scaled + value, &amount)) return -1;
            proposed = signed_value((uint32_t)defender->hp + (uint32_t)amount);
        }
        *flags = INT32_C(0x4000);
        cg_battle_effects_consume(defender->effects);
    }
    else if (respects_effects && effect == UINT32_C(0x2000)) {
        int32_t guardian_parameter = 0;
        const int32_t *reflection_parameter = context->physical_effect_parameter;

        if (reflection_parameter == NULL) reflection_parameter = &defender->effects->effect_parameter;
        if (defender->kind == 70) {
            guardian_parameter = *reflection_parameter;
            reflection_parameter = &guardian_parameter;
        }
        cg_battle_effects_consume(defender->effects);
        if (*flags != -3 && *flags != -2) {
            if (!integer((double)reduction * -0.01 * amount + amount, &reduced)) return -1;
            value = (float)reduced;
            /* Native reflection clears the cached entry before reading the roster parameter. */
            parameter = *reflection_parameter;
            scaled = value * (float)((double)parameter * 0.01);
            if (!integer(scaled + value, &amount)) return -1;
            proposed = signed_value((uint32_t)attacker->hp - (uint32_t)amount);
            victim = attacker;
        }
        *flags = INT32_C(0x2000);
    }
    else if (respects_effects && effect == UINT32_C(0x8000)) {
        parameter = context->physical_effect_parameter == NULL ?
                    defender->effects->effect_parameter : *context->physical_effect_parameter;
        if (parameter < 2) cg_battle_effects_consume(defender->effects);
        else if (context->physical_effect_parameter != NULL) *context->physical_effect_parameter = parameter - 1;
        else defender->effects->effect_parameter = parameter - 1;
        *flags = INT32_C(0x8000);
    }
    else if (respects_effects && *flags == -2) {
        cg_battle_effects_consume(defender->effects);
    }
    else {
        *flags = 0;
        if (!integer((double)reduction * -0.01 * amount + amount, &amount)) return -1;
        if (special_guard && mode != 2) {
            *flags = INT32_C(0x400);
            if (amount < 1) amount = 1;
        }
        proposed = signed_value((uint32_t)defender->hp - (uint32_t)amount);
    }
    *damage = amount;
    return finish(victim, proposed, damage, context);
}

int cg_battle_hit_combination(cg_battle_hit_actor *attacker, cg_battle_hit_actor *defender,
                                 int32_t damage, int members, float member_rate, int last,
                                 cg_battle_combination_hit_state *state, const cg_battle_hit_context *context,
                                 cg_battle_combination_hit_result *result)
{
    uint32_t effect;
    int32_t flags;
    int32_t reduced;
    int severity;
    int separate;
    double value;
    volatile float factor;
    volatile float amount;

    if (attacker == NULL || defender == NULL || state == NULL || context == NULL || result == NULL ||
        context->barrier == NULL || context->guard_rate == NULL || members < 1 || members > 10 ||
        state->severity < 0 || state->severity > 2) return -1;
    effect = cg_battle_effects_physics(defender->effects, defender->type_state);
    separate = effect == UINT32_C(0x10000000) || effect == UINT32_C(0x4000) ||
                effect == UINT32_C(0x8000) || (effect == UINT32_C(0x2000) && !attacker->ranged);
    result->amount = damage < 1 ? 1 : damage;
    result->hit_flags = 0;
    result->effect = effect;
    result->source = effect == UINT32_C(0x2000) ? defender : attacker;
    result->victim = effect == UINT32_C(0x2000) ? attacker : defender;
    result->wear = effect != UINT32_C(0x4000) && effect != UINT32_C(0x8000) &&
                        effect != UINT32_C(0x10000000);
    if (separate) {
        if (effect == UINT32_C(0x10000000)) result->amount = 0;
        flags = 0;
        if (cg_battle_hit_physical(attacker, defender, &result->amount, &flags, 0, context) < 0) return -1;
        result->hit_flags = flags;
    } else {
        if (defender->action == 43 && guard_active(defender)) {
            if (!context->guard_rate(context->context, defender->number, &state->guard_rate)) return -1;
            result->effect = UINT32_C(0x400);
            result->source = attacker;
            result->victim = defender;
        }
        value = (double)state->guard_rate * -0.01 * (double)result->amount + (double)result->amount;
        reduced = value >= INT32_MIN && value < 2147483648.0 ? (int32_t)value : INT32_MIN;
        if (reduced < 1) reduced = 1;
        factor = (float)members * member_rate;
        factor = factor + 1.0f;
        amount = factor * (float)reduced;
        if (!integer((double)amount, &result->amount)) result->amount = INT32_MIN;
        state->total = signed_value((uint32_t)state->total + (uint32_t)result->amount);
    }
    if (last) {
        if (state->total < 1) state->total = 1;
        flags = -1;
        severity = cg_battle_hit_physical(attacker, defender, &state->total, &flags, 2, context);
        if (severity < 0) return -1;
        state->severity = severity;
        result->hit_flags = flags;
        if (((uint32_t)flags & UINT32_C(0x10000000)) != 0) state->total = 0;
    }
    return 1;
}

int cg_battle_hit_combination_status(int outcome, int last, int32_t source_level,
                                        cg_battle_effects *original_effects,
                                        cg_battle_combination_hit_state *state,
                                        const cg_battle_combination_hit_result *hit,
                                        const cg_battle_injury_context *injury, uint32_t *flags)
{
    cg_battle_hit_actor *victim;
    int forced;
    int draw;
    int status;

    if (outcome < 0 || outcome > 4 || state == NULL || hit == NULL || hit->source == NULL ||
        hit->victim == NULL || injury == NULL || flags == NULL || state->severity < 0 || state->severity > 2)
        return -1;
    victim = hit->victim;
    if (state->maximum_level < 1) state->maximum_level = 1;
    if (source_level > state->maximum_level) state->maximum_level = source_level;
    *flags = 0;
    if (original_effects != NULL && original_effects->work_110 > 0 &&
        hit->effect != UINT32_C(0x2000) && hit->effect != UINT32_C(0x4000) &&
        hit->effect != UINT32_C(0x8000) && hit->effect != UINT32_C(0x10000000)) {
        original_effects->work_110 = 0;
        *flags |= UINT32_C(0x100000);
    }
    if (outcome != 3) *flags |= hit->effect | (outcome == 1 ? 2u : 1u);
    if (outcome == 1 && hit->effect != UINT32_C(0x10000000) && victim->hp <= victim->maximum_hp / 4) {
        status = cg_battle_injury_apply(victim->number, hit->source->number, 0, 0, injury);
        if (status == -2) return -1;
        if (status != -1) *flags |= UINT32_C(0x200000);
    }
    if (victim->action == 1) *flags |= 4u;
    if (victim->hp < 1) {
        forced = (victim->flags & UINT32_C(0x40)) != 0;
        if (!forced && victim->kind == 2 && (*flags & 2u) != 0) {
            if (injury->random == NULL) return -1;
            draw = injury->random(injury->random_context, 1, 100);
            if (draw < 1 || draw > 100) return -1;
            forced = draw < 50;
        }
        if (last) {
            status = cg_battle_injury_apply(victim->number, hit->source->number, 0, state->maximum_level, injury);
            if (status == -2) return -1;
            if (status != -1) *flags |= UINT32_C(0x200000);
        }
        if (forced) state->severity = 1;
        *flags |= state->severity != 0 ? UINT32_C(0x60) : UINT32_C(0x20);
    }
    return 1;
}

int cg_battle_hit_physical_resolve(cg_battle_hit_actor *attacker, cg_battle_hit_actor *defender,
                                    int32_t *damage, int32_t *flags, int mode,
                                    cg_battle_physical_resolution *resolution,
                                    const cg_battle_hit_context *context)
{
    int result = 0;

    if (attacker == NULL || defender == NULL || damage == NULL || flags == NULL || resolution == NULL ||
        context == NULL || resolution->outcome < 0 || resolution->outcome > 4) return -1;
    if (resolution->outcome != 3) {
        result = cg_battle_hit_physical(attacker, defender, damage, flags, mode, context);
        if (result < 0) return result;
    }
    if (cg_battle_hit_physical_status(attacker, defender, *damage, *flags, resolution) < 0) return -1;
    return result;
}

int cg_battle_hit_physical_status(cg_battle_hit_actor *attacker, cg_battle_hit_actor *defender,
                                    int32_t damage, int32_t flags, cg_battle_physical_resolution *resolution)
{
    if (attacker == NULL || defender == NULL || resolution == NULL ||
        resolution->outcome < 0 || resolution->outcome > 4) return -1;
    resolution->victim = flags == INT32_C(0x2000) ? attacker : defender;
    resolution->status_flags = 0;
    if (resolution->outcome == 1 && flags != INT32_C(0x10000000) && flags != INT32_C(0x20000000) &&
        resolution->victim->hp <= resolution->victim->maximum_hp / 4) {
        int injured = cg_battle_injury_apply(resolution->victim->number,
                            resolution->victim == attacker ? defender->number : attacker->number,
                            0, 0, resolution->injury);

        if (injured == -2) return -1;
        if (injured != -1) resolution->status_flags |= UINT32_C(0x200000);
    }
    resolution->status_flags |= cg_battle_status_after_physical(resolution->original_effects,
                                    resolution->victim->action, damage, flags, resolution->preserve_sleep);
    return 1;
}

int cg_battle_hit_magic(cg_battle_hit_actor *attacker, cg_battle_hit_actor *defender,
                        int32_t *damage, int32_t *flags, const cg_battle_hit_context *context)
{
    cg_battle_hit_actor *victim = defender;
    uint32_t effect;
    int32_t amount;
    int32_t reduction;
    int32_t proposed;
    int32_t parameter;
    int barrier;

    if (attacker == NULL || defender == NULL || damage == NULL || flags == NULL || context == NULL ||
        context->barrier == NULL || context->guard_rate == NULL) return -1;
    amount = *damage;
    if (amount < 0) return 0;
    barrier = context->barrier(context->context, attacker->number, defender->number);
    if (barrier < 0) return -1;
    if (barrier && *flags != -1) {
        *flags = INT32_C(0x20000000);
        return 0;
    }
    effect = cg_battle_effects_physics(defender->effects, defender->type_state);
    if (effect == 0) effect = cg_battle_effects_magic(defender->effects, defender->type_state);
    if (defender->action == 43 && guard_active(defender)) {
        if (!context->guard_rate(context->context, defender->number, &reduction) ||
            !integer((double)reduction * -0.01 * amount + amount, &amount)) return -1;
        if (amount < 1) amount = 1;
    }
    proposed = defender->hp;
    if (effect == UINT32_C(0x10000000)) {
        amount = 0;
        *flags = INT32_C(0x10000000);
    }
    else if (*flags == -1) {
        *flags = 0;
        proposed = signed_value((uint32_t)defender->hp - (uint32_t)amount);
    }
    else if (effect == UINT32_C(0x4000) || effect == UINT32_C(0x20000)) {
        *flags = (int32_t)effect;
        parameter = context->magic_effect_parameter == NULL ?
                    defender->effects->effect_parameter : *context->magic_effect_parameter;
        if (!integer(((double)parameter * amount) / 100.0 + amount, &amount)) return -1;
        proposed = signed_value((uint32_t)defender->hp + (uint32_t)amount);
        cg_battle_effects_consume(defender->effects);
    }
    else if (effect == UINT32_C(0x2000) || effect == UINT32_C(0x10000)) {
        *flags = (int32_t)effect;
        parameter = context->magic_effect_parameter == NULL ?
                    defender->effects->effect_parameter : *context->magic_effect_parameter;
        if (!integer(((double)parameter * amount) / 100.0 + amount, &amount)) return -1;
        /* Native 0x1400ec5a8..0x1400ec61f preserves HP in this reflection branch. */
        proposed = attacker->hp;
        cg_battle_effects_consume(defender->effects);
        victim = attacker;
    }
    else if (effect == UINT32_C(0x8000) || effect == UINT32_C(0x40000)) {
        *flags = (int32_t)effect;
        parameter = context->magic_effect_parameter == NULL ?
                    defender->effects->effect_parameter : *context->magic_effect_parameter;
        if (parameter < 2) cg_battle_effects_consume(defender->effects);
        else if (context->magic_effect_parameter != NULL) *context->magic_effect_parameter = parameter - 1;
        else defender->effects->effect_parameter = parameter - 1;
    }
    else {
        *flags = 0;
        if (guard_active(defender)) {
            if (defender->action == 1) *flags = 4;
            else if (defender->action == 44) *flags = INT32_C(0x800);
            else if (defender->action == 43) *flags = INT32_C(0x400);
        }
        proposed = signed_value((uint32_t)defender->hp - (uint32_t)amount);
    }
    *damage = amount;
    return finish(victim, proposed, damage, context);
}

int cg_battle_hit_magic_drain(cg_battle_hit_actor *attacker, cg_battle_hit_actor *defender,
                                int32_t *damage, int32_t *flags, int mode,
                                const cg_battle_hit_context *context)
{
    cg_battle_hit_actor *victim = defender;
    uint32_t effect;
    int32_t amount;
    int32_t proposed;
    int32_t parameter;
    int32_t reduction;
    int result;
    volatile float rate;
    volatile float scaled;

    if (attacker == NULL || defender == NULL || damage == NULL || flags == NULL || context == NULL ||
        context->barrier == NULL || context->guard_rate == NULL || context->dummy_doll == NULL) return -1;
    if (((uint32_t)*flags & 8u) != 0) return 0;
    result = context->barrier(context->context, attacker->number, defender->number);
    if (result < 0) return -1;
    if (result) {
        *flags = INT32_C(0x20000000);
        return 0;
    }
    *flags = 0;
    amount = *damage < 1 ? 1 : *damage;
    result = context->dummy_doll(context->context, defender->number, amount, 2);
    if (result < 0) return -1;
    if (result && defender->effects != NULL) {
        defender->effects->magic_nullify = signed_value((uint32_t)defender->effects->magic_nullify + 1u);
    }
    effect = cg_battle_effects_magic(defender->effects, defender->type_state);
    proposed = defender->hp;
    if (effect == UINT32_C(0x10000000)) {
        *flags = INT32_C(0x10000000);
    }
    else if (effect == UINT32_C(0x20000)) {
        parameter = context->magic_effect_parameter == NULL ?
                    defender->effects->effect_parameter : *context->magic_effect_parameter;
        rate = (float)((double)parameter * 0.01);
        scaled = rate * (float)amount;
        if (!integer(scaled + (float)amount, &amount)) return -1;
        proposed = signed_value((uint32_t)defender->hp + (uint32_t)amount);
        cg_battle_effects_consume(defender->effects);
        *flags = INT32_C(0x20000);
    }
    else if (effect == UINT32_C(0x10000)) {
        parameter = context->magic_effect_parameter == NULL ?
                    defender->effects->effect_parameter : *context->magic_effect_parameter;
        rate = (float)((double)parameter * 0.01);
        cg_battle_effects_consume(defender->effects);
        scaled = (float)amount * rate;
        if (!integer(scaled + (float)amount, &amount)) return -1;
        *flags = INT32_C(0x10000);
        if (mode == 1) {
            *damage = amount;
            return 0;
        }
        if (mode == 2 && amount < 1) amount = 1;
        proposed = signed_value((uint32_t)attacker->hp - (uint32_t)amount);
        if (mode == 2 && proposed >= 0) proposed = signed_value((uint32_t)proposed + (uint32_t)(amount / 2));
        victim = attacker;
    }
    else if (effect == UINT32_C(0x40000)) {
        parameter = context->magic_effect_parameter == NULL ?
                    defender->effects->effect_parameter : *context->magic_effect_parameter;
        if (parameter < 2) cg_battle_effects_consume(defender->effects);
        else if (context->magic_effect_parameter != NULL) *context->magic_effect_parameter = parameter - 1;
        else defender->effects->effect_parameter = parameter - 1;
        *flags = INT32_C(0x40000);
    }
    else {
        result = guard_active(defender);
        if (defender->action == 44 && result) *flags = INT32_C(0x800);
        else if (defender->action == 43 && result) {
            if (!context->guard_rate(context->context, defender->number, &reduction) ||
                !integer((double)reduction * -0.01 * amount + amount, &amount)) return -1;
            *flags = INT32_C(0x400);
            if (mode != 2 && amount < 1) amount = 1;
        }
        proposed = signed_value((uint32_t)defender->hp - (uint32_t)amount);
        if (mode == 2) {
            if (attacker->number != defender->number) {
                parameter = signed_value((uint32_t)attacker->hp + (uint32_t)(amount / 2));
                attacker->hp = parameter < attacker->maximum_hp ? parameter : attacker->maximum_hp;
            }
            else if (proposed >= 0) proposed = signed_value((uint32_t)proposed + (uint32_t)(amount / 2));
        }
    }
    *damage = amount;
    return finish(victim, proposed, damage, context);
}

int cg_battle_hit_character_read(cg_character_pool *pool, int number, int ranged, uint32_t weapon_flags,
                                    cg_battle_effects *effects, cg_battle_hit_actor *out)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_hit_actor pending = {0};

    if (pool == NULL || out == NULL || number < 0) return 0;
    pending.number = number;
    pending.ranged = ranged;
    pending.weapon_flags = weapon_flags;
    pending.effects = effects;
    owner = cg_character_pool_get(pool, number);
    if (owner != NULL) {
        if (owner->state.integers[0] != 1 || !owner->status_valid) return 0;
        pending.kind = 1;
        pending.action = owner->work_6a4;
        pending.type_state = owner->work_7f4;
        pending.hp = owner->state.integers[9];
        pending.maximum_hp = owner->status.values[0];
        pending.damage_count = owner->state.integers[35];
        pending.overkill = owner->work_760;
        pending.flags = owner->work_6bc;
    }
    else {
        pet = cg_character_pool_pet_by_number(pool, number);
        if (pet == NULL || pet->pet.fields[0] != 3 || !pet->status_valid) return 0;
        pending.kind = 3;
        pending.action = pet->work_6a4;
        pending.type_state = pet->work_7f4;
        pending.hp = pet->pet.fields[9];
        pending.maximum_hp = pet->status.values[0];
        pending.damage_count = pet->pet.fields[35];
        pending.overkill = pet->work_760;
        pending.flags = pet->work_6bc;
    }
    *out = pending;
    return 1;
}

void cg_battle_hit_character_synchronize(void *context, cg_battle_hit_actor *actor)
{
    cg_character_pool *pool = context;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;

    if (pool == NULL || actor == NULL) return;
    owner = cg_character_pool_get(pool, actor->number);
    if (owner != NULL) {
        if (owner->state.integers[0] == 1) owner->state.integers[9] = actor->hp;
        return;
    }
    pet = cg_character_pool_pet_by_number(pool, actor->number);
    if (pet == NULL || pet->pet.fields[0] != 3) return;
    pet->pet.fields[9] = actor->hp;
    owner = pet->work_858 == 0 ? NULL : cg_character_pool_get(pool, pet->work_85c);
    if (owner != NULL && owner->status_valid) {
        cg_character_pet_split_riding_resource(pet, &owner->state, &owner->status, 0);
    }
}

int cg_battle_hit_character_write(cg_character_pool *pool, const cg_battle_hit_actor *actor)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_hit_actor pending;

    if (pool == NULL || actor == NULL || actor->number < 0) return 0;
    owner = cg_character_pool_get(pool, actor->number);
    if (owner != NULL) {
        if (actor->kind != 1 || owner->state.integers[0] != 1) return 0;
        owner->state.integers[35] = actor->damage_count;
        owner->work_760 = actor->overkill;
    }
    else {
        pet = cg_character_pool_pet_by_number(pool, actor->number);
        if (pet == NULL || actor->kind != 3 || pet->pet.fields[0] != 3) return 0;
        pet->pet.fields[35] = actor->damage_count;
        pet->work_760 = actor->overkill;
    }
    pending = *actor;
    cg_battle_hit_character_synchronize(pool, &pending);
    return 1;
}

int cg_battle_hit_dummy_doll(void *context, int defender, int32_t damage, int type)
{
    cg_battle_dummy_context *access = context;
    cg_character_runtime *owner;
    cg_character_inventory_entry *item;
    cg_battle_effects effects;
    cg_battle_effects *active = NULL;
    uint32_t effect;
    int slot;

    if (access == NULL || access->characters == NULL || access->roster == NULL || access->access == NULL ||
        access->maximum_items < 0) return -1;
    owner = cg_character_pool_get(access->characters, defender);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    if ((size_t)access->maximum_items > owner->inventory_count) return -1;
    if (owner->work_820 != NULL && owner->work_69c >= 0 && owner->work_6a0 >= 0 && owner->work_6a0 < 2) {
        for (slot = 0; slot < 11; ++slot) {
            if (owner->work_820 != &access->roster->entries[owner->work_6a0][slot]) continue;
            cg_battle_entry_effects(owner->work_820, &effects);
            active = &effects;
            break;
        }
        if (active == NULL) owner->work_820 = NULL;
    }
    effect = type == 1 ? cg_battle_effects_physics(active, owner->work_7f4) :
                            cg_battle_effects_magic(active, owner->work_7f4);
    if (effect != 0 || damage < 0 || damage < owner->state.integers[9]) return 0;
    for (slot = 8; slot < access->maximum_items; ++slot) {
        item = cg_character_pool_inventory_item(access->characters, defender, 0, slot);
        if (item == NULL || item->item.fields[63] == 0 || item->item.fields[45] != 15 ||
            item->item.fields[46] != type) continue;
        return cg_character_pool_consume_field_item(access->characters, defender, slot, access->current_time,
                                                    access->consumption) ? 1 : -1;
    }
    return 0;
}
