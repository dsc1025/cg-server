#include "battle_strike.h"

#include <limits.h>
#include <string.h>

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

static int32_t integer(double value)
{
    return value >= INT32_MIN && value < 2147483648.0 ? (int32_t)value : INT32_MIN;
}

int cg_battle_strike_counter_allowed(const cg_battle_strike_actor *actor,
                                        const cg_battle_strike_actor *target,
                                        int32_t hp, int32_t target_hp)
{
    int action;

    if (actor == NULL || target == NULL || hp < 1 || target_hp < 1) return 0;
    if ((uint32_t)actor->damage.weapon_type - 4u < 3u ||
        (actor->weapon_type_flags & UINT32_C(0x70)) != 0) return 0;
    if (((uint32_t)target->damage.weapon_type - 4u < 3u ||
         (target->weapon_type_flags & UINT32_C(0x70)) != 0) &&
        (target->damage.action != 64 || (target->weapon_flags & 1u) == 0)) return 0;
    action = actor->damage.action;
    if (action >= 0 && action < 10 && ((UINT32_C(0x2cf) >> action) & 1u) != 0) return 0;
    if ((action > 42 && action < 61) || action == 81 || action == 24 ||
        (actor->flags & UINT32_C(0x40)) != 0) return 0;
    return cg_battle_effects_can_act(actor->damage.effects);
}

int32_t cg_battle_strike_counter_rate(const cg_battle_strike_actor *actor,
                                        int32_t base, int32_t bonus, int watcher, int32_t tech_level)
{
    uint32_t value;
    int32_t addition;
    int32_t result;
    int axe;

    if (actor == NULL) return 0;
    if (actor->damage.kind != 1) {
        value = (uint32_t)bonus + (actor->damage.kind == 3 ? 4u : 1u) + (uint32_t)base;
        result = actor->damage.action == 42 ? 80 : signed_value(value);
        return result < 1 ? 1 : result;
    }
    axe = actor->damage.weapon_type == 2 || (actor->weapon_type_flags & UINT32_C(4)) != 0;
    value = (uint32_t)base + (uint32_t)actor->luck;
    if (axe) value += (uint32_t)bonus + (uint32_t)actor->luck * 3u;
    else if (actor->damage.action != 42) value += (uint32_t)bonus;
    else return 80;
    if (actor->damage.action == 42) value += 80u;
    else if (watcher != -1 && actor->damage.action == 2502) {
        addition = signed_value((uint32_t)tech_level + 9u);
        if (addition > 16) addition = 16;
        value += (uint32_t)addition;
    }
    return signed_value(value);
}

int cg_battle_strike_character_read(cg_character_pool *pool, int number, cg_battle_entry *entry,
                                    const cg_battle_effects *effects, const cg_tech_table *techs,
                                    cg_battle_strike_actor *out)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_strike_actor pending = {0};
    const int32_t *values;
    const int32_t *elements;
    const int32_t *details;
    int tech;

    if (pool == NULL || out == NULL || techs == NULL) return 0;
    pending.damage.weapon_type = out->damage.weapon_type;
    pending.weapon_type_flags = out->weapon_type_flags;
    pending.weapon_class = out->weapon_class;
    pending.weapon_class_flags = out->weapon_class_flags;
    owner = cg_character_pool_get(pool, number);
    if (owner != NULL && owner->state.integers[0] == 1 && owner->status_valid) {
        pending.damage.kind = 1;
        pending.damage.tribe = owner->state.integers[17];
        pending.damage.job = owner->state.integers[50];
        pending.damage.action = owner->work_6a4;
        pending.damage.attack_bonus = owner->work_70c;
        pending.damage.defense_bonus = owner->work_710;
        pending.damage.elements.type_state = owner->work_7f4;
        pending.damage.elements.treated_element = owner->work_800;
        pending.flags = owner->work_6bc;
        pending.default_pet = owner->state.integers[64];
        pending.treatment = owner->work_7fc;
        pending.level = owner->state.integers[8];
        pending.effective_tribe = owner->details.fields[10];
        pending.luck = owner->status.luck;
        pending.critical_bonus = owner->work_724;
        pending.accuracy_bonus = owner->work_728;
        pending.evasion_bonus = owner->work_72c;
        pending.last_target = owner->work_810;
        values = owner->status.values;
        elements = owner->status.elements;
        details = owner->details.fields;
        tech = owner->work_6ac;
    }
    else {
        pet = cg_character_pool_pet_by_number(pool, number);
        if (pet == NULL || pet->pet.fields[0] != 3 || !pet->status_valid) return 0;
        pending.damage.kind = 3;
        pending.damage.tribe = pending.effective_tribe = pet->pet.fields[17];
        pending.damage.job = pet->pet.fields[50];
        pending.damage.action = pet->work_6a4;
        pending.damage.attack_bonus = pet->work_70c;
        pending.damage.defense_bonus = pet->work_710;
        pending.damage.elements.type_state = pet->work_7f4;
        pending.damage.elements.treated_element = pet->work_800;
        pending.flags = pet->work_6bc;
        pending.default_pet = pet->pet.fields[64];
        pending.treatment = pet->work_7fc;
        pending.level = pet->pet.fields[8];
        pending.luck = pet->status.luck;
        pending.critical_bonus = pet->work_724;
        pending.accuracy_bonus = pet->work_728;
        pending.evasion_bonus = pet->work_72c;
        pending.last_target = pet->work_810;
        values = pet->status.values;
        elements = pet->status.elements;
        details = pet->status.combat;
        tech = pet->work_6ac;
    }
    pending.number = number;
    pending.entry = entry;
    pending.damage.effects = effects;
    pending.damage.elements.reverse = effects == NULL ? 0 : effects->reverse_count;
    pending.damage.elements.treatment = pending.treatment;
    pending.damage.elements.treatment_rate = 100;
    memcpy(pending.damage.elements.values, elements, sizeof(pending.damage.elements.values));
    pending.damage.weapon_mask_80 = (pending.weapon_type_flags & UINT32_C(0x80)) != 0;
    pending.damage.attack = values[2];
    pending.damage.defense = values[3];
    pending.agility = values[4];
    pending.critical = details[0];
    pending.accuracy = details[2];
    pending.evasion = details[3];
    pending.tech_valid = cg_tech_find_index(techs, tech) >= 0;
    if (!cg_battle_cover_equipment_flags(pool, number, &pending.weapon_flags)) return 0;
    *out = pending;
    return 1;
}

