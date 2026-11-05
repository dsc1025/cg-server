#include "battle_status.h"

#include <limits.h>
#include <string.h>

static int32_t signed_value(uint32_t value);

int cg_battle_status_application_character_read(cg_character_pool *pool, int number,
                                                cg_battle_status_application_actor *out)
{
    cg_battle_status_application_actor pending = {0};
    cg_character_runtime *owner;
    cg_character_runtime *rider;
    cg_character_pet_slot *pet;

    if (pool == NULL || out == NULL || number < 0) return 0;
    pending.number = number;
    pending.rider = pending.slot = -1;
    owner = cg_character_pool_get(pool, number);
    if (owner != NULL && owner->state.integers[0] == 1 && owner->status_valid) {
        pending.kind = 1;
        memcpy(pending.resistance, owner->details.fields + 4, sizeof(pending.resistance));
    }
    else {
        pet = cg_character_pool_pet_by_number(pool, number);
        if (pet == NULL || pet->pet.fields[0] != 3 || !pet->status_valid) return 0;
        pending.kind = 3;
        pending.techs = pet->pet.skills;
        memcpy(pending.resistance, pet->status.combat + 4, sizeof(pending.resistance));
        rider = pet->work_858 == 0 ? NULL : cg_character_pool_get(pool, pet->work_85c);
        if (rider != NULL) pending.rider = rider->number;
    }
    *out = pending;
    return 1;
}

int cg_battle_status_application_bind(cg_battle_status_application_actor *actor,
                                        cg_battle_runtime *battle, int side,
                                        const cg_battle_character_access *characters,
                                        cg_battle_entry *effects_entry)
{
    cg_battle_character_view view;
    int slot;
    int valid = effects_entry == NULL;

    if (actor == NULL || battle == NULL || characters == NULL || side < 0 || side > 1 ||
        cg_battle_character_read(characters, actor->number, &view) != 1 || view.kind != actor->kind) return 0;
    for (slot = 0; slot < 11; ++slot) {
        if (effects_entry == &battle->roster.entries[side][slot]) valid = 1;
    }
    if (!valid) return 0;
    actor->rider = view.rider;
    actor->slot = cg_battle_roster_slot(&battle->roster, actor->number, characters);
    actor->effects_entry = effects_entry;
    actor->roster_entry = actor->slot >= 0 && actor->slot < 10 ?
                            &battle->roster.entries[side][actor->slot] : NULL;
    return 1;
}

int cg_battle_status_inflict(const cg_battle_status_application_actor *actor, int ailment,
                                int32_t chance, int32_t duration, int32_t *scratch,
                                const cg_battle_status_application_context *context)
{
    cg_battle_skill_resistance_result skill = {0};
    cg_battle_status_resistance_result adjusted;
    uint32_t sealed;
    int found;
    int draw;

    if (actor == NULL || context == NULL || context->skills == NULL ||
        context->skills->random == NULL || ailment < 0 || ailment >= 6 ||
        (context->messages_enabled && context->message == NULL)) return -1;
    if ((context->resistance_flags & UINT32_C(2)) == 0) {
        found = cg_battle_skill_status_resistance(actor->number, ailment, actor->techs,
                                                    scratch, context->skills, &skill);
        if (found < 0) return -1;
    }
    found = cg_battle_status_resistance(chance, duration, actor->resistance[ailment],
                                        skill.resistance, skill.duration_percent,
                                        context->resistance_flags, &adjusted);
    if (found != 1) return found;
    draw = context->skills->random(context->skills->random_context, 0, 9999);
    if (draw < 0 || draw > 9999) return -1;
    if (adjusted.chance <= draw) return 0;
    if (context->messages_enabled) {
        context->message(context->context, 0x2bd + ailment * 2, actor->number, actor->slot, duration);
        if (skill.resistance > 0)
            context->message(context->context, 0x2be, actor->number, actor->slot, adjusted.duration);
    }
    if (actor->effects_entry == NULL) return 1;
    if (ailment != 5) {
        actor->effects_entry->fields[65 + ailment] = adjusted.duration;
        return 1;
    }
    if (actor->roster_entry == NULL ||
        (actor->roster_entry->character != actor->number &&
         (actor->kind != 3 || actor->rider < 0 || actor->roster_entry->character != actor->rider))) return 0;
    if (context->select_sealed != NULL) sealed = context->select_sealed(context->context, actor->number);
    else {
        found = cg_battle_skill_select_sealed(actor->number, actor->kind, actor->techs,
                                                actor->tactics, context->skills, &sealed);
        if (found < 0) return -1;
    }
    if (sealed == 0) return 0;
    actor->effects_entry->fields[70] = sealed <= INT32_MAX ? (int32_t)sealed :
                                        -1 - (int32_t)(UINT32_MAX - sealed);
    actor->roster_entry->fields[6] = adjusted.duration;
    if (context->sealed_updated != NULL) context->sealed_updated(context->context, actor->number, sealed);
    else if (cg_battle_skill_cancel_sealed(actor->number, actor->kind, actor->techs,
                                            sealed, context->skills) < 0) return -1;
    return 1;
}

