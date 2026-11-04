#include "battle_magic.h"
#include "battle_strike.h"
#include "localized_messages.h"

#include <limits.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

static int32_t integer(double value)
{
    return value >= INT32_MIN && value < 2147483648.0 ? (int32_t)value : INT32_MIN;
}

int cg_battle_magic_start(int position, const cg_battle_magic_start_context *context,
                            cg_battle_magic_start_result *result)
{
    cg_battle_actor_state actor;
    cg_battle_character_view view;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_character_pool *pool;
    const char *name;
    char copied[33];
    int32_t cost;
    int number;
    int count;
    int i;

    if (context == NULL || context->battle == NULL || context->targets == NULL || context->skills == NULL ||
        context->skills->actors == NULL || context->targets->actors != context->skills->actors ||
        context->targets->characters == NULL || context->targets->roster != &context->battle->roster ||
        context->targets->characters->characters != context->skills->actors->characters ||
        context->output == NULL || result == NULL) return -1;
    result->caster = -1;
    result->target_count = 0;
    for (i = 0; i < 21; ++i) result->positions[i] = -1;
    number = cg_battle_roster_character(context->targets->roster, position, context->targets->characters);
    if (cg_battle_character_read(context->targets->characters, number, &view) != 1) return 0;
    if (cg_battle_actor_read(context->skills->actors, number, &actor) != 1 ||
        !cg_battle_skill_fp_cost(number, context->skills, &cost)) return -1;
    result->caster = number;
    if (cg_battle_output_append(context->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|",
            (unsigned)actor.tech[0], (unsigned)cost, (unsigned)context->animation, (unsigned)position) < 0) return -1;
    if ((context->battle->magic_flags & UINT32_C(0x10)) != 0 && context->battle->magic_duration > 0) {
        pool = context->skills->actors->characters;
        owner = cg_character_pool_get(pool, number);
        pet = cg_character_pool_pet_by_number(pool, number);
        name = context->caster_name;
        if (owner != NULL && view.kind == 1) name = owner->state.name;
        else if (pet != NULL && view.kind == 3) name = pet->pet.strings[0];
        if (name == NULL) return -1;
        if ((owner != NULL && view.kind == 1) || (pet != NULL && view.kind == 3)) {
            memcpy(copied, name, 32);
            copied[32] = '\0';
            name = copied;
        }
        if (cg_battle_output_append(context->output, "FF|") < 0 ||
            cg_battle_output_append(context->output, "CHT|14|%X|3|0|", 4u) < 0 ||
            cg_battle_output_append(context->output, context->blocked_format == NULL ?
                cg_localized_message_get(NULL, 740) : context->blocked_format, name) < 0) return -1;
        return 0;
    }
    count = cg_battle_target_magic(context->targets, position, actor.target[0], result->positions);
    if (count < 0) return -1;
    for (i = 0; i < count; ++i) {
        number = cg_battle_roster_character(context->targets->roster, result->positions[i],
                                            context->targets->characters);
        if (cg_battle_character_read(context->targets->characters, number, &view) == 1) ++result->target_count;
    }
    owner = cg_character_pool_get(context->skills->actors->characters, result->caster);
    if (result->target_count > 0 && owner != NULL && owner->state.integers[0] == 1 &&
        owner->state.integers[52] == 70 &&
        cg_battle_skill_magic_fame(context->battle, position, result->positions[0],
                                    context->targets->characters, context->fame) != 1) return -1;
    return result->target_count > 0;
}

int cg_battle_magic_finish(const cg_battle_magic_start_result *started,
                            const cg_battle_magic_start_context *context,
                            const cg_battle_skill_experience_context *experience)
{
    cg_battle_character_view view;
    int status = 1;

    if (started == NULL || context == NULL || context->battle == NULL || context->skills == NULL ||
        context->skills->actors == NULL || context->targets == NULL || context->targets->characters == NULL ||
        context->targets->actors != context->skills->actors ||
        context->targets->characters->characters != context->skills->actors->characters ||
        context->output == NULL || started->target_count < 0 || started->target_count > 20) return -1;
    if (started->target_count == 0) return 0;
    if (cg_battle_character_read(context->targets->characters, started->caster, &view) == 1 &&
        view.kind != 2 && view.kind != 70)
        status = cg_battle_skill_use(context->battle, started->caster, context->skills, experience);
    if (cg_battle_output_append(context->output, "FF|") < 0) return -1;
    return status < 0 ? -1 : 1;
}

int cg_battle_magic_character_read(cg_character_pool *pool, int number,
                                    const cg_battle_magic_parameters *parameters,
                                    const cg_battle_effects *effects, cg_battle_magic_actor *out)
{
    cg_character_runtime *owner;
    const cg_character_pet_slot *pet;
    cg_battle_magic_actor pending = {0};
    cg_character_runtime *rider;
    const int32_t *values;
    const int32_t *elements;
    int32_t power_bonus;
    int32_t defense_bonus;

    if (pool == NULL || number < 0 || parameters == NULL || out == NULL) return 0;
    owner = cg_character_pool_get(pool, number);
    if (owner != NULL && owner->state.integers[0] == 1 && owner->status_valid) {
        pending.kind = 1;
        pending.tribe = owner->state.integers[17];
        pending.effective_tribe = owner->details.fields[10];
        pending.action = owner->work_6a4;
        pending.default_pet = owner->state.integers[64];
        pending.critical = owner->details.fields[0];
        pending.critical_bonus = owner->work_724;
        pending.luck = owner->status.luck;
        pending.magic_bonus = owner->details.extra[0];
        pending.magic_resistance = owner->details.extra[1];
        pending.treatment = owner->work_7fc;
        pending.elements.type_state = owner->work_7f4;
        pending.elements.treated_element = owner->work_800;
        values = owner->status.values;
        elements = owner->status.elements;
        power_bonus = owner->work_718;
        defense_bonus = owner->work_710;
    }
    else {
        pet = cg_character_pool_pet_by_number(pool, number);
        if (pet == NULL || pet->pet.fields[0] != 3 || !pet->status_valid) return 0;
        pending.kind = 3;
        pending.tribe = pending.effective_tribe = pet->pet.fields[17];
        pending.action = pet->work_6a4;
        pending.default_pet = pet->pet.fields[64];
        pending.critical = pet->status.combat[0];
        pending.critical_bonus = pet->work_724;
        pending.luck = pet->status.luck;
        pending.treatment = pet->work_7fc;
        pending.elements.type_state = pet->work_7f4;
        pending.elements.treated_element = pet->work_800;
        values = pet->status.values;
        elements = pet->status.elements;
        power_bonus = pet->work_718;
        defense_bonus = pet->work_710;
        rider = pet->work_858 == 0 ? NULL : cg_character_pool_get(pool, pet->work_85c);
        if (rider != NULL && rider->state.integers[0] == 1) {
            pending.riding = 1;
            pending.rider_magic_bonus = rider->details.extra[0];
        }
    }
    pending.number = number;
    pending.effects = effects;
    pending.elements.reverse = effects == NULL ? 0 : effects->reverse_count;
    pending.elements.treatment = pending.treatment;
    pending.elements.treatment_rate = 100;
    memcpy(pending.elements.values, elements, sizeof(pending.elements.values));
    pending.spirit = values[5];
    pending.power = cg_battle_magic_power(parameters, values[5], power_bonus, effects);
    pending.defense = cg_battle_magic_defense(values[3], defense_bonus, effects);
    *out = pending;
    return 1;
}