int cg_battle_strike_cover(void *context, cg_battle_strike_actor *attacker,
                            cg_battle_strike_actor *defender, int *position,
                            cg_battle_strike_actor **substitute)
{
    cg_battle_strike_cover_context *access = context;
    const cg_battle_cover_context *selection;
    int number;
    int selected;

    if (access == NULL || access->selection == NULL || access->actor == NULL || access->read == NULL ||
        attacker == NULL || defender == NULL || position == NULL || substitute == NULL) return 0;
    selection = access->selection;
    *substitute = NULL;
    selected = cg_battle_cover_select(selection, attacker->number, defender->number, *position, &number);
    if (selected == -2) return 0;
    *position = selected;
    if (selected == -1) return 1;
    number = cg_battle_roster_character(&selection->battle->roster, selected, selection->targets->characters);
    if (number < 0 || !access->read(access->context, number, access->actor)) return 0;
    *substitute = access->actor;
    return 1;
}

static int draw(const cg_battle_strike_context *context, int low, int high, int *value)
{
    *value = context->damage.random(context->damage.random_context, low, high);
    return *value >= (low < high ? low : high) && *value <= (low < high ? high : low);
}

int32_t cg_battle_strike_critical_rate(const cg_battle_strike_actor *attacker)
{
    uint32_t base;
    int32_t bonus;

    if (attacker == NULL) return 0;
    bonus = attacker->critical_bonus;
    base = (uint32_t)attacker->critical;
    if (attacker->damage.kind != 1) {
        base += attacker->damage.kind == 3 ? 4u : 1u;
    }
    else {
        base += (uint32_t)attacker->luck *
                    (attacker->damage.weapon_type == 1 || (attacker->weapon_type_flags & 2u) ? 4u : 1u);
        if (bonus != 0) {
            if (attacker->weapon_class == 6 || (attacker->weapon_class_flags & 0x40u)) bonus /= 2;
            else if (attacker->weapon_class == 5 || (attacker->weapon_class_flags & 0x20u))
                bonus = signed_value((uint32_t)bonus * 2u) / 3;
        }
    }
    return signed_value((base + (uint32_t)bonus) * 100u);
}

static float agility(const cg_battle_strike_actor *actor, const cg_battle_strike_context *context)
{
    const cg_battle_effects *effects = actor->damage.effects;
    float value = (float)actor->agility;
    float threshold = (float)context->damage.stat_threshold;

    if (effects != NULL && effects->work_e0[2] != 0)
        value = (float)((double)effects->work_e0[2] * 0.01 * (double)value + (double)value);
    if (!(value >= 0.0f)) value = 0.0f;
    if (value > threshold) value = (value - threshold) * context->damage.excess_stat_rate + threshold;
    return value > 1.0f ? value : 1.0f;
}