int cg_battle_status_random_seal(const cg_battle_status_application_actor *actor, int32_t duration,
                                    const cg_battle_status_application_context *context, cg_battle_runtime *battle,
                                    const cg_battle_skill_experience_context *experience, uint32_t *flags)
{
    uint32_t sealed = 0;
    int status;
    int draw;
    int i;

    if (actor == NULL || context == NULL || context->skills == NULL || flags == NULL ||
        (context->messages_enabled && context->message == NULL)) return -1;
    *flags = 0;
    if (actor->effects_entry == NULL) return 0;
    for (i = 65; i <= 70; ++i) if (actor->effects_entry->fields[i] > 0) return 0;
    if (actor->roster_entry == NULL || actor->roster_entry->character != actor->number) return 0;
    if (context->select_sealed != NULL) sealed = context->select_sealed(context->context, actor->number);
    else {
        status = cg_battle_skill_select_sealed(actor->number, actor->kind, actor->techs,
                                                 actor->tactics, context->skills, &sealed);
        if (status < 0) return -1;
    }
    if (sealed == 0) return 0;
    if (context->skills->random == NULL) return -1;
    draw = context->skills->random(context->skills->random_context, 0, 99);
    if (draw < 0 || draw > 99) return -1;
    actor->effects_entry->fields[70] = signed_value(sealed);
    actor->roster_entry->fields[6] = duration;
    if (context->messages_enabled)
        context->message(context->context, 0x2c7, actor->number, actor->slot, duration);
    if (cg_battle_skill_cancel_sealed_paid(actor->number, actor->kind, actor->techs, sealed,
                                             context->skills, battle, experience) < 0) return -1;
    *flags = UINT32_C(0x80000);
    return 1;
}

int cg_battle_status_skill_inflict(const cg_battle_status_application_actor *actor, int type_state,
                                    int32_t effect, int32_t override, int32_t chance, int32_t duration,
                                    int32_t *scratch, const cg_battle_status_application_context *context,
                                    uint32_t *flags)
{
    cg_battle_effects effects;
    int ailment;
    int status;

    if (actor == NULL || context == NULL || flags == NULL) return -1;
    *flags = 0;
    if (type_state == 2) {
        *flags = UINT32_C(0x10000000);
        return 0;
    }
    if (actor->effects_entry == NULL) return 0;
    cg_battle_entry_effects(actor->effects_entry, &effects);
    if (effects.work_10c > 0 || effects.work_110 > 0 || effects.work_114 > 0 ||
        effects.work_118 > 0 || effects.work_11c > 0 || effects.work_120 > 0) return 0;
    if (override >= 0) ailment = override;
    else if ((uint32_t)effect - 32u < 18u) ailment = (effect - 32) % 6;
    else return 0;
    status = cg_battle_status_inflict(actor, ailment, chance, duration, scratch, context);
    if (status == 1) *flags = UINT32_C(0x80000);
    return status;
}

