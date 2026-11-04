#include "battle_heal.h"
#include "localized_messages.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

static int32_t integer(double value)
{
    return value >= INT32_MIN && value < 2147483648.0 ? (int32_t)value : INT32_MIN;
}

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

int cg_battle_heal_sacrifice_target(cg_character_pool *characters, cg_battle_enemy_store *enemies,
                                      int number, int32_t amount)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    int32_t *hp;
    int32_t maximum;
    int32_t value;

    if (characters == NULL) return -1;
    owner = cg_character_pool_get(characters, number);
    if (owner != NULL) {
        hp = &owner->state.integers[9];
        maximum = owner->status.values[0];
    } else {
        pet = cg_character_pool_pet_by_number(characters, number);
        if (pet != NULL) {
            hp = &pet->pet.fields[9];
            maximum = pet->status.values[0];
        } else {
            enemy = cg_battle_enemy_get(enemies, number);
            if (enemy == NULL) return 0;
            hp = &enemy->state.integers[9];
            maximum = enemy->status.values[0];
        }
    }
    value = signed_value((uint32_t)*hp + (uint32_t)amount);
    *hp = value > maximum ? maximum : value;
    return 1;
}

int cg_battle_heal_random_full_target(cg_character_pool *characters, cg_battle_enemy_store *enemies,
                                        int number, int32_t *amount)
{
    cg_character_runtime *owner;
    cg_character_runtime *rider;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    int32_t *hp;
    int32_t maximum;

    if (characters == NULL || amount == NULL) return -1;
    owner = cg_character_pool_get(characters, number);
    if (owner != NULL) {
        hp = &owner->state.integers[9];
        maximum = owner->status.values[0];
    } else {
        pet = cg_character_pool_pet_by_number(characters, number);
        if (pet != NULL) {
            hp = &pet->pet.fields[9];
            maximum = pet->status.values[0];
            rider = pet->work_858 == 0 ? NULL : cg_character_pool_get(characters, pet->work_85c);
            if (rider != NULL) {
                rider->state.integers[9] = rider->status.values[0];
                pet->work_860 = pet->work_864;
            }
        } else {
            enemy = cg_battle_enemy_get(enemies, number);
            if (enemy == NULL) return 0;
            hp = &enemy->state.integers[9];
            maximum = enemy->status.values[0];
        }
    }
    *amount = signed_value((uint32_t)maximum - (uint32_t)*hp);
    *hp = maximum;
    return 1;
}

