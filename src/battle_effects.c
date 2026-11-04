#include "battle_effects.h"

#include <limits.h>
#include <string.h>

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

int cg_battle_status_resistance(int32_t chance, int32_t duration, int32_t stat_resistance,
                                int32_t skill_resistance, int32_t duration_percent,
                                uint32_t flags, cg_battle_status_resistance_result *result)
{
    uint32_t product;
    int32_t adjusted;

    if (result == NULL) return -1;
    result->chance = 0;
    result->duration = duration;
    if ((flags & UINT32_C(1)) == 0) {
        adjusted = signed_value((uint32_t)stat_resistance * (uint32_t)chance) / 100;
        chance = signed_value((uint32_t)chance - (uint32_t)adjusted);
    }
    if ((flags & UINT32_C(2)) == 0 && skill_resistance != 0) {
        if ((flags & UINT32_C(4)) == 0)
            chance = signed_value((uint32_t)chance - (uint32_t)skill_resistance);
        else if (chance > 0 && skill_resistance < 100) {
            product = (100u - (uint32_t)skill_resistance) * (uint32_t)chance;
            chance = signed_value(product) > 199 ? (int32_t)(product / 100u) : 1;
        }
        else chance = 0;
    }
    if (chance < 0) chance = 0;
    if (duration < 1) return 0;
    if ((flags & UINT32_C(2)) == 0 && duration_percent != 0) {
        if (duration_percent < -99) return 0;
        product = ((uint32_t)duration_percent + 100u) * (uint32_t)duration;
        result->duration = signed_value(product) > 199 ? (int32_t)(product / 100u) : 1;
    }
    result->chance = signed_value((uint32_t)chance * 100u);
    return 1;
}

int32_t cg_battle_status_panic_chance(int32_t chance, int32_t stat_resistance,
                                    int32_t skill_resistance, uint32_t flags)
{
    double reduction;
    int32_t adjusted;

    if ((flags & UINT32_C(1)) == 0) {
        reduction = (double)stat_resistance * 0.01 * (double)chance;
        adjusted = reduction >= INT32_MIN && reduction < 2147483648.0 ? (int32_t)reduction : INT32_MIN;
        chance = signed_value((uint32_t)chance - (uint32_t)adjusted);
    }
    if ((flags & UINT32_C(2)) != 0) skill_resistance = 0;
    if ((flags & UINT32_C(4)) == 0)
        chance = signed_value((uint32_t)chance - (uint32_t)skill_resistance * 100u);
    else {
        if (skill_resistance >= 100 || chance <= 0) return 0;
        if (skill_resistance != 0) {
            adjusted = signed_value((100u - (uint32_t)skill_resistance) * (uint32_t)chance);
            chance = adjusted < 200 ? 1 : adjusted / 100;
        }
    }
    return chance < 0 ? 0 : chance;
}

int32_t cg_battle_status_panic_duration(int32_t duration, int32_t duration_percent)
{
    int32_t product;

    if (duration_percent == 0) return duration;
    if (duration_percent < -99 || duration < 1) return 0;
    product = signed_value(((uint32_t)duration_percent + 100u) * (uint32_t)duration);
    return product < 200 ? 1 : product / 100;
}

void cg_battle_effects_clear(cg_battle_effects *effects, uint32_t *flags)
{
    if (flags != NULL) *flags &= ~UINT32_C(4);
    if (effects == NULL) return;
    memset(effects->work_e0, 0, sizeof(effects->work_e0));
    effects->physics_absorb = 0;
    effects->physics_reflect = 0;
    effects->physics_nullify = 0;
    effects->magic_absorb = 0;
    effects->magic_reflect = 0;
    effects->magic_nullify = 0;
    effects->work_10c = 0;
    effects->work_110 = 0;
    effects->work_114 = 0;
    effects->work_118 = 0;
    effects->work_11c = 0;
    effects->work_120 = 0;
    effects->recovery_count = 0;
    effects->reverse_count = 0;
}