int cg_battle_status_cure(cg_battle_entry *entry, int type_state, int32_t rate,
                            cg_enemy_ai_random random, void *random_context, cg_battle_cure_result *result)
{
    cg_battle_effects effects;

    if (random == NULL || result == NULL) return -1;
    memset(result, 0, sizeof(*result));
    result->draw = random(random_context, 0, 99);
    if (result->draw < 0 || result->draw > 99) return -1;
    result->succeeded = result->draw < rate;
    if (entry != NULL) cg_battle_entry_effects(entry, &effects);
    result->cleared = cg_battle_effects_cure(entry == NULL ? NULL : &effects, type_state,
                                            result->succeeded, &result->flags);
    if (result->cleared > 0) cg_battle_entry_set_effects(entry, &effects);
    return result->cleared;
}

int cg_battle_status_panic_inflict(const cg_battle_status_application_actor *actor, int ailment,
                                    int32_t chance, int32_t duration, uint32_t sealed, int32_t *scratch,
                                    const cg_battle_status_application_context *context)
{
    cg_battle_skill_resistance_result skill = {0};
    int32_t mask;
    int found;
    int draw;

    if (actor == NULL || context == NULL || context->skills == NULL ||
        context->skills->random == NULL || ailment < 0 || ailment >= 6 ||
        (context->messages_enabled && context->message == NULL)) return -1;
    if (actor->effects_entry == NULL) return 0;
    if (ailment == 5 && (sealed == 0 || actor->roster_entry == NULL ||
        (actor->roster_entry->character != actor->number &&
         (actor->kind != 3 || actor->rider < 0 || actor->roster_entry->character != actor->rider)))) return 0;
    if ((context->resistance_flags & UINT32_C(2)) == 0) {
        found = cg_battle_skill_status_resistance(actor->number, ailment, actor->techs,
                                                    scratch, context->skills, &skill);
        if (found < 0) return -1;
    }
    chance = cg_battle_status_panic_chance(chance, actor->resistance[ailment],
                                            skill.resistance, context->resistance_flags);
    draw = context->skills->random(context->skills->random_context, 0, 9999);
    if (draw < 0 || draw > 9999) return -1;
    if (draw >= chance) return 0;
    if (context->messages_enabled)
        context->message(context->context, 0x2bd + ailment * 2, actor->number, actor->slot, duration);
    duration = cg_battle_status_panic_duration(duration, skill.duration_percent);
    if (ailment != 5) actor->effects_entry->fields[65 + ailment] = duration;
    else {
        mask = sealed <= INT32_MAX ? (int32_t)sealed : -1 - (int32_t)(UINT32_MAX - sealed);
        actor->effects_entry->fields[6] = mask;
        actor->roster_entry->fields[70] = mask;
        if (context->sealed_updated != NULL) context->sealed_updated(context->context, actor->number, sealed);
        else if (cg_battle_skill_cancel_sealed(actor->number, actor->kind, actor->techs,
                                                sealed, context->skills) < 0) return -1;
    }
    if (skill.resistance != 0 && context->messages_enabled)
        context->message(context->context, 0x2be + ailment * 2, actor->number, actor->slot, duration);
    return 1;
}

uint32_t cg_battle_status_after_physical(cg_battle_effects *effects, int victim_action,
                                        int32_t damage, int32_t hit_flags, int preserve_sleep)
{
    uint32_t flags = (uint32_t)hit_flags;

    if (effects == NULL) return 0;
    if (victim_action == 1 && effects->work_110 < 1 && effects->work_114 < 1) return UINT32_C(4);
    if (effects->work_110 < 1 || damage < 1 || preserve_sleep ||
        ((flags - UINT32_C(0x2000)) & UINT32_C(0xffffdfff)) == 0 || flags == UINT32_C(0x8000) ||
        ((flags - UINT32_C(0x10000000)) & UINT32_C(0xefffffff)) == 0) return 0;
    effects->work_110 = 0;
    return UINT32_C(0x100000);
}

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

static int32_t integer(double value)
{
    return value >= INT32_MIN && value < 2147483648.0 ? (int32_t)value : INT32_MIN;
}

static int recovered(const cg_battle_status_context *context, int position)
{
    if (cg_battle_output_append(context->output, "ANR|") < 0 ||
        cg_battle_output_append(context->output, "a%X|0|0|", (unsigned)position) < 0) return 0;
    return 1;
}