int cg_battle_magic_weapon_read(int number, const cg_battle_ai_context *context,
                                cg_battle_magic_weapon *weapon)
{
    cg_battle_ai_actor actor;
    cg_battle_magic_weapon pending = {0};
    int type;
    uint32_t flags;

    if (context == NULL || context->type_mask == NULL || weapon == NULL ||
        cg_battle_ai_read_actor(number, context, &actor) != 1) return 0;
    pending.type = actor.weapon_type;
    pending.type_flags = actor.weapon_flags;
    pending.animation = weapon->animation;
    type = pending.type;
    flags = pending.type_flags;
    if (type == 4 || (flags & UINT32_C(0x10)) != 0) {
        type = 4;
        pending.animation = 3;
        flags = context->type_mask(context->context, type);
        if ((flags & UINT32_C(0x40)) != 0) {
            type = 6;
            pending.animation = 2;
        }
    }
    else if (type == 6 || (flags & UINT32_C(0x40)) != 0) {
        type = 6;
        pending.animation = 2;
    }
    else if (type == 5) {
        pending.weapon_class = 5;
        pending.class_flags = flags;
        pending.animation = 1;
        *weapon = pending;
        return 1;
    }
    flags = context->type_mask(context->context, type);
    if ((flags & UINT32_C(0x20)) != 0) {
        type = 5;
        pending.animation = 1;
        flags = context->type_mask(context->context, type);
    }
    pending.weapon_class = type;
    pending.class_flags = flags;
    *weapon = pending;
    return 1;
}

int32_t cg_battle_magic_critical_rate(const cg_battle_magic_actor *actor, int weapon_type,
                                        uint32_t weapon_type_flags, int weapon_class,
                                        uint32_t weapon_class_flags)
{
    cg_battle_strike_actor attacker = {0};

    if (actor == NULL) return 0;
    attacker.damage.kind = actor->kind;
    attacker.damage.weapon_type = weapon_type;
    attacker.weapon_type_flags = weapon_type_flags;
    attacker.weapon_class = weapon_class;
    attacker.weapon_class_flags = weapon_class_flags;
    attacker.critical = actor->critical;
    attacker.critical_bonus = actor->critical_bonus;
    attacker.luck = actor->luck;
    return cg_battle_strike_critical_rate(&attacker);
}

int cg_battle_magic_defaults(int32_t tech_level, int32_t maximum_level, cg_battle_magic_parameters *out)
{
    int32_t level;

    if (out == NULL) return 0;
    out->power = 90;
    out->spirit = 120;
    out->spirit_rate = 7;
    level = signed_value((uint32_t)tech_level - 1u) % 30;
    if (level >= 0) {
        if (level > maximum_level) level = maximum_level;
        out->power = signed_value((uint32_t)level * 70u + 90u);
        out->spirit = signed_value((uint32_t)level * 20u + 120u);
    }
    return 1;
}

int cg_battle_magic_parameters_read(int number, int32_t maximum_level,
                                    const cg_battle_skill_context *context, cg_battle_magic_parameters *out)
{
    const char *keys[3] = {"AR:", "MND:", "MR:"};
    cg_battle_actor_state state;
    cg_battle_magic_parameters pending;
    cg_character_runtime *owner;
    cg_character_skill_option_context options = {0};
    const cg_tech_record *tech = NULL;
    const char *marker;
    int32_t *values[3];
    int32_t parsed;
    int selected;
    int index;
    int i;

    if (context == NULL || out == NULL || context->actors == NULL || context->techs == NULL ||
        (context->techs->count != 0 && context->techs->entries == NULL) ||
        cg_battle_actor_read(context->actors, number, &state) != 1) return 0;
    index = cg_tech_find_index(context->techs, state.tech[0]);
    if (index >= 0) {
        tech = context->techs->entries + index;
        if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return 0;
    }
    if (!cg_battle_magic_defaults(tech == NULL ? 0 : tech->fields[3], maximum_level, &pending)) return 0;
    owner = cg_character_pool_get(context->actors->characters, number);
    if (owner != NULL && owner->state.integers[0] == 1) {
        if (owner->active_suit_count > 16) return 0;
        options.suits = context->suits;
        options.active = owner->active_suits;
        options.count = owner->active_suit_count;
        options.random = context->random;
        options.context = context->random_context;
    }
    else owner = NULL;
    values[0] = &pending.power;
    values[1] = &pending.spirit;
    values[2] = &pending.spirit_rate;
    for (i = 0; i < 3; ++i) {
        marker = tech == NULL ? NULL : strstr((const char *)tech->text[2], keys[i]);
        if (marker != NULL && sscanf(marker + strlen(keys[i]), "%d", &parsed) == 1) *values[i] = parsed;
        if (owner != NULL && tech != NULL) {
            if (!cg_character_skill_option_value(&owner->state, tech, keys[i], *values[i], &options,
                                                    values[i], &selected)) return 0;
            if (selected >= 0) owner->work_a94 = selected;
        }
    }
    *out = pending;
    return 1;
}

int32_t cg_battle_magic_power(const cg_battle_magic_parameters *parameters, int32_t spirit,
                                int32_t bonus, const cg_battle_effects *effects)
{
    int32_t power;
    int32_t change;
    volatile float rate;
    volatile float value;

    if (parameters == NULL) return 0;
    power = parameters->power;
    if (spirit < parameters->spirit) {
        change = signed_value(((uint32_t)parameters->spirit - (uint32_t)spirit) *
                                (uint32_t)parameters->spirit_rate);
        power = signed_value((uint32_t)power - (uint32_t)(change / 4));
    }
    else if (spirit > parameters->spirit) {
        change = signed_value(((uint32_t)spirit - (uint32_t)parameters->spirit) *
                                (uint32_t)parameters->spirit_rate);
        power = signed_value((uint32_t)power + (uint32_t)(change / 8));
    }
    if (effects != NULL && effects->work_e0[1] != 0) {
        rate = (float)effects->work_e0[1] / 100.0f;
        value = rate * (float)power;
        value = value + (float)power;
        power = integer(value);
    }
    power = signed_value((uint32_t)power + (uint32_t)bonus);
    return power < 1 ? 1 : power;
}