int cg_battle_heal_item_dispatch(int position, int slot, int32_t current_time,
                                const cg_character_item_consumption_context *consumption,
                                const cg_battle_heal_execution_context *context)
{
    cg_character_runtime *owner;
    cg_character_inventory_entry *item;
    cg_battle_actor_state state;
    const char *text;
    const char *marker;
    const char *flat;
    int32_t base = 0;
    int32_t bonus = 0;
    int resource;
    int number;
    int result;

    if (context == NULL || context->targets == NULL || context->targets->roster == NULL ||
        context->targets->characters == NULL || context->skills == NULL || context->skills->actors == NULL ||
        context->access == NULL || consumption == NULL || consumption->used == NULL ||
        consumption->updated == NULL || (consumption->released == NULL && cg_character_pool_items(context->access->characters) == NULL)) return -1;
    number = cg_battle_roster_character(context->targets->roster, position, context->targets->characters);
    if (cg_battle_actor_read(context->skills->actors, number, &state) != 1 ||
        state.state == 0 || state.state == 1 || state.action[0] != 9) return 0;
    owner = cg_character_pool_get(context->access->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    item = cg_character_pool_inventory_item(context->access->characters, number, 0, slot);
    if (item == NULL) return 0;
    text = item->item.strings[3];
    if (memchr(text, '\0', sizeof(item->item.strings[3])) == NULL) return -1;
    marker = strstr(text, "LP");
    if (marker != NULL) {
        resource = 0;
        flat = "LF";
    }
    else {
        marker = strstr(text, "FP");
        if (marker == NULL) return 0;
        resource = 1;
        flat = "FF";
    }
    if (sscanf(marker + 2, "%d", &base) != 1) base = 0;
    marker = strstr(text, flat);
    if (marker != NULL && sscanf(marker + 2, "%d", &bonus) != 1) bonus = 0;
    result = cg_battle_heal_execute(position, state.target[0], resource, base, bonus, context);
    if (result != 1) return result;
    return cg_character_pool_consume_battle_item(context->access->characters, number, slot, current_time,
                                                 consumption) ? 1 : -1;
}

int cg_battle_heal_skill_dispatch(int position, const cg_battle_heal_execution_context *context)
{
    cg_battle_actor_state state;
    cg_battle_status_actor caster;
    cg_character_runtime *owner;
    cg_character_skill_option_context options = {0};
    const cg_tech_record *tech = NULL;
    const char *keys[2] = {"AR:", "AF:"};
    const char *marker;
    int32_t values[2] = {0, 0};
    int32_t cost;
    int selected;
    int index;
    int number;
    int i;

    if (context == NULL || context->battle == NULL || context->targets == NULL ||
        context->targets->characters == NULL || context->skills == NULL || context->skills->actors == NULL ||
        context->skills->techs == NULL || context->access == NULL || context->fame == NULL ||
        context->output == NULL || context->calculation.random == NULL ||
        (context->skills->techs->count != 0 && context->skills->techs->entries == NULL) ||
        context->targets->roster != &context->battle->roster ||
        context->targets->actors != context->skills->actors ||
        context->targets->characters->characters != context->access->characters ||
        context->skills->actors->characters != context->access->characters) return -1;
    number = cg_battle_roster_character(context->targets->roster, position, context->targets->characters);
    if (cg_battle_actor_read(context->skills->actors, number, &state) != 1 || state.action[0] != 45) return 0;
    if (!cg_battle_status_character_read(context->access->characters, number, &caster) &&
        (context->access->read == NULL || !context->access->read(context->access->context, number, &caster))) return -1;
    if (!cg_battle_skill_fp_cost(number, context->skills, &cost)) return -1;
    if (caster.fp < cost) return 0;
    owner = cg_character_pool_get(context->access->characters, number);
    if (owner != NULL && owner->state.integers[0] == 1) {
        if (owner->active_suit_count > 16 || context->experience == NULL ||
            context->experience->skills != context->skills) return -1;
        options.suits = context->skills->suits;
        options.active = owner->active_suits;
        options.count = owner->active_suit_count;
        options.random = context->skills->random;
        options.context = context->skills->random_context;
    }
    else owner = NULL;
    index = cg_tech_find_index(context->skills->techs, state.tech[0]);
    if (index >= 0) {
        tech = context->skills->techs->entries + index;
        if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return -1;
    }
    for (i = 0; i < 2; ++i) {
        marker = tech == NULL ? NULL : strstr((const char *)tech->text[2], keys[i]);
        if (marker != NULL && sscanf(marker + 3, "%d", &values[i]) != 1) values[i] = 0;
        if (owner != NULL && tech != NULL) {
            if (!cg_character_skill_option_value(&owner->state, tech, keys[i], values[i], &options,
                                                    &values[i], &selected)) return -1;
            if (selected >= 0) owner->work_a94 = selected;
        }
    }
    if (cg_battle_skill_use(context->battle, number, context->skills, context->experience) < 0) return -1;
    position = cg_battle_roster_position(context->targets->roster, number, context->targets->characters);
    if (position < 0) return 0;
    if (cg_battle_actor_read(context->skills->actors, number, &state) != 1) return -1;
    return cg_battle_heal_execute(position, state.target[0], 0, values[0], values[1], context);
}

int cg_battle_heal_percent_dispatch(int position, const cg_battle_heal_execution_context *context,
                                    cg_battle_enemy_store *enemies, int32_t *scratch)
{
    cg_battle_actor_state state;
    cg_battle_character_view view;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    int positions[21];
    int number;
    int target;
    int count;
    int i;
    int32_t cost;
    int32_t base;
    int32_t bonus;
    int32_t amount;
    int32_t fp;
    uint32_t absolute;

    if (context == NULL || context->battle == NULL || context->targets == NULL ||
        context->targets->characters == NULL || context->skills == NULL || context->skills->actors == NULL ||
        context->access == NULL || context->output == NULL || scratch == NULL ||
        context->targets->roster != &context->battle->roster ||
        context->targets->actors != context->skills->actors ||
        context->targets->characters->characters != context->access->characters ||
        context->skills->actors->characters != context->access->characters) return -1;
    number = cg_battle_roster_character(context->targets->roster, position, context->targets->characters);
    if (cg_battle_actor_read(context->skills->actors, number, &state) != 1 || state.action[0] != 60) return 0;
    owner = cg_character_pool_get(context->access->characters, number);
    pet = cg_character_pool_pet_by_number(context->access->characters, number);
    if (owner != NULL && owner->state.integers[0] == 1) fp = owner->state.integers[10];
    else if (pet != NULL && pet->pet.fields[0] == 3) fp = pet->pet.fields[10];
    else {
        enemy = cg_battle_enemy_get(enemies, number);
        if (enemy == NULL || enemy->state.integers[0] != 2) return -1;
        fp = enemy->state.integers[10];
    }
    if (!cg_battle_skill_fp_cost(number, context->skills, &cost)) return -1;
    if (fp < cost) return 0;
    if (!cg_battle_skill_percent_options(number, context->skills, scratch, &base, &bonus)) return 0;
    if (cg_battle_skill_use(context->battle, number, context->skills, context->experience) < 0) return -1;
    position = cg_battle_roster_position(context->targets->roster, number, context->targets->characters);
    if (position < 0) return 0;
    count = cg_battle_target_select(context->targets, position, position, 0, positions);
    if (count < 0) return -1;
    if (count == 0) return 0;
    if (cg_battle_actor_read(context->skills->actors, number, &state) != 1 ||
        !cg_battle_skill_fp_cost(number, context->skills, &cost)) return -1;
    if (cg_battle_output_append(context->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|",
            (unsigned)state.tech[0], (unsigned)cost, (unsigned)context->animation, (unsigned)position) < 0) return -1;
    for (i = 0; i < count; ++i) {
        target = cg_battle_roster_character(context->targets->roster, positions[i], context->targets->characters);
        if (cg_battle_character_read(context->targets->characters, target, &view) != 1) continue;
        if (!cg_battle_heal_percent_target(context->access->characters, enemies, target, base, bonus,
                                            context->skills->random, context->skills->random_context, &amount)) return -1;
        if (context->percent_message != NULL)
            context->percent_message(context->percent_context, context->battle->number, target, amount);
        absolute = amount < 0 ? 0u - (uint32_t)amount : (uint32_t)amount;
        if (cg_battle_output_append(context->output, "d%X|", (unsigned)absolute) < 0) return -1;
    }
    return 1;
}

int cg_battle_heal_execute(int position, int target, int resource, int32_t base, int32_t bonus,
                            const cg_battle_heal_execution_context *context)
{
    cg_battle_actor_state state;
    cg_battle_status_actor caster;
    cg_battle_heal_context calculation;
    cg_battle_heal_credit_context credit;
    cg_battle_barrier_context barriers;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    const char *name;
    char copied[33];
    int positions[21];
    int32_t cost;
    int number;
    int count;
    int skill;
    int result;

    if (context == NULL || context->battle == NULL || context->targets == NULL ||
        context->skills == NULL || context->skills->actors == NULL || context->access == NULL ||
        context->fame == NULL || context->output == NULL ||
        context->targets->roster != &context->battle->roster ||
        context->targets->actors != context->skills->actors || context->targets->characters == NULL ||
        context->targets->characters->characters != context->access->characters ||
        context->skills->actors->characters != context->access->characters) return -1;
    number = cg_battle_roster_character(context->targets->roster, position, context->targets->characters);
    if (cg_battle_actor_read(context->skills->actors, number, &state) != 1) return 0;
    skill = state.action[0] == 45;
    if (!skill && state.action[0] != 9) return 0;
    count = cg_battle_target_select(context->targets, position, target, 0, positions);
    if (count < 0) return -1;
    cg_battle_skill_heal_fame(context->battle, position, positions[0], 0,
                                context->targets->characters, context->fame);
    if (skill) {
        if (count == 0) return 0;
        if (!cg_battle_skill_fp_cost(number, context->skills, &cost)) return -1;
        if (cg_battle_output_append(context->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|",
                (unsigned)state.tech[0], (unsigned)cost, (unsigned)context->animation, (unsigned)position) < 0) return -1;
        name = context->caster_name;
        owner = cg_character_pool_get(context->access->characters, number);
        pet = cg_character_pool_pet_by_number(context->access->characters, number);
        if (owner != NULL && owner->state.integers[0] == 1) name = owner->state.name;
        else if (pet != NULL && pet->pet.fields[0] == 3) name = pet->pet.strings[0];
        if ((owner != NULL && owner->state.integers[0] == 1) ||
            (pet != NULL && pet->pet.fields[0] == 3)) {
            memcpy(copied, name, sizeof(copied) - 1);
            copied[sizeof(copied) - 1] = '\0';
            name = copied;
        }
        barriers.sides = context->battle->barriers;
        barriers.characters = context->targets->characters;
        barriers.actors = context->skills->actors;
        barriers.techs = context->skills->techs;
        result = cg_battle_heal_allowed(number,
                    cg_battle_roster_character(context->targets->roster, positions[0], context->targets->characters),
                    context->battle, &barriers, name, context->blocked_format, context->output);
        if (result <= 0) return result;
        cg_battle_skill_heal_fame(context->battle, position, positions[0], 1,
                                    context->targets->characters, context->fame);
    }
    else if (cg_battle_output_append(context->output, "ITM|e%X|r%X|%X|", 0u,
                                        (unsigned)position, (unsigned)resource) < 0) return -1;
    calculation = context->calculation;
    if (skill) {
        if (!cg_battle_status_character_read(context->access->characters, number, &caster) &&
            (context->access->read == NULL || !context->access->read(context->access->context, number, &caster))) return -1;
        calculation.type_state = caster.type_state;
        calculation.treatment = caster.treatment;
    }
    credit.caster = number;
    credit.battle = context->battle;
    credit.skills = context->skills;
    credit.loyalty_job_rate = context->loyalty_job_rate;
    calculation.credit = &credit;
    result = cg_battle_heal_group(positions, skill, resource, base, bonus, context->targets, &calculation,
                                    context->access, context->output);
    if (result < 0 || cg_battle_output_append(context->output, "FF|") < 0) return -1;
    return skill || result > 0;
}

static int heal_draw(cg_enemy_ai_random random, void *context, int first, int second, int *draw)
{
    int low = first < second ? first : second;
    int high = first < second ? second : first;

    *draw = low;
    if (low == high) return 1;
    if (random == NULL) return 0;
    *draw = random(context, low, high);
    return *draw >= low && *draw <= high;
}

static double heal_effective_recovery(int32_t recovery, const cg_battle_effects *effects)
{
    if (effects != NULL && effects->work_e0[3] != 0) {
        volatile double modifier = (double)effects->work_e0[3] * 0.01;

        return (double)recovery * (modifier + 1.0);
    }
    return recovery;
}

int cg_battle_heal_amount(int skill, int resource, int32_t base, int32_t bonus,
                            int target_type, int32_t recovery, const cg_battle_effects *effects,
                            cg_battle_heal_context *context, int32_t *amount, uint32_t *flags)
{
    int low = integer((double)base * 0.9);
    int high = integer((double)base * 1.1);
    int draw;
    int field;
    int32_t spread;
    int32_t product;
    int32_t value;
    uint32_t immunity;
    double effective = (double)recovery;
    volatile float scaled;

    if (context == NULL || amount == NULL || flags == NULL ||
        !heal_draw(context->random, context->context, low, high, &draw)) return 0;
    if (resource != 1) effective = heal_effective_recovery(recovery, effects);
    if (skill && context->type_state != 0) {
        context->rate = 100;
        if (context->treatment > 0 && (size_t)context->treatment <= context->treatment_count) {
            if (context->treatments == NULL) return 0;
            field = resource == 1 ? 14 : 12;
            spread = context->treatments[context->treatment - 1][field + 1];
            low = signed_value(100u - (uint32_t)spread);
            high = signed_value(100u + (uint32_t)spread);
            if (!heal_draw(context->random, context->context, low, high, &value)) return 0;
            product = signed_value((uint32_t)context->treatments[context->treatment - 1][field] * (uint32_t)value);
            context->rate = product < 50 ? 1 : (int32_t)(((uint32_t)product + 50u) / 100u);
        }
    }
    immunity = skill ? cg_battle_effects_magic(effects, target_type) :
                            (target_type == 2 ? UINT32_C(0x10000000) : 0);
    value = resource;
    if (resource == 1) value = 0;
    if (immunity != UINT32_C(0x10000000) && immunity != UINT32_C(0x20000000)) {
        value = resource == 1 ? draw : integer(effective * 0.01 * (double)draw);
        if (skill) {
            scaled = (float)value * (float)context->rate;
            scaled = scaled / 100.0f;
            value = integer(scaled);
        }
        value = signed_value((uint32_t)value + (uint32_t)bonus);
        immunity = resource == 1 ? 0 : (uint32_t)resource;
    }
    *amount = value < 0 ? 0 : value;
    *flags = skill ? immunity : 0;
    return 1;
}

int cg_battle_heal_percent_amount(int32_t base, int32_t bonus, int32_t current_hp,
                                    int32_t maximum_hp, int riding, int32_t riding_maximum_hp,
                                    cg_enemy_ai_random random, void *random_context,
                                    int32_t *amount, int32_t *after)
{
    float rate = (float)((double)base * 0.01);
    int32_t value;
    int32_t minimum;
    int draw;

    if (amount == NULL || after == NULL) return 0;
    value = integer((float)maximum_hp * rate);
    if (riding) {
        if (random == NULL) return 0;
        draw = random(random_context, 0, 99);
        if (draw < 0 || draw > 99) return 0;
        if (draw < 50) {
            minimum = signed_value((uint32_t)maximum_hp + 10u) / 20;
            value = integer((float)riding_maximum_hp * rate);
            if (value < minimum) value = minimum;
        }
    }
    value = signed_value((uint32_t)value + (uint32_t)bonus);
    *amount = value;
    value = signed_value((uint32_t)current_hp + (uint32_t)value);
    *after = maximum_hp < value ? maximum_hp : value;
    return 1;
}

int cg_battle_heal_percent_target(cg_character_pool *characters, cg_battle_enemy_store *enemies,
                                    int number, int32_t base, int32_t bonus,
                                    cg_enemy_ai_random random, void *random_context, int32_t *amount)
{
    cg_battle_status_actor actor;
    cg_character_runtime *owner;
    cg_character_runtime *rider = NULL;
    cg_character_pet_slot *pet = NULL;
    cg_battle_enemy *enemy;
    int32_t *hp;
    int32_t after;

    if (characters == NULL || amount == NULL) return 0;
    owner = cg_character_pool_get(characters, number);
    if (owner != NULL && owner->state.integers[0] == 1) {
        if (!cg_battle_status_character_read(characters, number, &actor)) return 0;
        hp = &owner->state.integers[9];
    } else {
        pet = cg_character_pool_pet_by_number(characters, number);
        if (pet != NULL && pet->pet.fields[0] == 3) {
            if (!cg_battle_status_character_read(characters, number, &actor)) return 0;
            hp = &pet->pet.fields[9];
            if (pet->work_858 != 0) {
                rider = cg_character_pool_get(characters, pet->work_85c);
                if (rider != NULL && (rider->state.integers[0] != 1 || !rider->status_valid)) return 0;
            }
        } else {
            enemy = cg_battle_enemy_get(enemies, number);
            if (enemy == NULL || enemy->state.integers[0] != 2 ||
                !cg_battle_enemy_status_read(enemies, number, &actor)) return 0;
            hp = &enemy->state.integers[9];
        }
    }
    if (!cg_battle_heal_percent_amount(base, bonus, *hp, actor.maximum_hp, rider != NULL,
                                        rider == NULL ? 0 : pet->work_864, random, random_context,
                                        amount, &after)) return 0;
    *hp = after;
    if (rider != NULL &&
        !cg_character_pet_split_riding_resource(pet, &rider->state, &rider->status, 0)) return 0;
    return 1;
}

int cg_battle_heal_revive_amount(int mode, int32_t base, int32_t bonus, int32_t current_hp,
                                int32_t maximum_hp, int32_t recovery, const cg_battle_effects *effects,
                                cg_enemy_ai_random random, void *random_context,
                                int32_t *display_hp, int32_t *after)
{
    int32_t value;
    int low;
    int high;
    double effective;

    if (display_hp == NULL || after == NULL) return 0;
    if (mode == 1 || mode == 2) {
        value = integer((double)(mode == 1 ? current_hp : maximum_hp) * 1e-05 * (double)base);
        value = signed_value((uint32_t)value + (uint32_t)bonus);
    } else if (mode == 3) {
        effective = heal_effective_recovery(recovery, effects);
        value = integer(effective * 0.01 * (double)base);
        value = signed_value((uint32_t)value + (uint32_t)bonus);
    } else if (base == 0) value = bonus == 0 ? maximum_hp : bonus;
    else {
        low = integer((double)base * 0.9);
        high = integer((double)base * 1.1);
        if (!heal_draw(random, random_context, low, high, &value)) return 0;
        value = signed_value((uint32_t)value + (uint32_t)bonus);
    }
    if (value < 1) value = 1;
    *display_hp = signed_value((uint32_t)current_hp + (uint32_t)value);
    *after = maximum_hp < *display_hp ? maximum_hp : *display_hp;
    return 1;
}

int cg_battle_heal_revive_target(cg_character_pool *characters, cg_battle_enemy_store *enemies,
                                int number, int mode, int32_t base, int32_t bonus,
                                const cg_battle_effects *effects, cg_enemy_ai_random random,
                                void *random_context, cg_battle_revive_result *result)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    cg_battle_status_actor actor;
    int32_t *hp;
    uint32_t *flags;
    int local = 1;

    if (characters == NULL || result == NULL) return -1;
    memset(result, 0, sizeof(*result));
    owner = cg_character_pool_get(characters, number);
    if (owner != NULL && owner->state.integers[0] == 1) {
        hp = &owner->state.integers[9];
        flags = &owner->state.data_flags;
    } else {
        pet = cg_character_pool_pet_by_number(characters, number);
        if (pet != NULL && pet->pet.fields[0] == 3) {
            hp = &pet->pet.fields[9];
            flags = &pet->pet.data_flags;
        } else {
            enemy = cg_battle_enemy_get(enemies, number);
            if (enemy == NULL || (enemy->state.integers[0] != 2 && enemy->state.integers[0] != 70)) return -1;
            hp = &enemy->state.integers[9];
            flags = &enemy->state.data_flags;
            local = 0;
        }
    }
    if ((*flags & 1u) == 0) return 0;
    if (!(local ? cg_battle_status_character_read(characters, number, &actor) :
                    cg_battle_enemy_status_read(enemies, number, &actor)) ||
        !cg_battle_heal_revive_amount(mode, base, bonus, *hp, actor.maximum_hp, actor.recovery, effects,
                                        random, random_context, &result->display_hp, &result->hp)) return -1;
    *hp = result->hp;
    *flags &= ~UINT32_C(1);
    result->flags = UINT32_C(0x80000);
    return 1;
}