static int split(cg_battle_status_actor *actor, int resource)
{
    cg_character_pet_slot pet = {0};
    cg_character_login_state owner = {0};
    cg_character_status_values status = {0};

    if (!actor->riding) return 1;
    pet.present = pet.status_valid = 1;
    pet.pet.fields[0] = 3;
    pet.pet.fields[9] = actor->hp;
    pet.pet.fields[10] = actor->fp;
    pet.status.values[0] = actor->maximum_hp;
    pet.status.values[1] = actor->maximum_fp;
    pet.work_860 = actor->pet_hp;
    pet.work_864 = actor->pet_maximum_hp;
    pet.work_868 = actor->pet_fp;
    pet.work_86c = actor->pet_maximum_fp;
    owner.integers[0] = 1;
    owner.integers[9] = actor->rider_hp;
    owner.integers[10] = actor->rider_fp;
    status.values[0] = actor->rider_maximum_hp;
    status.values[1] = actor->rider_maximum_fp;
    if (!cg_character_pet_split_riding_resource(&pet, &owner, &status, resource)) return 0;
    actor->rider_hp = owner.integers[9];
    actor->rider_fp = owner.integers[10];
    actor->pet_hp = pet.work_860;
    actor->pet_fp = pet.work_868;
    return 1;
}

static int treatment_rate(const cg_battle_status_actor *actor, const cg_battle_status_context *context,
                            int32_t *rate)
{
    int32_t base;
    int32_t spread;
    int low;
    int high;
    int draw;
    int32_t product;

    *rate = 100;
    if (actor->treatment < 1 || (size_t)actor->treatment > context->treatment_count) return 1;
    base = context->treatments[actor->treatment - 1][6];
    spread = context->treatments[actor->treatment - 1][7];
    low = signed_value(100u - (uint32_t)spread);
    high = signed_value(100u + (uint32_t)spread);
    draw = low;
    if (low != high) {
        if (low > high) {
            low = high;
            high = draw;
        }
        draw = context->random(context->random_context, low, high);
        if (draw < low || draw > high) return 0;
    }
    product = signed_value((uint32_t)base * (uint32_t)draw);
    *rate = product < 50 ? 1 : (int32_t)(((uint32_t)product + 50u) / 100u);
    return 1;
}

static int32_t attribute_sum(const int32_t attributes[5])
{
    uint32_t sum = 0;
    int i;

    for (i = 0; i < 5; ++i) sum += (uint32_t)attributes[i];
    return signed_value(sum);
}