int32_t cg_battle_magic_defense(int32_t defense, int32_t bonus, const cg_battle_effects *effects)
{
    volatile float rate;
    volatile float value;

    if (effects != NULL && effects->work_e0[0] != 0) {
        rate = (float)effects->work_e0[0] / 100.0f;
        value = rate * (float)defense;
        value = value + (float)defense;
        defense = integer(value);
    }
    defense = signed_value((uint32_t)defense + (uint32_t)bonus);
    return defense < 1 ? 1 : defense;
}

int cg_battle_magic_attack_defaults(cg_battle_magic_attack_rates *rates, cg_battle_magic_context *calculation,
                                      cg_battle_damage_context *relation)
{
    if (rates == NULL || calculation == NULL || relation == NULL || relation == &calculation->damage) return 0;
    rates->player_spirit_base = 123;
    rates->player_spirit_step = 20;
    rates->other_spirit_base = 123;
    rates->other_spirit_step = 20;
    rates->bonus_base = 10;
    rates->bonus_step = 30;
    rates->player_spirit_limit = 0.8f;
    rates->player_bonus_limit = 0.4f;
    rates->other_spirit_limit = 0.8f;
    rates->riding_bonus_limit = 0.2f;
    calculation->critical_enabled = 0;
    calculation->critical_rate_scale = 100;
    calculation->critical_damage_rate = 1.25f;
    calculation->damage.element_limit = 0;
    calculation->damage.element_rate = 35;
    relation->element_limit = 0;
    relation->element_rate = 30;
    return 1;
}

float cg_battle_magic_attack_spirit_rate(int kind, int32_t attacker_spirit, int32_t defender_spirit)
{
    volatile float ratio;
    int32_t percent;

    if (attacker_spirit < 1) attacker_spirit = 1;
    if (defender_spirit < 1) defender_spirit = 1;
    ratio = (float)attacker_spirit / (float)defender_spirit;
    ratio = ratio * 100.0f;
    percent = integer(ratio);
    if (kind == 1) {
        if (percent >= 120) return 1.1f;
        if (percent >= 114) return 1.0f;
        if (percent >= 106) return 0.9f;
        if (percent >= 98) return 0.7f;
        if (percent >= 90) return 0.6f;
        if (percent >= 80) return 0.4f;
        if (percent >= 70) return 0.3f;
        return 0.1f;
    }
    if (percent >= 114) return 1.1f;
    if (percent >= 106) return 1.05f;
    if (percent >= 98) return 0.95f;
    if (percent >= 90) return 0.9f;
    if (percent >= 80) return 0.7f;
    if (percent >= 70) return 0.6f;
    return 0.4f;
}

int cg_battle_magic_attack_elements(int32_t effect, const int32_t own[4], int reverse, float out[4])
{
    int first = reverse > 0 ? 2 : 0;
    int i;

    if (out == NULL || (effect == 31 && own == NULL)) return 0;
    for (i = 0; i < 4; ++i) out[i] = 0.0f;
    if (effect == 31) {
        for (i = 0; i < 4; ++i) out[i] = (float)own[(first + i) & 3];
    } else {
        switch (effect) {
        case 19: case 23: case 27: out[0] = 100.0f; break;
        case 20: case 24: case 28: out[1] = 100.0f; break;
        case 21: case 25: case 29: out[2] = 100.0f; break;
        case 22: case 26: case 30: out[3] = 100.0f; break;
        default: break;
        }
    }
    return 1;
}

int cg_battle_magic_attack_elements_read(int character, const int32_t own[4], int reverse,
                                            const cg_battle_skill_context *skills, float out[4])
{
    static const char *keys[4] = {"M1:", "M2:", "M3:", "M4:"};
    cg_battle_actor_state state;
    const cg_tech_record *tech = NULL;
    int32_t effect = -1;
    int32_t value;
    int index;
    int i;

    if (skills == NULL || skills->actors == NULL || skills->techs == NULL || out == NULL ||
        (skills->techs->count != 0 && skills->techs->entries == NULL) ||
        cg_battle_actor_read(skills->actors, character, &state) != 1) return 0;
    index = cg_tech_find_index(skills->techs, state.tech[0]);
    if (index >= 0) {
        tech = skills->techs->entries + index;
        effect = tech->fields[2];
    }
    if (!cg_battle_magic_attack_elements(effect, own, reverse, out)) return 0;
    if (effect == 31) return 1;
    for (i = 0; i < 4; ++i) {
        if (!cg_battle_skill_option(character, keys[i], -1, skills, &value)) return 0;
        if (value >= 0) out[i] = (float)value;
    }
    return 1;
}

int cg_battle_magic_attack_prepare_elements(const cg_battle_magic_actor *attacker,
                                              const cg_battle_magic_actor *defender,
                                              const cg_battle_skill_context *skills,
                                              const cg_battle_damage_context *context,
                                              float source[4], float target[4])
{
    cg_battle_elements treated;
    volatile float value;
    float rate;
    int start;
    int previous;
    int i;

    if (attacker == NULL || defender == NULL || context == NULL || source == NULL || target == NULL ||
        !cg_battle_magic_attack_elements_read(attacker->number, attacker->elements.values,
                                                attacker->elements.reverse, skills, source)) return 0;
    if (attacker->elements.type_state != 0) {
        if (!cg_battle_damage_elements(&attacker->elements, context, &treated)) return 0;
        rate = treated.treatment_rate > 0 ? (float)treated.treatment_rate : 100.0f;
        i = treated.treated_element;
        if (i < 0 || i >= 4) return 0;
        previous = (i + 3) & 3;
        value = rate * source[i];
        value = value / 100.0f;
        source[i] = value;
        value = 100.0f * source[previous];
        value = value / rate;
        source[previous] = value;
    }
    start = defender->elements.reverse > 0 ? 2 : 0;
    for (i = 0; i < 4; ++i) target[i] = (float)defender->elements.values[(start + i) & 3];
    if (defender->elements.type_state != 0) {
        if (!cg_battle_damage_elements(&defender->elements, context, &treated)) return 0;
        i = treated.treated_element;
        if (i >= 0 && i < 4) {
            value = (float)treated.treatment_rate * target[i];
            value = value / 100.0f;
            target[i] = value;
        }
    }
    for (i = 0; i < 4; ++i) {
        if (target[i] < 0.0f) target[i] = 0.0f;
    }
    return 1;
}