int cg_battle_heal_revive_soul(cg_character_pool *characters, int number, int *restored)
{
    cg_character_runtime *owner;

    if (characters == NULL || restored == NULL) return -1;
    *restored = 0;
    owner = cg_character_pool_get(characters, number);
    if (owner == NULL || owner->state.integers[0] != 1 || (owner->work_6bc & UINT32_C(0x1000)) != 0) return 0;
    if (owner->state.integers[254] > 0 && (owner->work_6bc & UINT32_C(0x4000)) != 0) {
        if ((owner->work_6bc & UINT32_C(0x800)) != 0) owner->state.integers[254] = 5;
        else {
            --owner->state.integers[254];
            *restored = 1;
        }
    }
    owner->work_6bc &= ~UINT32_C(0x4000);
    return 1;
}

int cg_battle_heal_revive_credit(int caster, int target, const cg_battle_runtime *battle,
                                cg_battle_enemy_store *enemies, const cg_battle_skill_context *skills,
                                float loyalty_job_rate)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    int32_t *values;

    if (battle == NULL || skills == NULL || skills->actors == NULL) return 0;
    if (battle->work_18 != 0 || battle->type != 1) return 1;
    pet = cg_character_pool_pet_by_number(skills->actors->characters, target);
    if (pet == NULL || pet->pet.fields[0] != 3) return 1;
    if (!cg_battle_skill_pet_loyalty(target, 100, loyalty_job_rate, skills)) return 0;
    owner = cg_character_pool_get(skills->actors->characters, caster);
    if (owner != NULL && owner->state.integers[0] == 1) values = owner->state.integers;
    else {
        pet = cg_character_pool_pet_by_number(skills->actors->characters, caster);
        if (pet != NULL && pet->pet.fields[0] == 3) values = pet->pet.fields;
        else {
            enemy = cg_battle_enemy_get(enemies, caster);
            if (enemy == NULL || (enemy->state.integers[0] != 2 && enemy->state.integers[0] != 70)) return 0;
            values = enemy->state.integers;
        }
    }
    values[66] = signed_value((uint32_t)values[66] + 1u);
    if (values[0] == 1) values[74] = signed_value((uint32_t)values[74] + 1u);
    return 1;
}