int cg_battle_status_reflect(cg_battle_status_actor *actor, cg_battle_entry *entry,
                                cg_battle_entry *roster_entry, int position,
                                const cg_battle_status_context *context)
{
    int32_t *counter;
    int32_t parameter;
    int32_t amount;
    int32_t remaining;
    int32_t rate;
    int32_t part;
    int32_t other;
    int32_t difference;
    int draw;
    int i;
    uint32_t flags = 0;
    volatile float value;
    volatile float factor;
    volatile float damage;
    volatile double healing;

    if (actor == NULL || context == NULL || context->output == NULL || context->random == NULL ||
        (context->treatment_count != 0 && context->treatments == NULL)) return -1;
    if (entry == NULL) return 1;
    if (roster_entry == NULL) roster_entry = entry;
    for (i = 59; i <= 64; ++i) {
        if (entry->fields[i] > 0) --entry->fields[i];
    }
    if (entry->fields[71] > 0) {
        if (cg_battle_output_append(context->output, "PSN|") < 0) return -1;
        --entry->fields[71];
        parameter = roster_entry->fields[5];
        factor = (float)(parameter % 10000);
        if (factor < 1.0f) factor = 1.0f;
        healing = (double)(float)actor->recovery;
        if (entry->fields[57] != 0) {
            volatile double modifier = (double)entry->fields[57] * 0.01;

            healing = healing * (modifier + 1.0);
        }
        value = (float)(healing * 0.01);
        value = value * factor;
        amount = integer(value);
        value = (float)actor->hp + (float)amount;
        remaining = integer(value);
        actor->hp = remaining < actor->maximum_hp ? remaining : actor->maximum_hp;
        if (!split(actor, 0) || cg_battle_output_append(context->output, "1|t%d|a%X|f%X|d%X|",
                parameter / 10000, (unsigned)position, 0u, (unsigned)integer((float)amount)) < 0) return -1;
    }
    if (entry->fields[65] < 1) {
        counter = entry->fields[66] > 0 ? entry->fields + 66 : entry->fields[67] > 0 ? entry->fields + 67 : NULL;
        if (counter != NULL) {
            if (--*counter == 0 && !recovered(context, position)) return -1;
            return 0;
        }
        if (entry->fields[68] > 0) {
            --entry->fields[68];
            value = (float)actor->maximum_fp * context->fp_poison_rate;
            amount = integer(value);
            if (amount < 1) amount = 1;
            value = (float)amount;
            amount = integer(value);
            if (actor->type_state == 2) {
                amount = 0;
                flags = UINT32_C(0x10000000);
            }
            else if (actor->type_state != 0) {
                if (!treatment_rate(actor, context, &rate)) return -1;
                value = (float)rate * value;
                value = value + 50.0f;
                value = value / 100.0f;
                amount = integer(value);
            }
            remaining = signed_value((uint32_t)actor->fp - (uint32_t)amount);
            actor->fp = remaining < 0 ? 0 : remaining;
            if (!split(actor, 1) || cg_battle_output_append(context->output, "PSN|") < 0 ||
                cg_battle_output_append(context->output, "2|1|a%X|f%X|d%X|", (unsigned)position,
                                        (unsigned)flags, (unsigned)amount) < 0) return -1;
            if (entry->fields[68] < 1 && !recovered(context, position)) return -1;
            return 1;
        }
        if (entry->fields[69] > 0) {
            if (--entry->fields[69] == 0 && !recovered(context, position)) return -1;
            return 1;
        }
        if (entry->fields[70] > 0) {
            roster_entry->fields[6] = signed_value((uint32_t)roster_entry->fields[6] - 1u);
            if (roster_entry->fields[6] < 1) {
                if (!recovered(context, position)) return -1;
                entry->fields[70] = 0;
            }
        }
        return 1;
    }
    draw = context->random(context->random_context, 9, 11);
    if (draw < 9 || draw > 11) return -1;
    factor = (float)((double)draw * 0.1);
    amount = integer((double)attribute_sum(actor->attributes) * 0.01);
    if (actor->riding) {
        volatile double rider_amount = (double)attribute_sum(actor->rider_attributes) * 0.01;

        amount = signed_value((uint32_t)integer(rider_amount + amount) - 30u);
    }
    value = (float)signed_value((uint32_t)amount - 30u) * context->hp_poison_rate;
    value = value * factor;
    amount = integer(value) > 0 ? integer(value + value) : 2;
    damage = (float)(amount < 0 ? 0 : amount);
    if (actor->type_state == 2) {
        damage = 0.0f;
        flags = UINT32_C(0x10000000);
    }
    else if (actor->type_state != 0) {
        if (!treatment_rate(actor, context, &rate)) return -1;
        damage = damage * (float)rate;
        damage = damage + 50.0f;
        damage = damage / 100.0f;
    }
    remaining = signed_value((uint32_t)actor->hp - (uint32_t)integer(damage));
    if (remaining < 1) damage = (float)signed_value((uint32_t)actor->hp - 1u);
    actor->hp = remaining > 0 ? remaining : 1;
    if (actor->riding) {
        if (remaining < 2) {
            damage = damage - 1.0f;
            actor->hp = 2;
        }
        difference = signed_value((uint32_t)actor->rider_hp + (uint32_t)actor->pet_hp - (uint32_t)actor->hp);
        part = difference / 2;
        other = signed_value((uint32_t)difference - (uint32_t)part);
        if (part != other && actor->pet_hp < actor->rider_hp) {
            rate = part;
            part = other;
            other = rate;
        }
        actor->rider_hp = signed_value((uint32_t)actor->rider_hp - (uint32_t)part);
        actor->pet_hp = signed_value((uint32_t)actor->pet_hp - (uint32_t)other);
        if (actor->rider_hp < 1) {
            actor->rider_hp = 1;
            actor->pet_hp = signed_value((uint32_t)actor->hp - 1u);
        }
        if (actor->pet_hp < 1) {
            actor->pet_hp = 1;
            actor->rider_hp = signed_value((uint32_t)actor->hp - 1u);
        }
    }
    --entry->fields[65];
    if (cg_battle_output_append(context->output, "PSN|") < 0 ||
        cg_battle_output_append(context->output, "0|1|a%X|d%X|f%X|", (unsigned)position,
                                (unsigned)flags, (unsigned)integer(damage)) < 0) return -1;
    if (entry->fields[65] < 1 && !recovered(context, position)) return -1;
    return 1;
}