int cg_battle_magic_attack_relation(const cg_battle_elements *attacker, const cg_battle_elements *defender,
                                      const cg_battle_damage_context *context, int32_t *out)
{
    cg_battle_elements treated;
    const cg_battle_elements *actors[2] = {attacker, defender};
    volatile float elements[2][4];
    volatile float totals[2];
    volatile float positive[4];
    volatile float negative[4];
    volatile float factor;
    volatile float pair;
    volatile double value;
    int start;
    int side;
    int i;

    if (attacker == NULL || defender == NULL || context == NULL || out == NULL) return 0;
    for (side = 0; side < 2; ++side) {
        if (!cg_battle_damage_elements(actors[side], context, &treated)) return 0;
        start = treated.reverse > 0 ? 2 : 0;
        for (i = 0; i < 4; ++i) elements[side][i] = (float)treated.values[(start + i) & 3];
        if (treated.type_state != 0 && treated.treated_element >= 0 && treated.treated_element < 4) {
            i = treated.treated_element;
            elements[side][i] = (float)treated.treatment_rate * elements[side][i];
            elements[side][i] = elements[side][i] / 100.0f;
        }
        for (i = 0; i < 4; ++i) {
            if (elements[side][i] < 0.0f) elements[side][i] = 0.0f;
        }
        totals[side] = elements[side][0] + elements[side][1];
        totals[side] = totals[side] + elements[side][2];
        totals[side] = totals[side] + elements[side][3];
    }
    if (context->element_limit > 40) {
        for (side = 1; side >= 0; --side) {
            if ((float)context->element_limit >= totals[side]) continue;
            factor = (float)context->element_limit / totals[side];
            for (i = 0; i < 4; ++i) elements[side][i] = elements[side][i] * factor;
            totals[side] = elements[side][0] + elements[side][1];
            totals[side] = totals[side] + elements[side][2];
            totals[side] = totals[side] + elements[side][3];
        }
    }
    factor = (float)((double)(float)context->element_rate * 0.01);
    for (i = 0; i < 4; ++i) {
        positive[i] = (float)((double)elements[1][i] * (double)factor);
        negative[i] = (float)((double)elements[1][i] * -(double)factor);
    }
    pair = positive[1] + negative[3];
    value = (double)elements[0][0] * 0.01 * (double)pair;
    pair = positive[2] + negative[0];
    value = value + (double)elements[0][1] * 0.01 * (double)pair;
    pair = -negative[3] + -positive[1];
    value = value + (double)pair * ((double)elements[0][2] * 0.01);
    pair = -negative[0] + -positive[2];
    value = value + (double)pair * ((double)elements[0][3] * 0.01);
    value = value + (double)totals[0] * 0.01 * (double)(float)context->element_rate;
    value = value - (double)totals[1] * 0.01 * (double)(float)context->element_rate;
    *out = integer(value);
    return 1;
}

int cg_battle_magic_attack_element_damage(int32_t base, int32_t relation_rate, int32_t tribe_rate,
                                            int attacker_kind, int defender_kind,
                                            const float attacker[4], const float defender[4],
                                            const cg_battle_damage_context *context, int32_t *out)
{
    volatile float a[4];
    volatile float d[4];
    volatile float a_total;
    volatile float d_total;
    volatile float factor;
    volatile float difference;
    volatile float random_rate;
    volatile float damage;
    volatile double scaled[4];
    volatile double value;
    int32_t element;
    int32_t product;
    int32_t rate;
    int draw;
    int i;

    if (attacker == NULL || defender == NULL || context == NULL || context->random == NULL || out == NULL) return 0;
    for (i = 0; i < 4; ++i) {
        a[i] = attacker[i];
        d[i] = defender[i] < 0.0f ? 0.0f : defender[i];
    }
    a_total = a[0] + a[1];
    a_total = a_total + a[2];
    a_total = a_total + a[3];
    d_total = d[0] + d[1];
    d_total = d_total + d[2];
    d_total = d_total + d[3];
    if (context->element_limit > 40) {
        if ((float)context->element_limit < d_total) {
            factor = (float)context->element_limit / d_total;
            for (i = 0; i < 4; ++i) d[i] = d[i] * factor;
            d_total = d[0] + d[1];
            d_total = d_total + d[2];
            d_total = d_total + d[3];
        }
        if ((float)context->element_limit < a_total) {
            factor = (float)context->element_limit / a_total;
            for (i = 0; i < 4; ++i) a[i] = a[i] * factor;
            a_total = a[0] + a[1];
            a_total = a_total + a[2];
            a_total = a_total + a[3];
        }
    }
    for (i = 0; i < 4; ++i) {
        scaled[i] = (double)d[i] * 0.01;
        scaled[i] = scaled[i] * (double)context->element_rate;
    }
    difference = (float)(scaled[1] - scaled[3]);
    value = (double)a[0] * 0.01 * (double)difference;
    difference = (float)(scaled[2] - scaled[0]);
    value = value + (double)a[1] * 0.01 * (double)difference;
    difference = (float)(scaled[3] - scaled[1]);
    value = value + (double)a[2] * 0.01 * (double)difference;
    difference = (float)(scaled[0] - scaled[2]);
    value = value + (double)a[3] * 0.01 * (double)difference;
    value = value + (double)a_total * 0.01 * (double)context->element_rate;
    value = value - (double)d_total * 0.01 * (double)context->element_rate;
    element = integer(value + 0.5);
    rate = signed_value((uint32_t)element + (uint32_t)tribe_rate + 100u);
    product = signed_value(((uint32_t)relation_rate + 100u) * (uint32_t)base);
    draw = context->random(context->random_context, 95, 105);
    if (draw < 95 || draw > 105) return 0;
    random_rate = (float)draw / 100.0f;
    value = (double)product * 0.01;
    value = value * ((double)(float)rate * 0.01);
    value = value * (double)random_rate;
    damage = (float)value;
    if (attacker_kind == 1 && defender_kind == 2) damage = (float)((double)damage * 1.2);
    *out = integer(damage);
    return 1;
}

int cg_battle_magic_attack_field_damage(const cg_battle_elements *defender, const cg_battle_runtime *battle,
                                          int32_t damage, const cg_battle_damage_context *context, float *out)
{
    cg_battle_elements elements;
    int32_t adjusted;

    if (defender == NULL || battle == NULL || context == NULL || out == NULL ||
        !cg_battle_damage_elements(defender, context, &elements) ||
        !cg_battle_field_damage(&elements, signed_value(battle->magic_flags),
                                battle->work_3c, damage, &adjusted)) return 0;
    *out = (float)adjusted;
    return 1;
}