int cg_battle_heal_random_revive_amount(int32_t maximum_hp, uint32_t (*random)(void *context),
                                          void *context, int32_t *amount)
{
    uint64_t product;
    volatile float rate;
    volatile float value;
    int32_t result;

    if (random == NULL || amount == NULL) return 0;
    do {
        product = (uint64_t)random(context) * 11u;
    } while ((uint32_t)product < 4u);
    rate = (float)((double)((int)(product >> 32) + 20) * 0.01);
    value = rate * (float)maximum_hp;
    result = integer(value);
    *amount = result < 1 ? 1 : result;
    return 1;
}

int cg_battle_heal_random_revive_credit(int caster, int target_kind, const cg_battle_runtime *battle,
                                          cg_battle_enemy_store *enemies, const cg_battle_skill_context *skills)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    int32_t *values;

    if (battle == NULL || skills == NULL || skills->actors == NULL) return 0;
    if (battle->work_18 != 0 || battle->type != 1 || target_kind != 3) return 1;
    owner = cg_character_pool_get(skills->actors->characters, caster);
    if (owner != NULL) values = owner->state.integers;
    else {
        pet = cg_character_pool_pet_by_number(skills->actors->characters, caster);
        if (pet != NULL) values = pet->pet.fields;
        else {
            enemy = cg_battle_enemy_get(enemies, caster);
            if (enemy == NULL) return 0;
            values = enemy->state.integers;
        }
    }
    values[66] = signed_value((uint32_t)values[66] + 1u);
    if (values[0] == 1) values[74] = signed_value((uint32_t)values[74] + 1u);
    return 1;
}