static int dodge(cg_battle_strike_actor *attacker, cg_battle_strike_actor *defender,
                    const cg_battle_strike_context *context, cg_battle_strike_result *result)
{
    static const float rates[19] = {
        1.0f, 5.0f, 10.0f, 15.0f, 20.0f, 25.0f, 30.0f, 35.0f, 40.0f, 45.0f,
        50.0f, 52.5f, 55.0f, 57.5f, 60.0f, 62.5f, 65.0f, 67.5f, 70.0f
    };
    int action = defender->damage.action;
    int index;
    int value;
    float rate;

    result->dodge_rate = 100;
    if (!cg_battle_effects_can_act(defender->damage.effects) ||
        cg_battle_effects_physics(defender->damage.effects, defender->damage.elements.type_state)) return 0;
    if (defender->flags & 0x80u) {
        defender->flags &= ~UINT32_C(0x80);
        return 0;
    }
    if ((defender->flags & 0x40u) || action == 1 || action == 42 || action == 43 || action == 44 ||
        (action == 60 && !(defender->weapon_flags & 8u)) || attacker->damage.action == 42) return 0;
    index = integer((agility(defender, context) / agility(attacker, context)) * 10.0f);
    if (index > 28) index = 28;
    if (index < 10) index = 10;
    rate = (((float)defender->evasion + ((float)defender->evasion_bonus + rates[index - 10])) -
                (float)attacker->accuracy_bonus) - (float)attacker->accuracy;
    result->dodge_rate = rate <= 70.0f ? integer((rate > 1.0f ? rate : 1.0f) * 100.0f) : 7000;
    if (!draw(context, 1, 10000, &value)) return -1;
    return (float)value <= (float)result->dodge_rate;
}

static int treatment(const cg_battle_strike_actor *actor, int field,
                        const cg_battle_strike_context *context, int32_t *rate)
{
    int32_t spread;
    int32_t product;
    int low;
    int high;
    int value;

    *rate = 100;
    if (actor->damage.elements.type_state == 0 || actor->treatment < 1 ||
        (size_t)actor->treatment > context->treatment_count) return 1;
    if (context->treatments == NULL) return 0;
    spread = context->treatments[actor->treatment - 1][field + 1];
    low = signed_value(100u - (uint32_t)spread);
    high = signed_value(100u + (uint32_t)spread);
    if (low > high) {
        value = low;
        low = high;
        high = value;
    }
    if (low == high) value = low;
    else if (!draw(context, low, high, &value)) return 0;
    product = signed_value((uint32_t)context->treatments[actor->treatment - 1][field] * (uint32_t)value);
    *rate = product < 50 ? 1 : (int32_t)(((uint32_t)product + 50u) / 100u);
    return 1;
}

static int add_skill_rate(const cg_battle_strike_actor *attacker, const char *option,
                            const cg_battle_strike_context *context, int32_t *damage)
{
    int32_t rate;

    if (!cg_battle_skill_damage_rate(attacker->number, option, context->skills, &rate)) return 0;
    *damage = signed_value((uint32_t)*damage + (uint32_t)integer((double)rate * 0.01 * (double)*damage));
    return 1;
}

int cg_battle_strike_collateral(cg_battle_strike_actor *attacker, cg_battle_strike_actor *defender,
                                const cg_battle_strike_context *context, cg_battle_strike_result *result)
{
    int32_t tribe_rate;
    int32_t damage;
    int32_t rate;
    float level;
    int value;

    if (attacker == NULL || defender == NULL || context == NULL || result == NULL ||
        context->damage.random == NULL || context->tribe_rate == NULL || context->skills == NULL) return 0;
    result->defender = defender;
    result->cover_position = -1;
    result->outcome = 0;
    result->critical_rate = cg_battle_strike_critical_rate(attacker);
    if (!draw(context, 1, 10000, &value) ||
        !context->tribe_rate(context->tribe_context != NULL ? context->tribe_context : context->context,
                            attacker, defender, &tribe_rate) ||
        !cg_battle_physical_base(&attacker->damage, &defender->damage,
                                value < result->critical_rate, tribe_rate, &context->damage, &damage)) return 0;
    if (value < result->critical_rate) {
        result->outcome = 1;
        if (context->damage.critical_mode == 1)
            damage = integer((double)damage * context->damage.critical_defense_rate);
        else if (context->damage.critical_mode != 2 && context->damage.critical_mode != 3) {
            level = (float)attacker->level;
            if (defender->level > 0) level /= (float)defender->level;
            damage = signed_value((uint32_t)damage +
                                    (uint32_t)integer((double)level * (double)defender->damage.defense * 0.5));
        }
    }
    damage = integer((float)damage * context->damage_factor);
    if (!cg_battle_skill_attack_rate(attacker->number, context->skills, &rate)) return 0;
    result->damage = signed_value((uint32_t)damage * (uint32_t)rate) / 100;
    return 1;
}