int cg_battle_magic_attack_resistance(int attacker_kind, int target_kind, int32_t tech, int32_t grade,
                                        int32_t resistance, const cg_rss_table *table,
                                        cg_enemy_ai_random random, void *random_context,
                                        float *damage, int32_t *rate)
{
    const cg_rss_record *record;
    int32_t level;
    int32_t cumulative = 0;
    int32_t next;
    int band;
    int id;
    int draw;
    int i;
    volatile float reduction;
    volatile float after;

    if (damage == NULL || rate == NULL ||
        (table != NULL && table->count != 0 && table->entries == NULL)) return 0;
    *rate = 0;
    if (target_kind != 1 || resistance < 1 || resistance > 999999 || table == NULL) return 1;
    if (attacker_kind == 1) level = signed_value((uint32_t)grade - 1u);
    else {
        if (tech == -1) return 1;
        level = tech % 10;
    }
    if ((uint32_t)level >= 10u) return 1;
    band = resistance <= 304 ? (resistance - 1) / 16 : 19;
    id = 19 + band - 2 * level;
    if (id > 20) id = 20;
    record = cg_rss_find(table, id);
    if (record == NULL) return 1;
    draw = 1;
    if (record->fields[31] != 1) {
        int low = record->fields[31] < 1 ? record->fields[31] : 1;
        int high = record->fields[31] > 1 ? record->fields[31] : 1;

        if (random == NULL) return 0;
        draw = random(random_context, low, high);
        if (draw < low || draw > high) return 0;
    }
    for (i = 0; i < 15; ++i) {
        if (record->fields[16 + i] == 0) continue;
        next = signed_value((uint32_t)cumulative + (uint32_t)record->fields[16 + i]);
        if (cumulative < draw && draw <= next) {
            *rate = record->fields[1 + i];
            break;
        }
        cumulative = next;
    }
    if (*rate > 0) {
        reduction = (float)((double)(float)*rate * 0.01 * (double)*damage);
        after = *damage - reduction;
        *damage = after;
    }
    return 1;
}

static float attack_rate_round(float value, float limit)
{
    volatile float rounded = (float)((double)value + 0.005);

    rounded = rounded * 100.0f;
    rounded = (float)integer(rounded);
    rounded = rounded / 100.0f;
    if (limit < rounded) rounded = limit;
    return rounded < 0.0f ? 0.0f : rounded;
}

int cg_battle_magic_attack_amount(int kind, int32_t spirit, int32_t target_spirit,
                                    int32_t tech, int32_t grade, int32_t bonus, int riding,
                                    int32_t rider_bonus, int32_t base,
                                    const cg_battle_magic_attack_rates *rates, int32_t *amount)
{
    int32_t level;
    int32_t denominator;
    int32_t threshold;
    volatile float value;
    volatile float spirit_rate;
    volatile float bonus_rate = 0.0f;
    float ratio;

    if (rates == NULL || amount == NULL) return 0;
    ratio = cg_battle_magic_attack_spirit_rate(kind, spirit, target_spirit);
    if (spirit < 1) spirit = 1;
    if (kind == 1) {
        level = signed_value((uint32_t)grade - 1u);
        if (level < 0) level = 0;
        denominator = signed_value((uint32_t)rates->player_spirit_step * (uint32_t)level +
                                    (uint32_t)rates->player_spirit_base);
    } else {
        level = tech % 10;
        if (level < 0) level = 0;
        denominator = signed_value((uint32_t)rates->other_spirit_step * (uint32_t)level +
                                    (uint32_t)rates->other_spirit_base);
    }
    value = (float)spirit / (float)denominator;
    value = value * (kind == 1 ? rates->player_spirit_limit : rates->other_spirit_limit);
    spirit_rate = attack_rate_round(value, kind == 1 ? rates->player_spirit_limit : rates->other_spirit_limit);
    if (kind == 1 || (kind == 3 && riding)) {
        threshold = signed_value((uint32_t)rates->bonus_step * (uint32_t)level + (uint32_t)rates->bonus_base);
        value = (float)signed_value((uint32_t)(kind == 1 ? bonus : rider_bonus) - (uint32_t)threshold);
        value = value / (float)signed_value((uint32_t)level + 1u);
        value = value / 10.0f;
        if (kind != 1) value = value * 0.5f;
        bonus_rate = attack_rate_round(value, kind == 1 ? rates->player_bonus_limit : rates->riding_bonus_limit);
    }
    value = bonus_rate + spirit_rate;
    value = value * ratio;
    value = value * 100.0f;
    value = value / 100.0f;
    value = (float)base * value;
    *amount = integer(value);
    return 1;
}

int cg_battle_magic_base(const cg_battle_magic_actor *attacker, const cg_battle_magic_actor *defender,
                            int32_t tribe_rate, const cg_battle_damage_context *context, int32_t *out)
{
    int32_t element;
    int32_t denominator;
    int32_t damage;
    cg_battle_elements attacker_elements;
    cg_battle_elements defender_elements;
    int draw;
    volatile double multiplier;
    volatile double value;
    volatile float scaled;

    if (attacker == NULL || defender == NULL || context == NULL || out == NULL ||
        attacker->power < 1 || defender->defense < 1) return 0;
    if (!cg_battle_damage_elements(&attacker->elements, context, &attacker_elements) ||
        !cg_battle_damage_elements(&defender->elements, context, &defender_elements) ||
        !cg_battle_element_rate(&attacker_elements, &defender_elements,
                                context->element_rate, context->element_limit, &element)) return 0;
    multiplier = (double)element + 100.0;
    multiplier = multiplier + (double)tribe_rate;
    value = multiplier * (double)attacker->power;
    value = value * (double)attacker->power;
    value = value / 100.0;
    denominator = signed_value((uint32_t)attacker->power / 3u + (uint32_t)defender->defense);
    value = value / (double)denominator;
    if (defender->effects != NULL && defender->effects->work_114 > 0) {
        if (context->random == NULL) return 0;
        draw = context->random(context->random_context, 30, 50);
        if (draw < 30 || draw > 50) return 0;
        value = (double)draw * value;
        value = value / 100.0;
    }
    damage = integer(value);
    if ((attacker->kind == 1 && defender->kind == 2 && attacker->tribe != 9) ||
        (attacker->kind == 3 && defender->kind == 2 && defender->tribe != 9)) {
        scaled = (float)damage * 0.01f;
        scaled = scaled * 120.0f;
        damage = integer(scaled);
    }
    else if (attacker->kind == 2 && attacker->tribe != 9) {
        scaled = (float)damage * 0.01f;
        scaled = scaled * 80.0f;
        damage = integer(scaled);
    }
    if (!cg_battle_damage_elements(&defender->elements, context, &defender_elements)) return 0;
    return cg_battle_field_damage(&defender_elements, context->field_element, context->field_rate, damage, out);
}