int cg_battle_status_character_read(cg_character_pool *pool, int number, cg_battle_status_actor *out)
{
    cg_battle_status_actor pending = {0};
    cg_character_runtime *owner;
    cg_character_runtime *rider;
    cg_character_pet_slot *pet;

    if (pool == NULL || out == NULL || number < 0) return 0;
    pending.number = number;
    owner = cg_character_pool_get(pool, number);
    if (owner != NULL && owner->state.integers[0] == 1 && owner->status_valid) {
        pending.kind = 1;
        pending.type_state = owner->work_7f4;
        pending.treatment = owner->work_7fc;
        pending.hp = owner->state.integers[9];
        pending.fp = owner->state.integers[10];
        pending.maximum_hp = owner->status.values[0];
        pending.maximum_fp = owner->status.values[1];
        pending.recovery = owner->status.values[6];
        memcpy(pending.attributes, owner->status.attributes, sizeof(pending.attributes));
    }
    else {
        pet = cg_character_pool_pet_by_number(pool, number);
        if (pet == NULL || pet->pet.fields[0] != 3 || !pet->status_valid) return 0;
        pending.kind = 3;
        pending.type_state = pet->work_7f4;
        pending.treatment = pet->work_7fc;
        pending.hp = pet->pet.fields[9];
        pending.fp = pet->pet.fields[10];
        pending.maximum_hp = pet->status.values[0];
        pending.maximum_fp = pet->status.values[1];
        pending.recovery = pet->status.values[6];
        memcpy(pending.attributes, pet->status.attributes, sizeof(pending.attributes));
        rider = pet->work_858 == 0 ? NULL : cg_character_pool_get(pool, pet->work_85c);
        if (rider != NULL && rider->state.integers[0] == 1 && rider->status_valid) {
            pending.riding = 1;
            pending.rider_hp = rider->state.integers[9];
            pending.rider_fp = rider->state.integers[10];
            pending.rider_maximum_hp = rider->status.values[0];
            pending.rider_maximum_fp = rider->status.values[1];
            memcpy(pending.rider_attributes, rider->status.attributes, sizeof(pending.rider_attributes));
            pending.pet_hp = pet->work_860;
            pending.pet_fp = pet->work_868;
            pending.pet_maximum_hp = pet->work_864;
            pending.pet_maximum_fp = pet->work_86c;
        }
    }
    *out = pending;
    return 1;
}

int cg_battle_status_character_write(cg_character_pool *pool, const cg_battle_status_actor *actor)
{
    cg_character_runtime *owner;
    cg_character_runtime *rider;
    cg_character_pet_slot *pet;

    if (pool == NULL || actor == NULL || actor->number < 0) return 0;
    owner = cg_character_pool_get(pool, actor->number);
    if (owner != NULL && owner->state.integers[0] == 1 && actor->kind == 1) {
        owner->state.integers[9] = actor->hp;
        owner->state.integers[10] = actor->fp;
        return 1;
    }
    pet = cg_character_pool_pet_by_number(pool, actor->number);
    if (pet == NULL || pet->pet.fields[0] != 3 || actor->kind != 3) return 0;
    pet->pet.fields[9] = actor->hp;
    pet->pet.fields[10] = actor->fp;
    if (actor->riding) {
        rider = pet->work_858 == 0 ? NULL : cg_character_pool_get(pool, pet->work_85c);
        if (rider == NULL || rider->state.integers[0] != 1) return 0;
        rider->state.integers[9] = actor->rider_hp;
        rider->state.integers[10] = actor->rider_fp;
        pet->work_860 = actor->pet_hp;
        pet->work_868 = actor->pet_fp;
    }
    return 1;
}
