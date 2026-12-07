#include "battle_damage.h"

#include <limits.h>
#include <stddef.h>

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

int32_t cg_battle_tribe_rate(int32_t attacker, int32_t defender,
                            const cg_battle_tribe_relation *extended, size_t count)
{
    static const int32_t rates[12][12] = {
        {0, 0, -20, 0, 10, 0, 20, 0, -15, -20, -20, -20},
        {0, 0, 0, 20, 0, 0, 10, -15, -20, -20, -20, -20},
        {20, 0, 0, -15, 0, -20, 0, 0, 10, -20, -20, -20},
        {0, -20, 10, 0, 20, 0, -15, 0, 0, -20, -20, -20},
        {-15, 0, 0, -20, 0, 10, 0, 20, 0, -20, -20, -20},
        {0, 0, 20, 0, -15, 0, -20, 10, 0, -20, -20, -20},
        {-20, -15, 0, 10, 0, 20, 0, 0, 0, -20, -20, -20},
        {0, 10, 0, 0, -20, -15, 0, 0, 20, -20, -20, -20},
        {10, 20, -15, 0, 0, 0, 0, -20, 0, -20, -20, -20},
        {10, 10, 10, 10, 10, 10, 10, 10, 10, 0, -15, 5},
        {10, 10, 10, 10, 10, 10, 10, 10, 10, 5, 0, -15},
        {10, 10, 10, 10, 10, 10, 10, 10, 10, -15, 5, 0}
    };
    uint16_t pair;
    size_t i;

    if ((uint32_t)attacker < 12u && (uint32_t)defender < 12u) return rates[attacker][defender];
    pair = (uint16_t)((((uint32_t)attacker & 255u) << 8) | ((uint32_t)defender & 255u));
    if (extended != NULL) {
        for (i = 0; i < count; ++i) {
            if (extended[i].pair == pair) return extended[i].rate;
        }
    }
    return 0;
}

static int integer(double value, int32_t *out)
{
    *out = value >= INT32_MIN && value < 2147483648.0 ? (int32_t)value : INT32_MIN;
    return 1;
}

int cg_battle_element_treatments_from_rebirth(const cg_battle_rebirth_table *table,
    int32_t (*rows)[20], size_t capacity, cg_battle_element_treatments *out)
{
    size_t level;
    size_t field;

    if (table == NULL || out == NULL || table->level_count > capacity ||
        table->level_count > sizeof(table->entries) / sizeof(table->entries[0]) ||
        (table->level_count != 0 && rows == NULL)) return 0;
    for (level = 0; level < table->level_count; ++level) {
        for (field = 0; field < 20; ++field) rows[level][field] = table->entries[level].fields[field];
    }
    out->entries = (const int32_t (*)[20])rows;
    out->count = table->level_count;
    return 1;
}

int cg_battle_damage_treatment(const cg_battle_elements *source, int field,
                                const cg_battle_damage_context *context, int32_t *out)
{
    int32_t spread;
    int32_t product;
    int low;
    int high;
    int draw;

    if (source == NULL || context == NULL || out == NULL || field < 0 || field >= 20) return 0;
    *out = 100;
    if (source->type_state == 0 || source->treatment <= 0 || context->treatments == NULL ||
        (size_t)source->treatment > context->treatments->count) return 1;
    if (context->treatments->entries == NULL) return 0;
    field &= ~1;
    spread = context->treatments->entries[source->treatment - 1][field + 1];
    low = signed_value(100u - (uint32_t)spread);
    high = signed_value(100u + (uint32_t)spread);
    if (low > high) {
        draw = low;
        low = high;
        high = draw;
    }
    if (low == high) draw = low;
    else {
        if (context->random == NULL) return 0;
        draw = context->random(context->random_context, low, high);
        if (draw < low || draw > high) return 0;
    }
    product = signed_value((uint32_t)context->treatments->entries[source->treatment - 1][field] * (uint32_t)draw);
    *out = product < 50 ? 1 : (int32_t)(((uint32_t)product + 50u) / 100u);
    return 1;
}

int cg_battle_damage_elements(const cg_battle_elements *source, const cg_battle_damage_context *context,
                                cg_battle_elements *out)
{
    cg_battle_elements pending;

    if (source == NULL || context == NULL || out == NULL) return 0;
    pending = *source;
    if (context->treatments != NULL &&
        !cg_battle_damage_treatment(source, 18, context, &pending.treatment_rate)) return 0;
    *out = pending;
    return 1;
}