static int treatment(const cg_battle_magic_actor *actor, int field, const cg_battle_magic_context *context,
                        int32_t *rate)
{
    int32_t spread;
    int32_t product;
    int low;
    int high;
    int draw;

    if (actor->elements.type_state == 0) return 1;
    *rate = 100;
    if (actor->treatment < 1 || (size_t)actor->treatment > context->treatment_count) return 1;
    if (context->treatments == NULL) return 0;
    spread = context->treatments[actor->treatment - 1][field + 1];
    low = signed_value(100u - (uint32_t)spread);
    high = signed_value(100u + (uint32_t)spread);
    draw = low;
    if (low != high) {
        if (low > high) {
            draw = high;
            high = low;
            low = draw;
        }
        if (context->damage.random == NULL) return 0;
        draw = context->damage.random(context->damage.random_context, low, high);
        if (draw < low || draw > high) return 0;
    }
    product = signed_value((uint32_t)context->treatments[actor->treatment - 1][field] * (uint32_t)draw);
    *rate = product < 50 ? 1 : (int32_t)(((uint32_t)product + 50u) / 100u);
    return 1;
}

int cg_battle_magic_attack_finish_damage(const cg_battle_magic_actor *attacker,
                                            const cg_battle_magic_actor *defender, float damage,
                                            float scale, int32_t critical_rate,
                                            cg_battle_magic_context *context, cg_battle_magic_result *out)
{
    int32_t value;
    int32_t product;
    int draw;
    int critical = 0;
    volatile float adjusted = damage;
    volatile float factor;

    if (attacker == NULL || defender == NULL || context == NULL || out == NULL) return 0;
    if (defender->action == 44) {
        if (!cg_battle_guard_damage(defender->kind, defender->default_pet, integer(adjusted),
                                    context->damage.random, context->damage.random_context, &value)) return 0;
        adjusted = (float)value;
    }
    if (defender->effects != NULL && defender->effects->work_114 > 0) {
        if (context->damage.random == NULL) return 0;
        draw = context->damage.random(context->damage.random_context, 30, 50);
        if (draw < 30 || draw > 50) return 0;
        factor = (float)((double)draw * 0.01);
        adjusted = adjusted * factor;
    }
    adjusted = adjusted * scale;
    value = adjusted > 0.0f ? integer(adjusted) : 1;
    if (context->critical_enabled) {
        if (context->damage.random == NULL) return 0;
        if (context->critical_rate_scale != 100) {
            if (context->critical_rate_scale == 50)
                critical_rate = critical_rate / 2 - (critical_rate < 0 && critical_rate % 2 != 0);
            else critical_rate = signed_value((uint32_t)context->critical_rate_scale *
                                                (uint32_t)critical_rate) / 100;
        }
        draw = context->damage.random(context->damage.random_context, 0, 9999);
        if (draw < 0 || draw > 9999) return 0;
        if (critical_rate > draw) {
            critical = 1;
            adjusted = (float)value * context->critical_damage_rate;
            value = integer(adjusted);
        }
    }
    if (!treatment(attacker, 4, context, &context->attacker_rate) ||
        !treatment(defender, 6, context, &context->defender_rate)) return 0;
    product = signed_value((uint32_t)value * (uint32_t)context->attacker_rate);
    product = signed_value((uint32_t)product * (uint32_t)context->defender_rate);
    out->damage = product / 10000;
    out->critical = critical;
    return 1;
}

int cg_battle_magic_attack_target_damage(const cg_battle_magic_actor *attacker,
                                            const cg_battle_magic_actor *defender, int32_t tech, int32_t grade,
                                            int32_t resistance, int32_t damage, const cg_battle_runtime *battle,
                                            const cg_rss_table *rss, float scale, int32_t critical_rate,
                                            cg_battle_magic_context *context, cg_battle_magic_result *out)
{
    float adjusted;
    int32_t rate;

    if (attacker == NULL || defender == NULL || context == NULL || out == NULL) return 0;
    if (!cg_battle_magic_attack_field_damage(&defender->elements, battle, damage, &context->damage, &adjusted) ||
        !cg_battle_magic_attack_resistance(attacker->kind, defender->kind, tech, grade, resistance, rss,
                                            context->damage.random, context->damage.random_context,
                                            &adjusted, &rate)) return 0;
    return cg_battle_magic_attack_finish_damage(attacker, defender, adjusted, scale, critical_rate, context, out);
}

int cg_battle_magic_attack_calculate(const cg_battle_magic_actor *attacker,
                                        const cg_battle_magic_actor *defender, int32_t base,
                                        const cg_battle_magic_attack_calculation_context *context,
                                        cg_battle_magic_result *out)
{
    float source[4];
    float target[4];
    int32_t damage;
    int32_t relation_rate;

    if (attacker == NULL || defender == NULL || context == NULL || context->calculation == NULL ||
        context->battle == NULL || out == NULL) return 0;
    if (!cg_battle_magic_attack_amount(attacker->kind, attacker->spirit, defender->spirit,
                                        context->tech, context->grade, attacker->magic_bonus, attacker->riding,
                                        attacker->rider_magic_bonus, base, context->rates, &base) ||
        !cg_battle_magic_attack_prepare_elements(attacker, defender, context->skills,
                                                &context->calculation->damage, source, target) ||
        !cg_battle_magic_attack_relation(&attacker->elements, &defender->elements, context->relation,
                                            &relation_rate) ||
        !cg_battle_magic_attack_element_damage(base, relation_rate, context->tribe_rate,
                                                attacker->kind, defender->kind, source, target,
                                                &context->calculation->damage, &damage)) return 0;
    return cg_battle_magic_attack_target_damage(attacker, defender, context->tech, context->grade,
                                                defender->magic_resistance, damage, context->battle, context->rss,
                                                context->scale, context->critical_rate, context->calculation, out);
}