int32_t cg_battle_heal_apply(int32_t current, int32_t maximum, int32_t amount)
{
    int32_t value;

    if (amount < 0) amount = 0;
    value = signed_value((uint32_t)current + (uint32_t)amount);
    return value > maximum ? maximum : value;
}

int cg_battle_heal_allowed(int caster, int target, cg_battle_runtime *battle,
                            const cg_battle_barrier_context *barriers, const char *name,
                            const char *blocked_format, cg_battle_output *output)
{
    cg_battle_character_view view;
    cg_battle_barrier_context access;
    int result;

    if (battle == NULL || barriers == NULL || output == NULL ||
        cg_battle_character_read(barriers->characters, caster, &view) != 1) return -1;
    if ((battle->magic_flags & UINT32_C(0x10)) != 0 && battle->magic_duration > 0) {
        if (name == NULL) return -1;
        if (cg_battle_output_append_text(output, "FF|") < 0 ||
            cg_battle_output_append_text(output, "CHT|14|4|3|0|") < 0 ||
            cg_battle_output_append(output, blocked_format == NULL ?
                cg_localized_message_get(NULL, 740) : blocked_format, name) < 0) return -1;
        return 0;
    }
    access = *barriers;
    access.sides = battle->barriers;
    result = cg_battle_barrier_check(&access, caster, target);
    return result < 0 ? -1 : result == 0;
}