static void elements(const cg_battle_elements *source, float out[4])
{
    int start = source->reverse > 0 ? 2 : 0;
    int i;

    for (i = 0; i < 4; ++i) out[i] = (float)source->values[(start + i) & 3];
    if (source->type_state != 0 && source->treated_element >= 0 && source->treated_element < 4) {
        i = source->treated_element;
        out[i] = ((float)source->treatment_rate * out[i]) / 100.0f;
    }
    for (i = 0; i < 4; ++i) {
        if (out[i] < 0.0f) out[i] = 0.0f;
    }
}

int cg_battle_element_rate(const cg_battle_elements *attacker,
                            const cg_battle_elements *defender, int32_t rate, int32_t limit,
                            int32_t *out)
{
    float a[4];
    float d[4];
    float a_total;
    float d_total;
    float factor;
    float cross[4];
    double element_factor;
    double negative_wind;
    double negative_earth;
    int i;

    if (attacker == NULL || defender == NULL || out == NULL) return 0;
    elements(attacker, a);
    elements(defender, d);
    a_total = a[0] + a[1] + a[2] + a[3];
    d_total = d[0] + d[1] + d[2] + d[3];
    if (limit > 40) {
        if ((float)limit < d_total) {
            factor = (float)limit / d_total;
            for (i = 0; i < 4; ++i) d[i] *= factor;
            d_total = d[0] + d[1] + d[2] + d[3];
        }
        if ((float)limit < a_total) {
            factor = (float)limit / a_total;
            for (i = 0; i < 4; ++i) a[i] *= factor;
            a_total = a[0] + a[1] + a[2] + a[3];
        }
    }
    element_factor = (double)rate * 0.01;
    negative_wind = (double)d[3] * -element_factor;
    negative_earth = (double)d[0] * -element_factor;
    cross[0] = (float)((double)d[1] * element_factor) + (float)negative_wind;
    cross[1] = (float)((double)d[2] * element_factor) + (float)negative_earth;
    cross[2] = (float)-negative_wind + (float)-((double)d[1] * element_factor);
    cross[3] = (float)-negative_earth + (float)-((double)d[2] * element_factor);
    return integer(((double)a[0] * 0.01 * (double)cross[0] +
                    (double)a[1] * 0.01 * (double)cross[1] +
                    (double)cross[2] * ((double)a[2] * 0.01) +
                    (double)cross[3] * ((double)a[3] * 0.01) +
                    (double)a_total * 0.01 * (double)rate) - (double)d_total * 0.01 * (double)rate, out);
}

int cg_battle_field_damage(const cg_battle_elements *defender, int field_element,
                            int32_t field_rate, int32_t damage, int32_t *out)
{
    float values[4];
    double field[4] = {0.0, 0.0, 0.0, 0.0};

    if (defender == NULL || out == NULL) return 0;
    if (field_element < 1) {
        *out = damage;
        return 1;
    }
    elements(defender, values);
    switch (field_element) {
    case 1: field[0] = (double)field_rate * 0.01; break;
    case 2: field[1] = (double)field_rate * 0.01; break;
    case 4: field[2] = (double)field_rate * 0.01; break;
    case 8: field[3] = (double)field_rate * 0.01; break;
    }
    return integer((double)damage -
                    (values[0] * field[0] + values[1] * field[1] +
                     values[2] * field[2] + values[3] * field[3]) * ((double)damage * 0.01), out);
}

int cg_battle_guard_damage(int kind, int default_pet, int32_t damage,
                            cg_enemy_ai_random random, void *context, int32_t *out)
{
    int draw;

    if (random == NULL || out == NULL) return 0;
    draw = random(context, 1, 100);
    if (draw < 1 || draw > 100) return 0;
    if (kind == 1 && default_pet == -1) {
        if (draw < 6) *out = 1;
        else if (draw < 21) *out = damage / 5;
        else if (draw < 41) return integer((double)damage * 0.3, out);
        else if (draw < 71) return integer((double)damage * 0.4, out);
        else *out = damage / 2;
    }
    else {
        if (draw < 26) *out = 1;
        else if (draw < 51) *out = damage / 10;
        else if (draw < 71) *out = damage / 5;
        else if (draw < 86) return integer((double)damage * 0.3, out);
        else if (draw < 96) return integer((double)damage * 0.4, out);
        else *out = damage / 2;
    }
    return 1;
}