int cg_battle_magic_damage(const cg_battle_magic_actor *attacker, const cg_battle_magic_actor *defender,
                            int target_count, int32_t tribe_rate, int32_t critical_rate,
                            cg_battle_magic_context *context, cg_battle_magic_result *out)
{
    int32_t damage;
    int32_t factor;
    int draw;
    volatile double value;
    volatile float scaled;

    if (context == NULL || out == NULL || target_count < 1 || target_count > 20 ||
        !cg_battle_magic_base(attacker, defender, tribe_rate, &context->damage, &damage)) return 0;
    if ((defender->action == 1 || defender->action == 44) &&
        !cg_battle_guard_damage(defender->kind, defender->default_pet, damage,
                                context->damage.random, context->damage.random_context, &damage)) return 0;
    factor = 100 - target_count * 10;
    value = (double)factor * (double)damage;
    value = value / 100.0;
    damage = integer(value);
    if (!treatment(attacker, 4, context, &context->attacker_rate) ||
        !treatment(defender, 6, context, &context->defender_rate)) return 0;
    value = (double)damage * (double)context->attacker_rate;
    value = value * (double)context->defender_rate;
    value = value / 10000.0;
    damage = integer(value);
    out->critical = 0;
    if (context->critical_enabled) {
        if (context->damage.random == NULL) return 0;
        if (context->critical_rate_scale != 10000) {
            if (context->critical_rate_scale == 50)
                critical_rate = critical_rate / 2 - (critical_rate < 0 && critical_rate % 2 != 0);
            else critical_rate = signed_value((uint32_t)context->critical_rate_scale *
                                                (uint32_t)critical_rate) / 100;
        }
        draw = context->damage.random(context->damage.random_context, 0, 99);
        if (draw < 0 || draw > 99) return 0;
        if (critical_rate > draw) {
            out->critical = 1;
            scaled = (float)damage * context->critical_damage_rate;
            damage = integer(scaled);
        }
    }
    out->damage = damage < 1 ? 1 : damage;
    return 1;
}

int cg_battle_magic_record_reflection(cg_battle_magic_reflections *reflections, int position,
                                        int32_t damage, uint32_t flags)
{
    cg_battle_magic_reflection *entry;

    if (reflections == NULL || reflections->count >= 20 ||
        (flags != UINT32_C(0x2000) && flags != UINT32_C(0x10000))) return 0;
    entry = reflections->entries + reflections->count;
    entry->position = position;
    entry->damage = damage;
    entry->flags = flags;
    reflections->total = signed_value((uint32_t)reflections->total + (uint32_t)damage);
    ++reflections->count;
    return 1;
}

int cg_battle_magic_finish_reflections(cg_battle_magic_reflections *reflections, cg_battle_hit_actor *caster,
                                        const cg_battle_hit_context *context, int32_t *flags)
{
    if (reflections == NULL || reflections->count > 20 || caster == NULL || context == NULL || flags == NULL)
        return -1;
    if (reflections->count == 0) return 0;
    *flags = -1;
    return cg_battle_hit_magic(caster, caster, &reflections->total, flags, context);
}

int cg_battle_magic_output_reflections(const cg_battle_magic_reflections *reflections,
                                        uint32_t outcome_flags, uint32_t last_durability_flags,
                                        cg_battle_output *output)
{
    const cg_battle_magic_reflection *entry;
    uint32_t flags;
    size_t i;
    int status;
    int emitted = 0;

    if (reflections == NULL || reflections->count > 20 || output == NULL) return -1;
    for (i = 0; i < reflections->count; ++i) {
        entry = &reflections->entries[i];
        flags = entry->flags | outcome_flags;
        if (i + 1 == reflections->count) flags |= last_durability_flags;
        status = cg_battle_output_append(output, "%X|f%X|d%X|", (unsigned)entry->position,
                                            (unsigned)flags, (unsigned)entry->damage);
        if (status < 0) return -1;
        emitted += status;
    }
    return emitted;
}

int cg_battle_magic_attack_hit(cg_battle_hit_actor *caster, cg_battle_hit_actor *target,
                                const cg_battle_magic_result *calculated, int32_t equipment_rate,
                                const cg_battle_hit_context *context, cg_battle_magic_hit_result *out)
{
    cg_battle_magic_hit_result pending = {0};
    cg_battle_hit_actor *victim;
    uint32_t effect;
    uint32_t magnitude;
    int32_t flags = 0;

    if (caster == NULL || target == NULL || calculated == NULL || out == NULL ||
        (caster->action != 46 && caster->action != 47 && caster->action != 9)) return 0;
    pending.damage = calculated->damage;
    pending.death_mode = -1;
    pending.hit_result = cg_battle_hit_magic_drain(caster, target, &pending.damage, &flags,
                                                    caster->action == 47 ? 2 : 0, context);
    if (pending.hit_result < 0) return 0;
    effect = (uint32_t)flags;
    pending.flags = calculated->critical ? 3u : 1u;
    if (equipment_rate > 0) pending.flags |= UINT32_C(0x40000000);
    else if (equipment_rate < 0) pending.flags |= UINT32_C(0x80000000);
    pending.flags |= effect;
    victim = effect == UINT32_C(0x10000) ? caster : target;
    if (effect == UINT32_C(0x10000000) || effect == UINT32_C(0x20000000)) pending.damage = 0;
    else {
        magnitude = pending.damage < 0 ? 0u - (uint32_t)pending.damage : (uint32_t)pending.damage;
        pending.damage = signed_value(magnitude);
    }
    if (effect != UINT32_C(0x10000) && effect != UINT32_C(0x20000) && effect != UINT32_C(0x40000) &&
        effect != UINT32_C(0x10000000) && effect != UINT32_C(0x20000000) &&
        victim->effects != NULL && victim->effects->work_110 > 0) {
        victim->effects->work_110 = 0;
        pending.flags |= UINT32_C(0x100000);
    }
    if (victim->hp < 1)
        pending.death_mode = effect == UINT32_C(0x10000) || pending.hit_result == 0 ? 0 : 1;
    *out = pending;
    return 1;
}

int cg_battle_magic_attack_apply(cg_battle_hit_actor *caster, cg_battle_hit_actor *target, int position,
                                    const cg_battle_magic_result *calculated, int32_t equipment_rate,
                                    int combined_reflections, cg_battle_magic_reflections *reflections,
                                    const cg_battle_hit_context *context, cg_battle_magic_hit_result *out)
{
    cg_battle_magic_hit_result pending = {0};
    int32_t flags = 0;

    if (caster == NULL || target == NULL || calculated == NULL || out == NULL ||
        (caster->action != 46 && caster->action != 47 && caster->action != 9) ||
        (combined_reflections != 0 && combined_reflections != 1)) return 0;
    if (!combined_reflections || cg_battle_effects_magic(target->effects, target->type_state) != UINT32_C(0x10000))
        return cg_battle_magic_attack_hit(caster, target, calculated, equipment_rate, context, out);
    if (reflections == NULL || reflections->count >= 20) return 0;
    pending.damage = calculated->damage;
    pending.death_mode = -1;
    pending.hit_result = cg_battle_hit_magic_drain(caster, target, &pending.damage, &flags, 1, context);
    if (pending.hit_result < 0 ||
        !cg_battle_magic_record_reflection(reflections, position, pending.damage, UINT32_C(0x10000))) return 0;
    pending.flags = (uint32_t)flags;
    pending.deferred = 1;
    *out = pending;
    return 1;
}