int cg_battle_strike_calculate(cg_battle_strike_actor *attacker,
                                cg_battle_strike_actor *defender, int mode,
                                cg_battle_strike_context *context, cg_battle_strike_result *result)
{
    const cg_battle_effects *effects;
    cg_battle_strike_actor *substitute = NULL;
    int covered = -1;
    int position;
    int value;
    int action;
    int32_t tribe_rate;
    int32_t attacker_rate;
    int32_t defender_rate;
    int32_t damage;
    int32_t rate;
    int32_t count;
    size_t index;
    float level;

    if (attacker == NULL || defender == NULL || context == NULL || result == NULL ||
        context->damage.random == NULL || context->tribe_rate == NULL) return 0;
    result->defender = defender;
    result->outcome = 0;
    result->critical_rate = 0;
    result->dodge_rate = 100;
    if (mode != 11) {
        value = dodge(attacker, defender, context, result);
        if (value < 0) return 0;
        if (value) {
            if (attacker->damage.action == 22) result->damage = 0;
            else result->outcome = 3;
            return 1;
        }
    }
    action = attacker->damage.action;
    if (action != 22 && !(action == 4003 && (defender->damage.action == 1 || defender->damage.action == 43)) &&
        result->cover_position != -2) {
        position = result->cover_position;
        if (context->cover == NULL ||
            !context->cover(context->cover_context != NULL ? context->cover_context : context->context,
                            attacker, defender, &position, &substitute)) return 0;
        result->cover_position = position;
        if (position != -1) {
            if (substitute == NULL) return 0;
            defender->last_target = position;
            defender = substitute;
            result->defender = defender;
            covered = 1;
        }
    }
    result->critical_rate = cg_battle_strike_critical_rate(attacker);
    if (!draw(context, 1, 10000, &value) ||
        !context->tribe_rate(context->tribe_context != NULL ? context->tribe_context : context->context,
                            attacker, defender, &tribe_rate) ||
        !cg_battle_physical_base(&attacker->damage, &defender->damage,
                value < result->critical_rate, tribe_rate, &context->damage, &damage)) return 0;
    if (value < result->critical_rate) {
        result->outcome = 1;
        if (context->damage.critical_mode == 1)
            damage = integer((double)damage * context->damage.critical_defense_rate);
        else if (context->damage.critical_mode != 2 && context->damage.critical_mode != 3) {
            level = (float)attacker->level;
            if (defender->level > 0) level /= (float)defender->level;
            damage = signed_value((uint32_t)damage +
                        (uint32_t)integer((double)level * (double)defender->damage.defense * 0.5));
        }
    }
    effects = defender->damage.effects;
    if (action != 22 && action != 4003 && defender->damage.action == 1 && effects != NULL &&
        effects->work_11c < 1 && effects->work_110 < 1 && effects->work_114 < 1 &&
        !cg_battle_guard_damage(defender->damage.kind, defender->default_pet, damage,
                context->damage.random, context->damage.random_context, &damage)) return 0;
    if (!treatment(attacker, 2, context, &attacker_rate) ||
        !treatment(defender, 6, context, &defender_rate)) return 0;
    damage = integer(((double)damage * (double)attacker_rate * (double)defender_rate + 5000.0) / 10000.0);
    if (damage < 1) {
        if (cg_battle_effects_physics(effects, defender->damage.elements.type_state)) damage = 1;
        else {
            if (!draw(context, 0, 1, &value)) return 0;
            damage = value;
            if (value == 0) {
                result->outcome = covered == -1 ? (defender->damage.action == 1 ? 4 : 2) : 0;
                damage = 1;
            }
        }
    }
    if (action == 24 && defender->entry != NULL && defender->entry->character == defender->number) {
        if (context->combo_factors == NULL || context->combo_factor_count == 0) return 0;
        count = defender->entry->fields[42];
        if (count < 0) return 0;
        index = (size_t)count < context->combo_factor_count ? (size_t)count : context->combo_factor_count - 1;
        context->damage_factor = context->combo_factors[index];
        defender->entry->fields[42] = signed_value((uint32_t)count + 1u);
    }
    else if (action == 42) {
        if (!cg_battle_skill_damage_rate(attacker->number, NULL, context->skills, &rate)) return 0;
        context->damage_factor = (float)((double)(float)signed_value((uint32_t)rate + 100u) * 0.01);
    }
    damage = integer((float)integer((float)damage * context->damage_factor) * context->secondary_factor);
    if (damage < 1) damage = 1;
    if (action == 22 || action == 4003) {
        if (defender->damage.action == 1 || defender->damage.action == 43) {
            if (!add_skill_rate(attacker, NULL, context, &damage)) return 0;
        }
        else {
            result->outcome = 0;
            if (action == 4003 && attacker->tech_valid) {
                if (!add_skill_rate(attacker, "DD2:", context, &damage)) return 0;
            }
            else damage = 0;
        }
    }
    if (action == 76 && !add_skill_rate(attacker, NULL, context, &damage)) return 0;
    result->damage = damage;
    return 1;
}