int cg_battle_effects_cure(cg_battle_effects *effects, int type_state, int succeeded, uint32_t *flags)
{
    int32_t *values[6];
    int changed = 0;
    int i;

    if (flags == NULL || (succeeded != 0 && succeeded != 1)) return -1;
    *flags = 0;
    if (type_state == 2) {
        *flags = UINT32_C(0x10000000);
        return 0;
    }
    if (!succeeded || effects == NULL) return 0;
    values[0] = &effects->work_10c;
    values[1] = &effects->work_110;
    values[2] = &effects->work_114;
    values[3] = &effects->work_118;
    values[4] = &effects->work_11c;
    values[5] = &effects->work_120;
    for (i = 0; i < 6; ++i) {
        if (*values[i] < 1) continue;
        *values[i] = 0;
        changed = 1;
    }
    if (changed) *flags = UINT32_C(0x80000);
    return changed;
}

int cg_battle_effects_random_status(cg_battle_effects *effects, int effect, int32_t duration,
                                      int (*random)(void *context, int minimum, int maximum),
                                      void *context, uint32_t *flags)
{
    int32_t *values[6];
    int draw;
    int i;

    if (flags == NULL || effect < 0 || effect > 4) return -1;
    *flags = 0;
    if (effects == NULL) return 0;
    values[0] = &effects->work_10c;
    values[1] = &effects->work_110;
    values[2] = &effects->work_114;
    values[3] = &effects->work_118;
    values[4] = &effects->work_11c;
    values[5] = &effects->work_120;
    for (i = 0; i < 6; ++i) if (*values[i] > 0) return 0;
    if (random == NULL) return -1;
    draw = random(context, 0, 99);
    if (draw < 0 || draw > 99) return -1;
    *values[effect] = duration;
    *flags = UINT32_C(0x80000);
    return 1;
}

int cg_battle_effects_reverse(cg_battle_effects *effects, int32_t duration, uint32_t *flags)
{
    int enabled;

    if (flags == NULL) return -1;
    *flags ^= UINT32_C(4);
    enabled = (*flags & UINT32_C(4)) != 0;
    if (effects != NULL) effects->reverse_count = enabled ? duration : 0;
    return enabled;
}

int cg_battle_effects_can_act(const cg_battle_effects *effects)
{
    return effects == NULL || (effects->work_110 < 1 && effects->work_114 < 1);
}

uint32_t cg_battle_effects_physics(const cg_battle_effects *effects, int type_state)
{
    if (type_state == 2) return UINT32_C(0x10000000);
    if (effects == NULL) return 0;
    if (effects->physics_reflect > 0) return UINT32_C(0x2000);
    if (effects->physics_absorb > 0) return UINT32_C(0x4000);
    return effects->physics_nullify > 0 ? UINT32_C(0x8000) : 0;
}

uint32_t cg_battle_effects_magic(const cg_battle_effects *effects, int type_state)
{
    if (type_state == 2) return UINT32_C(0x10000000);
    if (effects == NULL) return 0;
    if (effects->magic_reflect > 0) return UINT32_C(0x10000);
    if (effects->magic_absorb > 0) return UINT32_C(0x20000);
    return effects->magic_nullify > 0 ? UINT32_C(0x40000) : 0;
}

int cg_battle_effects_apply(cg_battle_effects *effects, int type_state, int action,
                            int32_t duration, int32_t parameter, int tech_id,
                            uint32_t *result_flags)
{
    if (effects == NULL || result_flags == NULL || action < 51 || action > 57) return -1;
    if (type_state == 2) {
        *result_flags = UINT32_C(0x10000000);
        return 0;
    }
    if (action == 57) {
        *result_flags = effects->recovery_count < 1 ? UINT32_C(0x80000) : 0;
        if (*result_flags == 0) return 0;
        effects->recovery_parameter = signed_value((uint32_t)(tech_id % 10) * 10000u + (uint32_t)duration);
        effects->recovery_count = parameter;
        return 1;
    }
    *result_flags = 0;
    if (effects->physics_absorb > 0 || effects->physics_reflect > 0 ||
        effects->physics_nullify > 0 || effects->magic_absorb > 0 ||
        effects->magic_reflect > 0 || effects->magic_nullify > 0) return 0;
    switch (action) {
    case 51: effects->physics_reflect = duration; break;
    case 52: effects->physics_absorb = duration; break;
    case 53: effects->physics_nullify = duration; break;
    case 54: effects->magic_absorb = duration; break;
    case 55: effects->magic_reflect = duration; break;
    case 56: effects->magic_nullify = duration; break;
    }
    effects->effect_parameter = parameter;
    return 1;
}