int cg_battle_magic_attack_finish_reflections(const cg_battle_magic_reflections *reflections,
                                                cg_battle_hit_actor *caster, const cg_battle_hit_context *context,
                                                cg_battle_magic_hit_result *out)
{
    cg_battle_magic_hit_result pending = {0};
    int32_t proposed;
    int32_t excess = 0;
    int32_t accumulated;
    int dummy;
    double threshold;

    if (reflections == NULL || reflections->count > 20 || caster == NULL || context == NULL ||
        context->dummy_doll == NULL || out == NULL) return -1;
    if (reflections->count == 0) return 0;
    pending.damage = reflections->total < 0 ? 1 : reflections->total;
    pending.death_mode = -1;
    pending.flags = UINT32_C(0x10001);
    if (caster->type_state == 2) pending.damage = 0;
    dummy = context->dummy_doll(context->context, caster->number, pending.damage, 2);
    if (dummy < 0) return -1;
    if (dummy == 1 && caster->effects != NULL)
        caster->effects->magic_nullify = signed_value((uint32_t)caster->effects->magic_nullify + 1u);
    proposed = signed_value((uint32_t)caster->hp - (uint32_t)pending.damage);
    if (proposed < 0) {
        excess = signed_value((uint32_t)pending.damage - (uint32_t)caster->hp);
        proposed = 0;
        if (caster->kind == 70) {
            proposed = 1;
            pending.damage = signed_value((uint32_t)pending.damage - 1u);
        }
    } else if (caster->kind == 70 && proposed == 0) {
        proposed = 1;
        pending.damage = signed_value((uint32_t)pending.damage - 1u);
    }
    caster->hp = proposed < caster->maximum_hp ? proposed : caster->maximum_hp;
    if (context->synchronize != NULL) context->synchronize(context->context, caster);
    caster->damage_count = signed_value((uint32_t)caster->damage_count + 1u);
    threshold = (double)caster->maximum_hp * 1.2 + 20.0;
    if (threshold <= (double)pending.damage) {
        caster->overkill = 0;
        pending.hit_result = 2;
    } else if (excess > 0) {
        accumulated = signed_value((uint32_t)caster->overkill + (uint32_t)excess);
        caster->overkill = accumulated;
        if (threshold <= (double)accumulated) {
            caster->overkill = 0;
            pending.hit_result = 1;
        }
    }
    if (caster->hp < 1) pending.death_mode = pending.hit_result == 0 ? 0 : 1;
    *out = pending;
    return 1;
}

int cg_battle_magic_attack_reflection_recipient(cg_battle_magic_reflections *reflections,
                                                  uint32_t (*random)(void *context), void *context)
{
    uint64_t product;
    uint32_t low;
    uint32_t count;
    uint32_t threshold;
    size_t selected = 0;
    int position;

    if (reflections == NULL || reflections->count == 0 || reflections->count > 20 || random == NULL) return -1;
    do {
        low = random(context) * 21u;
    } while (low < 4u);
    count = (uint32_t)reflections->count;
    if (count != 1) {
        threshold = (0u - count) % count;
        do {
            product = (uint64_t)random(context) * count;
        } while ((uint32_t)product < threshold);
        selected = (size_t)(product >> 32);
    }
    position = reflections->entries[selected].position;
    if ((uint32_t)position < 20u) {
        reflections->entries[selected].position = reflections->entries[0].position;
        reflections->entries[0].position = position;
    }
    return 1;
}

int cg_battle_magic_attack_output_reflections(const cg_battle_magic_reflections *reflections,
                                                uint32_t outcome_flags, uint32_t last_durability_flags,
                                                cg_battle_output *output)
{
    const cg_battle_magic_reflection *entry;
    uint32_t flags;
    size_t i;
    int status;
    int emitted = 0;

    if (reflections == NULL || reflections->count > 20 || output == NULL) return -1;
    for (i = 0; i < reflections->count; ++i) {
        entry = &reflections->entries[i];
        flags = outcome_flags;
        if (i + 1 == reflections->count) flags += last_durability_flags;
        status = cg_battle_output_append(output, "%X|f%X|d%X|", (unsigned)entry->position,
                                            (unsigned)flags, (unsigned)entry->damage);
        if (status < 0) return -1;
        emitted += status;
    }
    return emitted;
}

int cg_battle_magic_hit(cg_battle_hit_actor *caster, cg_battle_hit_actor *target, int position,
                            const cg_battle_magic_result *calculated, int32_t equipment_rate,
                            cg_battle_magic_reflections *reflections, const cg_battle_hit_context *context,
                            cg_battle_magic_hit_result *out)
{
    cg_battle_magic_hit_result pending = {0};
    int32_t flags = 0;
    uint32_t effect;
    uint32_t display;

    if (caster == NULL || target == NULL || calculated == NULL || reflections == NULL || out == NULL) return 0;
    pending.damage = calculated->damage;
    pending.death_mode = -1;
    pending.hit_result = cg_battle_hit_magic(caster, target, &pending.damage, &flags, context);
    if (pending.hit_result < 0) return 0;
    effect = (uint32_t)flags;
    display = calculated->critical ? 3u : 1u;
    if (equipment_rate > 0) display |= UINT32_C(0x40000000);
    else if (equipment_rate < 0) display |= UINT32_C(0x80000000);
    pending.flags = display | effect;
    if (effect == UINT32_C(0x10000000) || effect == UINT32_C(0x20000000)) {
        pending.damage = 0;
    }
    else if (effect == UINT32_C(0x2000) || effect == UINT32_C(0x10000)) {
        if (!cg_battle_magic_record_reflection(reflections, position, pending.damage, effect)) return 0;
        pending.deferred = 1;
    }
    else if (effect != UINT32_C(0x4000) && effect != UINT32_C(0x20000) &&
             effect != UINT32_C(0x8000) && effect != UINT32_C(0x40000)) {
        if (flags == -1) pending.flags = display;
        if (target->effects != NULL && target->effects->work_110 > 0) {
            target->effects->work_110 = 0;
            pending.flags |= UINT32_C(0x100000);
        }
        if (target->hp < 1) pending.death_mode = pending.hit_result == 0 ? 0 : 1;
    }
    *out = pending;
    return 1;
}