int cg_battle_physical_base(const cg_battle_damage_actor *attacker,
                            const cg_battle_damage_actor *defender, int critical,
                            int32_t tribe_rate, const cg_battle_damage_context *context,
                            int32_t *out)
{
    int32_t attack;
    int32_t defense;
    int32_t element;
    int32_t damage;
    int32_t field_damage;
    cg_battle_elements attacker_elements;
    cg_battle_elements defender_elements;
    int draw;
    float value = 1.0f;
    float a;
    float multiplier;

    if (attacker == NULL || defender == NULL || context == NULL || out == NULL ||
        context->random == NULL) return 0;
    attack = attacker->attack;
    defense = defender->defense;
    if (defender->effects != NULL && defender->effects->work_e0[0] != 0 &&
        !integer((double)defender->effects->work_e0[0] * 0.01 * defense + defense, &defense)) return 0;
    if (attacker->effects != NULL && attacker->effects->work_e0[1] != 0 &&
        !integer((double)attacker->effects->work_e0[1] * 0.01 * attack + attack, &attack)) return 0;
    attack = signed_value((uint32_t)attack + (uint32_t)attacker->attack_bonus);
    defense = signed_value((uint32_t)defense + (uint32_t)defender->defense_bonus);
    if (attack > context->stat_threshold &&
        !integer((float)signed_value((uint32_t)attack - (uint32_t)context->stat_threshold) * context->excess_stat_rate +
                    (float)context->stat_threshold, &attack)) return 0;
    if (critical && context->critical_mode == 3 &&
        !integer((double)defense * context->critical_defense_rate, &defense)) return 0;
    if (defense > context->stat_threshold &&
        !integer((float)signed_value((uint32_t)defense - (uint32_t)context->stat_threshold) * context->excess_stat_rate +
                    (float)context->stat_threshold, &defense)) return 0;
    if (attack < 0) {
        draw = context->random(context->random_context, 0, 1);
        if (draw < 0 || draw > 1) return 0;
        *out = draw;
        return 1;
    }
    if (!cg_battle_damage_elements(&attacker->elements, context, &attacker_elements) ||
        !cg_battle_damage_elements(&defender->elements, context, &defender_elements) ||
        !cg_battle_element_rate(&attacker_elements, &defender_elements,
            context->element_rate, context->element_limit, &element)) return 0;
    draw = context->random(context->random_context, 90, 110);
    if (draw < 90 || draw > 110) return 0;
    if (attack != 0) {
        a = (float)attack;
        multiplier = (float)element + 100.0f + (float)tribe_rate;
        if (defense < 0) value = ((float)signed_value(0u - (uint32_t)defense) + (a * a) / (a / 3.0f)) * multiplier *
                                    0.01f * ((float)draw / 100.0f);
        else value = ((a * a) / ((float)defense + a / 3.0f)) * multiplier *
                        0.01f * ((float)draw / 100.0f);
    }
    if (defender->effects != NULL && defender->effects->work_114 > 0) {
        draw = context->random(context->random_context, 30, 50);
        if (draw < 30 || draw > 50) return 0;
        multiplier = (float)((double)draw * 0.01);
        value = value * multiplier;
    }
    if (!integer(value, &damage)) return 0;
    value = (float)damage;
    if (attacker->kind == 1) {
        if (defender->kind == 2 && attacker->tribe != 9) {
            if (!integer(value * 0.01f * 120.0f, &damage)) return 0;
            value = (float)damage;
        }
        int32_t bonus = context->live_unarmed_bonus == NULL ? context->unarmed_bonus : *context->live_unarmed_bonus;
        if (bonus >= 0 &&
            (attacker->job == 140 || (attacker->weapon_type != -1 && !attacker->weapon_mask_80)) &&
            attacker->action != 18 && attacker->action != 4000) {
            if (!integer((double)bonus * damage * 0.01 + damage, &damage) ||
                !integer((double)damage * 100.0 * 0.01, &damage)) return 0;
            value = (float)damage;
        }
    }
    else if (attacker->kind == 3) {
        if (defender->kind == 2 && defender->tribe != 9) value = value * 0.01f * 120.0f;
    }
    else if (attacker->kind == 2 && attacker->tribe != 9) value = value * 0.01f * 80.0f;
    if (!integer(value, &damage) || !integer((float)damage, &damage)) return 0;
    if (!cg_battle_damage_elements(&defender->elements, context, &defender_elements) ||
        !cg_battle_field_damage(&defender_elements, context->field_element,
                                context->field_rate, damage, &field_damage)) return 0;
    return integer((float)field_damage, out);
}