int cg_battle_heal_credit(int target, const cg_battle_heal_credit_context *context)
{
    cg_character_pool *pool;
    cg_character_runtime *caster;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;

    if (context == NULL || context->battle == NULL) return 0;
    if (context->battle->type != 1) return 1;
    if (context->skills == NULL || context->skills->actors == NULL) return 0;
    pool = context->skills->actors->characters;
    caster = cg_character_pool_get(pool, context->caster);
    if (caster == NULL || caster->state.integers[0] != 1) return 1;
    owner = cg_character_pool_get(pool, target);
    if (owner != NULL && owner->state.integers[0] == 1) {
        if (owner->state.integers[8] < caster->state.integers[8])
            caster->state.integers[66] = signed_value((uint32_t)caster->state.integers[66] + 1u);
        return 1;
    }
    pet = cg_character_pool_pet_by_number(pool, target);
    if (pet == NULL || pet->pet.fields[0] != 3) return 1;
    caster->state.integers[75] = signed_value((uint32_t)caster->state.integers[75] + 1u);
    if ((pet->work_6bc & UINT32_C(0x20)) == 0) {
        if (!cg_battle_skill_pet_loyalty(target, 10, context->loyalty_job_rate, context->skills)) return 0;
        pet->work_6bc |= UINT32_C(0x20);
    }
    return 1;
}