void cg_battle_effects_consume(cg_battle_effects *effects)
{
    if (effects == NULL) return;
    effects->effect_parameter = 0;
    effects->physics_absorb = 0;
    effects->physics_reflect = 0;
    effects->physics_nullify = 0;
    effects->magic_absorb = 0;
    effects->magic_reflect = 0;
    effects->magic_nullify = 0;
}

int cg_battle_effects_scene_flags(cg_battle_effects *effects, const cg_battle_scene_flags_state *state,
                                     uint32_t *actor_flags, uint32_t *flags)
{
    uint32_t pending;

    if (state == NULL || actor_flags == NULL || flags == NULL) return -1;
    if ((*actor_flags & UINT32_C(1)) != 0) return 0;
    pending = cg_battle_effects_status_flags(effects, state->kind, 0, state->data_flags,
        state->entry_marker, state->elements, state->work_8a8) & ~UINT32_C(0x800);
    if ((state->state == 1 || state->state == 5) && (state->side_flags & UINT32_C(1)) == 0)
        pending |= UINT32_C(1);
    if (state->kind == 1) {
        if (state->selected_pet < 0) pending |= UINT32_C(0x400);
        if (state->treatment_present) pending |= UINT32_C(0x10000000);
    }
    if (effects != NULL && effects->reverse_count > 0) {
        --effects->reverse_count;
        if (effects->reverse_count == 0) {
            *actor_flags &= ~UINT32_C(4);
            pending ^= UINT32_C(0xf000000);
        } else pending ^= UINT32_C(0xf000800);
    }
    *flags = pending;
    return 1;
}

uint32_t cg_battle_effects_status_flags(const cg_battle_effects *effects, int kind,
                                        int rider_present, uint32_t flags, int entry_marker,
                                        const int32_t elements[4], int work_8a8)
{
    static const uint32_t positive[4] = {0x4000, 0x10000, 0x40000, 0x100000};
    static const uint32_t negative[3] = {0x8000, 0x20000, 0x80000};
    uint32_t result = kind == 1 ? 4u : kind == 3 ? (rider_present ? 4u : 8u) : 0;
    int i;

    if ((flags & 1u) != 0) result |= 2u;
    else if (effects != NULL) {
        if (effects->work_10c > 0) result |= UINT32_C(0x10);
        else if (effects->work_110 > 0) result |= UINT32_C(0x20);
        else if (effects->work_114 > 0) result |= UINT32_C(0x40);
        else if (effects->work_118 > 0) result |= UINT32_C(0x80);
        else if (effects->work_11c != 0) result |= UINT32_C(0x100);
        else if (effects->work_120 != 0) result |= UINT32_C(0x200);
    }
    if (effects != NULL) {
        for (i = 0; i < 4; ++i) {
            if (effects->work_e0[i] > 0) result |= positive[i];
            else if (i < 3 && effects->work_e0[i] < 0) result |= negative[i];
        }
        if (effects->reverse_count > 0) result |= UINT32_C(0x800);
    }
    if (entry_marker > 0) result |= UINT32_C(0x1000);
    if (elements != NULL) {
        for (i = 0; i < 4; ++i) {
            if (elements[i] != 0) result |= UINT32_C(0x1000000) << i;
        }
    }
    if (kind == 1 && work_8a8 > 0) result |= UINT32_C(0x2000);
    return result;
}