int cg_battle_heal_target(int number, int skill, int resource, int32_t base, int32_t bonus,
                            const cg_battle_effects *effects, cg_battle_heal_context *context,
                            const cg_battle_heal_access *access, int32_t *amount, uint32_t *flags)
{
    cg_battle_status_actor actor;
    cg_character_pet_slot *pet;
    cg_character_runtime *rider;
    int local;

    if (access == NULL) return 0;
    local = cg_battle_status_character_read(access->characters, number, &actor);
    if (!local && (access->read == NULL || access->write == NULL ||
                    !access->read(access->context, number, &actor))) return 0;
    if (!cg_battle_heal_amount(skill, resource, base, bonus, actor.type_state, actor.recovery, effects,
                                context, amount, flags)) return 0;
    if (resource == 1) actor.fp = cg_battle_heal_apply(actor.fp, actor.maximum_fp, *amount);
    else actor.hp = cg_battle_heal_apply(actor.hp, actor.maximum_hp, *amount);
    if (!local) return access->write(access->context, &actor);
    if (!cg_battle_status_character_write(access->characters, &actor)) return 0;
    if (actor.riding) {
        pet = cg_character_pool_pet_by_number(access->characters, number);
        rider = pet == NULL || pet->work_858 == 0 ? NULL :
                    cg_character_pool_get(access->characters, pet->work_85c);
        if (rider == NULL || !rider->status_valid ||
            !cg_character_pet_split_riding_resource(pet, &rider->state, &rider->status, resource == 1)) return 0;
    }
    return 1;
}

int cg_battle_heal_group(const int positions[21], int skill, int resource, int32_t base, int32_t bonus,
                            const cg_battle_target_context *targets, cg_battle_heal_context *context,
                            const cg_battle_heal_access *access, cg_battle_output *output)
{
    cg_battle_character_view view;
    cg_battle_effects effects;
    const cg_battle_effects *active;
    int32_t amount;
    uint32_t flags;
    int count;
    int number;
    int slot;
    int side;
    int processed = 0;
    int i;

    if (positions == NULL || targets == NULL || targets->roster == NULL || context == NULL ||
        access == NULL || output == NULL || targets->characters == NULL ||
        targets->characters->characters != access->characters) return -1;
    if (resource != 1 && (skill || context->credit != NULL) &&
        (context->credit == NULL || context->credit->battle == NULL || context->credit->skills == NULL ||
         context->credit->skills->actors == NULL ||
         context->credit->skills->actors->characters != access->characters)) return -1;
    for (count = 0; count < 21 && positions[count] != -1; ++count) {}
    if (count > 20) return -1;
    context->rate = 100;
    for (i = 0; i < count; ++i) {
        number = cg_battle_roster_character(targets->roster, positions[i], targets->characters);
        if (cg_battle_character_read(targets->characters, number, &view) != 1) continue;
        slot = cg_battle_roster_slot(targets->roster, number, targets->characters);
        active = NULL;
        if (slot >= 0 && slot < 10) {
            const cg_battle_entry *entry;
            int index;

            side = positions[i] >= 10;
            entry = &targets->roster->entries[side][slot];
            if (view.kind == 1 || view.kind == 3) {
                const cg_character_runtime *owner = cg_character_pool_get(access->characters, number);
                const cg_character_pet_slot *pet = cg_character_pool_pet_by_number(access->characters, number);
                const cg_battle_entry *cached = view.kind == 1 ?
                    (owner == NULL ? NULL : owner->work_820) : (pet == NULL ? NULL : pet->work_820);

                entry = NULL;
                for (index = 0; index < 11; ++index) {
                    if (cached == &targets->roster->entries[side][index]) {
                        entry = cached;
                        break;
                    }
                }
            }
            if (entry != NULL) {
                cg_battle_entry_effects(entry, &effects);
                active = &effects;
            }
        }
        else if (slot == 50 || slot == 51) {
            cg_battle_entry_effects(&targets->roster->entries[slot - 50][10], &effects);
            active = &effects;
        }
        if (!cg_battle_heal_target(number, skill, resource, base, bonus, active, context, access,
                                    &amount, &flags)) return -1;
        if (resource != 1 &&
            (skill || (context->credit != NULL && context->credit->battle->work_18 == 0 && view.kind == 3)) &&
            !cg_battle_heal_credit(number, context->credit)) return -1;
        if (access->healed != NULL) access->healed(access->healed_context, number, resource, amount);
        if (skill) cg_battle_output_append(output, "%X|f%X|d%X|", (unsigned)positions[i],
                                            (unsigned)flags, (unsigned)amount);
        else cg_battle_output_append(output, "%X|d%X|", (unsigned)positions[i], (unsigned)amount);
        ++processed;
    }
    return processed;
}
