#include "battle_skill.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    const cg_battle_skill_suit_command_context *access;
    cg_battle_skill_command_handler handler;
    int index;
} suit_command_binding;

static int suit_command_available(void *context, const cg_tech_record *tech)
{
    suit_command_binding *binding = context;

    binding->index = (int)(tech - binding->access->skills->techs->entries);
    binding->handler = binding->access->handler(binding->access->context, binding->index);
    return binding->handler != NULL;
}

static int suit_command_invoke(void *context, cg_character_runtime *owner, const cg_tech_record *tech, int target)
{
    suit_command_binding *binding = context;

    (void)tech;
    return binding->handler(binding->access->context, owner->number, -1, -1, target, binding->index, 0);
}

static int suit_command_random(void *context, int minimum, int maximum)
{
    suit_command_binding *binding = context;
    const cg_battle_skill_context *skills = binding->access->skills;

    return skills->random(skills->random_context, minimum, maximum);
}

int cg_battle_skill_suit_command(void *context, int character, int tech, int target)
{
    const cg_battle_skill_suit_command_context *access = context;
    const cg_battle_skill_context *skills;
    cg_character_runtime *owner;
    cg_character_suit_skill_context suit = {0};
    suit_command_binding binding;

    if (access == NULL || access->skills == NULL || access->handler == NULL || access->maximum_grade < 0) return -1;
    skills = access->skills;
    if (skills->actors == NULL || skills->skills == NULL || skills->techs == NULL || skills->suits == NULL ||
        skills->random == NULL || (skills->skills->count != 0 && skills->skills->entries == NULL) ||
        (skills->techs->count != 0 && skills->techs->entries == NULL) ||
        (skills->suits->count != 0 && skills->suits->entries == NULL) || skills->techs->count > INT32_MAX ||
        skills->suits->count > INT32_MAX) return -1;
    owner = cg_character_pool_get(skills->actors->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    binding.access = access;
    binding.handler = NULL;
    binding.index = -1;
    suit.skills = skills->skills;
    suit.techs = skills->techs;
    suit.suits = skills->suits;
    suit.tech_limit = access->maximum_grade;
    suit.random = suit_command_random;
    suit.available = suit_command_available;
    suit.invoke = suit_command_invoke;
    suit.context = &binding;
    return cg_character_pool_try_suit_skill(skills->actors->characters, character, tech, target, &suit);
}

int cg_battle_skill_pet_experience_bonus(int number, int pet_slot, const cg_battle_skill_context *context)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_character_skill_option_context options = {0};
    const cg_tech_record *tech;
    const char *marker;
    volatile float rate_float;
    volatile float amount;
    volatile double bonus;
    size_t slot;
    size_t level;
    int32_t effective_level;
    int32_t required;
    int32_t rate;
    uint32_t raw;
    int parsed;
    int limit;
    int selected;
    int index;

    if (context == NULL || context->actors == NULL || context->skills == NULL || context->jobs == NULL ||
        context->techs == NULL || (context->techs->count != 0 && context->techs->entries == NULL) ||
        pet_slot < 0 || pet_slot >= 5) return -1;
    owner = cg_character_pool_get(context->actors->characters, number);
    pet = cg_character_pool_pet(context->actors->characters, number, 0, pet_slot);
    if (owner == NULL || owner->state.integers[0] != 1 || pet == NULL) return -1;
    if (pet->work_778 <= 0) return 0;
    if ((owner->skill_count != 0 && owner->skills == NULL) ||
        (owner->tech_limit != 0 && owner->skill_count > SIZE_MAX / owner->tech_limit)) return -1;
    for (slot = 0; slot < owner->skill_count; ++slot) {
        if (owner->skills[slot].id == 70) break;
    }
    if (slot == owner->skill_count) return 0;
    if (owner->skill_tech_counts == NULL) return -1;
    level = owner->skill_tech_counts[slot];
    if (level > owner->tech_limit || (level != 0 && owner->skill_techs == NULL)) return -1;
    limit = cg_skill_job_limit(context->skills, context->jobs, 70, owner->state.integers[50]);
    effective_level = owner->state.integers[8] < owner->level_limit ? owner->state.integers[8] : owner->level_limit;
    while (level != 0) {
        --level;
        index = cg_tech_find_index(context->techs, owner->skill_techs[slot * owner->tech_limit + level]);
        if (index < 0) continue;
        tech = &context->techs->entries[index];
        raw = ((uint32_t)tech->fields[3] * 5u - 5u) * 2u;
        required = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
        if (tech->fields[3] > limit || required > effective_level || tech->fields[2] != 70) continue;
        if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL || owner->active_suit_count > 16) return -1;
        parsed = 1;
        marker = strstr((const char *)tech->text[2], "AR:");
        if (marker != NULL) sscanf(marker + 3, "%d", &parsed);
        options.suits = context->suits;
        options.active = owner->active_suits;
        options.count = owner->active_suit_count;
        options.random = context->random;
        options.context = context->random_context;
        if (!cg_character_skill_option_value(&owner->state, tech, "AR:", parsed, &options, &rate, &selected)) return -1;
        if (selected >= 0) owner->work_a94 = selected;
        rate_float = (float)rate;
        bonus = (double)rate_float * 0.01;
        bonus = bonus * (double)pet->work_778;
        amount = (float)bonus;
        amount = amount + (float)pet->work_778;
        pet->work_778 = amount >= -2147483648.0 && amount < 2147483648.0 ? (int32_t)amount : INT32_MIN;
        return 1;
    }
    return 0;
}

static int seal_eligible(int id, int kind, const cg_battle_skill_context *context)
{
    int index;

    if (kind == 1) {
        if (id == -1 || (uint32_t)id - 73u <= 1u) return 0;
    }
    else {
        index = cg_tech_find_index(context->techs, id);
        if (index < 0) return 0;
        id = context->techs->entries[index].fields[2];
        if (id == -1) return 0;
    }
    index = cg_skill_find_index(context->skills, id);
    return index >= 0 && ((uint32_t)context->skills->entries[index].fields[2] & ~UINT32_C(2)) == 1;
}

int cg_battle_skill_select_sealed(int character, int kind, const int32_t nonplayer_techs[10],
                                    const cg_enemy_ai *tactics, const cg_battle_skill_context *context,
                                    uint32_t *sealed)
{
    cg_character_runtime *owner = NULL;
    size_t count;
    size_t slot;
    size_t eligible = 0;
    size_t remaining;
    uint32_t bit;
    int countdown;
    int steps;
    int id;

    if (sealed == NULL) return -1;
    *sealed = 0;
    if (context == NULL || context->random == NULL) return -1;
    if (kind != 1 && kind != 3) {
        if (tactics == NULL) return -1;
        for (slot = 1; slot <= 10; ++slot) eligible += tactics->fields[slot] != -1;
        if (eligible == 0) return 0;
        countdown = context->random(context->random_context, 1, 20);
        if (countdown < 1 || countdown > 20) return -1;
        slot = 1;
        for (steps = 201; steps > 0; --steps) {
            if (tactics->fields[slot] != -1 && --countdown == 0) {
                *sealed = (uint32_t)slot;
                return 1;
            }
            slot = slot == 10 ? 1 : slot + 1;
        }
        return 0;
    }
    if (context->skills == NULL || context->techs == NULL ||
        (context->skills->count != 0 && context->skills->entries == NULL) ||
        (context->techs->count != 0 && context->techs->entries == NULL)) return -1;
    if (kind == 1) {
        if (context->actors == NULL) return -1;
        owner = cg_character_pool_get(context->actors->characters, character);
        if (owner == NULL || owner->state.integers[0] != 1 ||
            (owner->skill_count != 0 && owner->skills == NULL)) return -1;
        count = owner->skill_count;
    }
    else {
        if (nonplayer_techs == NULL) return -1;
        count = 10;
    }
    for (slot = 0; slot < count; ++slot) {
        id = owner == NULL ? nonplayer_techs[slot] : owner->skills[slot].id;
        eligible += seal_eligible(id, kind, context);
    }
    if (eligible == 0) return 0;
    remaining = eligible == 1 ? 1 : eligible / 2;
    countdown = context->random(context->random_context, 1, 20);
    if (countdown < 1 || countdown > 20) return -1;
    slot = 0;
    for (steps = 301; steps > 0; --steps) {
        id = owner == NULL ? nonplayer_techs[slot] : owner->skills[slot].id;
        bit = UINT32_C(1) << (slot & 31u);
        if (seal_eligible(id, kind, context) && (*sealed & bit) == 0 && --countdown == 0) {
            *sealed |= bit;
            countdown = context->random(context->random_context, 1, 20);
            if (countdown < 1 || countdown > 20) return -1;
            if (--remaining == 0) return 1;
        }
        slot = slot + 1 == count ? 0 : slot + 1;
    }
    return *sealed != 0;
}

static int cancel_sealed(int character, int kind, const int32_t nonplayer_techs[10],
                            uint32_t sealed, const cg_battle_skill_context *context, int pay,
                            cg_battle_runtime *battle, const cg_battle_skill_experience_context *experience)
{
    cg_battle_actor_state state;
    cg_character_runtime *owner = NULL;
    size_t count;
    size_t slot;
    int current;
    int index;
    int skill;

    if (context == NULL || context->actors == NULL || context->techs == NULL ||
        (context->techs->count != 0 && context->techs->entries == NULL)) return -1;
    if (kind != 1 && kind != 3) return 0;
    if (cg_battle_actor_read(context->actors, character, &state) != 1) return -1;
    index = cg_tech_find_index(context->techs, state.tech[0]);
    current = index < 0 ? -1 : context->techs->entries[index].fields[2];
    if (kind == 1) {
        owner = cg_character_pool_get(context->actors->characters, character);
        if (owner == NULL || owner->state.integers[0] != 1 ||
            (owner->skill_count != 0 && owner->skills == NULL)) return -1;
        count = owner->skill_count;
    }
    else {
        if (nonplayer_techs == NULL) return -1;
        count = 10;
    }
    for (slot = 0; slot < count; ++slot) {
        if ((sealed & (UINT32_C(1) << (slot & 31u))) == 0) continue;
        if (owner != NULL) skill = owner->skills[slot].id;
        else {
            index = cg_tech_find_index(context->techs, nonplayer_techs[slot]);
            skill = index < 0 ? -1 : context->techs->entries[index].fields[2];
        }
        if (skill != current) continue;
        if (pay && kind == 1 && current == 98) {
            if (battle == NULL || cg_battle_skill_use(battle, character, context, experience) < 0 ||
                cg_battle_actor_read(context->actors, character, &state) != 1) return -1;
        }
        state.tech[0] = -1;
        state.action[0] = 0;
        state.target[0] = -1;
        return cg_battle_actor_write(context->actors, character, &state) == 1 ? 1 : -1;
    }
    return 0;
}

int cg_battle_skill_cancel_sealed(int character, int kind, const int32_t nonplayer_techs[10],
                                    uint32_t sealed, const cg_battle_skill_context *context)
{
    return cancel_sealed(character, kind, nonplayer_techs, sealed, context, 0, NULL, NULL);
}

int cg_battle_skill_cancel_sealed_paid(int character, int kind, const int32_t nonplayer_techs[10],
                                         uint32_t sealed, const cg_battle_skill_context *context,
                                         cg_battle_runtime *battle, const cg_battle_skill_experience_context *experience)
{
    return cancel_sealed(character, kind, nonplayer_techs, sealed, context, 1, battle, experience);
}

static int resistance_tech(int id, int ailment, int limit, cg_character_runtime *owner,
                            int32_t *scratch, const cg_battle_skill_context *context,
                            cg_battle_skill_resistance_result *result)
{
    static const char *keys[] = {"PO:", "SL:", "ST:", "YO:", "CN:", "AA:"};
    cg_character_skill_option_context options = {0};
    const cg_tech_record *tech;
    const char *marker;
    const char *text;
    int index = cg_tech_find_index(context->techs, id);
    int selected;
    int parsed;
    int i;

    if (index < 0) return 0;
    tech = context->techs->entries + index;
    if (owner != NULL && tech->fields[3] > limit) return 0;
    if (tech->fields[2] != ailment + 13 && !(index < 3 && tech->handler_type == 8001)) return 0;
    if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return -1;
    text = (const char *)tech->text[2];
    marker = strstr(text, keys[ailment]);
    if (marker == NULL && tech->fields[2] != ailment + 13) return 0;
    if (owner != NULL) {
        options.suits = context->suits;
        options.active = owner->active_suits;
        options.count = owner->active_suit_count;
        options.random = context->random;
        options.context = context->random_context;
    }
    for (i = 0; i < 2; ++i) {
        const char *key = i == 0 ? keys[ailment] : "AC:";
        int32_t value;

        if (i != 0) marker = strstr(text, key);
        if (marker == NULL) continue;
        parsed = *scratch;
        sscanf(marker + 3, "%d", &parsed);
        *scratch = parsed;
        value = *scratch;
        if (owner != NULL) {
            if (!cg_character_skill_option_value(&owner->state, tech, key, value,
                                                    &options, &value, &selected)) return -1;
            if (selected >= 0) owner->work_a94 = selected;
            if (i == 0) *scratch = value;
        }
        if (i == 0) result->resistance = value;
        else result->duration_percent = value;
    }
    return 1;
}

int cg_battle_skill_status_resistance(int character, int ailment,
                                        const int32_t nonplayer_techs[10], int32_t *scratch,
                                        const cg_battle_skill_context *context,
                                        cg_battle_skill_resistance_result *result)
{
    cg_character_runtime *owner;
    size_t slot;
    size_t level;
    int limit;
    int found;

    if (result == NULL) return -1;
    memset(result, 0, sizeof(*result));
    if (ailment < 0 || ailment >= 6 || scratch == NULL || context == NULL ||
        context->actors == NULL || context->techs == NULL ||
        (context->techs->count != 0 && context->techs->entries == NULL)) return -1;
    owner = cg_character_pool_get(context->actors->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) {
        if (nonplayer_techs == NULL) return -1;
        for (slot = 10; slot != 0; ) {
            --slot;
            found = resistance_tech(nonplayer_techs[slot], ailment, 0, NULL, scratch, context, result);
            if (found != 0) {
                if (found > 0) result->slot = (int)slot;
                return found;
            }
        }
        return 0;
    }
    if (context->skills == NULL || context->jobs == NULL || owner->active_suit_count > 16 ||
        owner->skill_count > INT_MAX ||
        (owner->skill_count != 0 && (owner->skills == NULL || owner->skill_tech_counts == NULL)) ||
        (owner->tech_limit != 0 && owner->skill_count > SIZE_MAX / owner->tech_limit)) return -1;
    for (slot = 0; slot < owner->skill_count; ++slot) {
        level = owner->skill_tech_counts[slot];
        if (level > owner->tech_limit || (level != 0 && owner->skill_techs == NULL)) return -1;
        limit = cg_skill_job_limit(context->skills, context->jobs, owner->skills[slot].id,
                                    owner->state.integers[50]);
        while (level != 0) {
            --level;
            found = resistance_tech(owner->skill_techs[slot * owner->tech_limit + level],
                                        ailment, limit, owner, scratch, context, result);
            if (found != 0) {
                if (found > 0) result->slot = (int)slot;
                return found;
            }
        }
    }
    return 0;
}

int cg_battle_skill_option(int character, const char *key, int32_t fallback,
                            const cg_battle_skill_context *context, int32_t *value)
{
    cg_battle_actor_state state;
    cg_character_runtime *owner;
    cg_character_skill_option_context options = {0};
    const cg_tech_record *tech;
    const char *marker;
    int index;
    int selected;

    if (context == NULL || context->actors == NULL || context->techs == NULL || key == NULL || value == NULL ||
        (context->techs->count != 0 && context->techs->entries == NULL) ||
        cg_battle_actor_read(context->actors, character, &state) != 1) return 0;
    *value = fallback;
    index = cg_tech_find_index(context->techs, state.tech[0]);
    if (index < 0) return 1;
    tech = context->techs->entries + index;
    if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return 0;
    marker = strstr((const char *)tech->text[2], key);
    if (marker != NULL) sscanf(marker + strlen(key), "%d", value);
    owner = cg_character_pool_get(context->actors->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return 1;
    if (owner->active_suit_count > 16) return 0;
    options.suits = context->suits;
    options.active = owner->active_suits;
    options.count = owner->active_suit_count;
    options.random = context->random;
    options.context = context->random_context;
    if (!cg_character_skill_option_value(&owner->state, tech, key, *value, &options, value, &selected)) return 0;
    if (selected >= 0) owner->work_a94 = selected;
    return 1;
}

int cg_battle_skill_damage_rate(int character, const char *option,
                                const cg_battle_skill_context *context, int32_t *rate)
{
    cg_battle_actor_state state;
    cg_character_runtime *owner;
    cg_character_skill_option_context options = {0};
    const cg_tech_record *tech;
    const char *marker;
    const char *key = option == NULL ? "DD:" : option;
    int index;
    int selected;
    int32_t value = 0;

    if (context == NULL || rate == NULL || context->actors == NULL || context->techs == NULL ||
        (context->techs->count != 0 && context->techs->entries == NULL) ||
        cg_battle_actor_read(context->actors, character, &state) != 1) return 0;
    if (state.action[0] == 9 || state.tech[0] < 0) {
        *rate = option == NULL ? -1 : 0;
        return 1;
    }
    *rate = 0;
    index = cg_tech_find_index(context->techs, state.tech[0]);
    if (index < 0) return 1;
    tech = context->techs->entries + index;
    if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return 0;
    marker = strstr((const char *)tech->text[2], key);
    if (marker == NULL && option == NULL) return 1;
    if (marker != NULL) sscanf(marker + strlen(key), "%d", &value);
    owner = cg_character_pool_get(context->actors->characters, character);
    if (owner != NULL && owner->state.integers[0] == 1) {
        if (owner->active_suit_count > 16) return 0;
        options.suits = context->suits;
        options.active = owner->active_suits;
        options.count = owner->active_suit_count;
        options.random = context->random;
        options.context = context->random_context;
        if (!cg_character_skill_option_value(&owner->state, tech, key, value, &options, &value, &selected)) return 0;
        if (selected >= 0) owner->work_a94 = selected;
    }
    *rate = value;
    return 1;
}

int cg_battle_skill_pet_loyalty(int number, int32_t amount, float job_rate,
                                const cg_battle_skill_context *context)
{
    cg_character_pet_slot *pet;
    cg_character_runtime *owner;
    cg_character_pet_loyalty_context loyalty = {0};
    size_t slot;

    if (context == NULL || context->actors == NULL) return 0;
    pet = cg_character_pool_pet_by_number(context->actors->characters, number);
    if (pet == NULL || pet->pet.fields[0] != 3) return 0;
    owner = cg_character_pool_get(context->actors->characters, pet->owner_number);
    if (owner == NULL) return cg_character_pet_adjust_loyalty(&pet->pet, NULL, NULL, amount);
    if (owner->state.integers[0] != 1 ||
        (owner->skill_count != 0 && (owner->skills == NULL || owner->skill_tech_counts == NULL)) ||
        (owner->tech_limit != 0 && owner->skill_count > SIZE_MAX / owner->tech_limit)) return 0;
    loyalty.skills = context->skills;
    loyalty.jobs = context->jobs;
    loyalty.techs = context->techs;
    loyalty.level_limit = owner->level_limit;
    loyalty.job_rate = job_rate;
    for (slot = 0; slot < owner->skill_count; ++slot) {
        if (owner->skills[slot].id != 71) continue;
        loyalty.owner_has_skill = 1;
        loyalty.owner_tech_count = owner->skill_tech_counts[slot];
        if (loyalty.owner_tech_count > owner->tech_limit ||
            (loyalty.owner_tech_count != 0 && owner->skill_techs == NULL)) return 0;
        if (loyalty.owner_tech_count != 0) loyalty.owner_techs = owner->skill_techs + slot * owner->tech_limit;
        break;
    }
    return cg_character_pet_adjust_loyalty(&pet->pet, &owner->state, &loyalty, amount);
}

static int pet_rate(cg_character_runtime *owner, const cg_battle_skill_context *context, int32_t *rate)
{
    cg_character_skill_option_context options = {0};
    const int32_t *techs;
    size_t count;
    size_t slot;
    int selected;

    *rate = 1000;
    if (owner == NULL) return 1;
    if (owner->state.integers[0] != 1 || (owner->skill_count != 0 && owner->skills == NULL)) return 0;
    for (slot = 0; slot < owner->skill_count; ++slot) {
        if (owner->skills[slot].id == 71) break;
    }
    if (slot == owner->skill_count) return 1;
    if (owner->skill_tech_counts == NULL) return 0;
    count = owner->skill_tech_counts[slot];
    if (count == 0) return 1;
    if (count > owner->tech_limit || owner->skill_count > SIZE_MAX / owner->tech_limit ||
        owner->active_suit_count > 16 || owner->skill_techs == NULL || context->skills == NULL ||
        context->jobs == NULL || (context->skills->count != 0 && context->skills->entries == NULL) ||
        (context->jobs->count != 0 && context->jobs->entries == NULL)) return 0;
    techs = owner->skill_techs + slot * owner->tech_limit;
    options.suits = context->suits;
    options.active = owner->active_suits;
    options.count = owner->active_suit_count;
    options.random = context->random;
    options.context = context->random_context;
    if (!cg_character_pet_skill_cost_rate(&owner->state, context->skills, context->jobs, context->techs,
                                            techs, count, owner->level_limit, &options, rate, &selected)) return 0;
    if (selected >= 0) owner->work_a94 = selected;
    return 1;
}

int cg_battle_skill_fp_cost(int character, const cg_battle_skill_context *context, int32_t *cost)
{
    cg_battle_actor_state state;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    int32_t pending;
    int32_t rate;
    int tech;
    int index;
    volatile float product;
    double value;

    if (context == NULL || cost == NULL || context->actors == NULL || context->techs == NULL ||
        (context->techs->count != 0 && context->techs->entries == NULL) ||
        cg_battle_actor_read(context->actors, character, &state) != 1) return 0;
    owner = cg_character_pool_get(context->actors->characters, character);
    pet = cg_character_pool_pet_by_number(context->actors->characters, character);
    if (owner != NULL && owner->state.integers[0] == 1 &&
        (context->skills == NULL || (context->skills->count != 0 && context->skills->entries == NULL))) return 0;
    tech = state.tech[0];
    if (owner != NULL && owner->state.integers[0] == 1 && owner->work_a94 != -1) {
        if (owner->work_a90 > 0) {
            *cost = owner->work_a90;
            return 1;
        }
        if (owner->work_a9c >= 0) tech = owner->work_a9c;
    }
    if (state.state == 2 && state.battle >= 0 && state.fp_cost_cache >= 0) {
        *cost = state.fp_cost_cache;
        return 1;
    }
    if (owner != NULL && owner->state.integers[0] == 1) {
        if (!cg_character_pool_skill_fp_cost(context->actors->characters, character, tech,
                                                context->skills, context->techs, &pending)) return 0;
    }
    else {
        index = cg_tech_find_index(context->techs, tech);
        pending = index < 0 ? -1 : context->techs->entries[index].fields[8];
        if (pet != NULL && pet->pet.fields[0] == 3) {
            owner = cg_character_pool_get(context->actors->characters, pet->owner_number);
            if (!pet_rate(owner, context, &rate)) return 0;
            product = (float)rate * (float)pending;
            value = (double)product * 0.001;
            pending = value >= INT32_MIN && value < 2147483648.0 ? (int32_t)value : INT32_MIN;
        }
    }
    if (state.state == 2 && state.battle >= 0) {
        state.fp_cost_cache = pending;
        if (cg_battle_actor_write(context->actors, character, &state) != 1) return 0;
    }
    *cost = pending;
    return 1;
}

int cg_battle_skill_pay_fp(int character, const cg_battle_skill_context *context)
{
    cg_battle_actor_state state;
    cg_character_runtime *owner;
    cg_character_runtime *rider;
    cg_character_pet_slot *pet;
    int32_t *fp;
    int32_t cost;
    uint32_t raw;
    int32_t remaining;

    if (context == NULL || context->actors == NULL ||
        cg_battle_actor_read(context->actors, character, &state) != 1) return -1;
    owner = cg_character_pool_get(context->actors->characters, character);
    pet = cg_character_pool_pet_by_number(context->actors->characters, character);
    if (state.tech[0] == -1) return 1;
    if (owner != NULL && owner->state.integers[0] == 1) fp = &owner->state.integers[10];
    else if (pet != NULL && pet->pet.fields[0] == 3) fp = &pet->pet.fields[10];
    else return 1;
    if (!cg_battle_skill_fp_cost(character, context, &cost)) return -1;
    if (*fp < cost) return 0;
    if (!cg_battle_skill_fp_cost(character, context, &cost)) return -1;
    raw = (uint32_t)*fp - (uint32_t)cost;
    remaining = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
    *fp = remaining < 0 ? 0 : remaining;
    if (pet != NULL) {
        rider = pet->work_858 == 0 ? NULL : cg_character_pool_get(context->actors->characters, pet->work_85c);
        if (rider != NULL && rider->status_valid &&
            !cg_character_pet_split_riding_resource(pet, &rider->state, &rider->status, 1)) return -1;
    }
    return 1;
}

int cg_battle_skill_use(cg_battle_runtime *battle, int character, const cg_battle_skill_context *skills,
                        const cg_battle_skill_experience_context *experience)
{
    cg_battle_actor_state state;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    int gain_experience;
    int status;

    if (battle == NULL || skills == NULL || skills->actors == NULL ||
        cg_battle_actor_read(skills->actors, character, &state) != 1) return -1;
    owner = cg_character_pool_get(skills->actors->characters, character);
    pet = cg_character_pool_pet_by_number(skills->actors->characters, character);
    if ((owner == NULL || owner->state.integers[0] != 1) && (pet == NULL || pet->pet.fields[0] != 3)) return 1;
    if (state.tech[0] == -1) return 1;
    gain_experience = owner != NULL && owner->state.integers[0] == 1 && battle->type != 2;
    if (gain_experience && (experience == NULL || experience->skills != skills)) return -1;
    status = cg_battle_skill_pay_fp(character, skills);
    if (status != 1) return status;
    return gain_experience ? cg_battle_skill_gain_experience(battle, character, experience) : 1;
}

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

int32_t cg_battle_skill_steal_rate(int32_t skill_level, int32_t item_level, int equipment_bonus)
{
    int32_t difference;
    int32_t divisor;
    int32_t rate = 0;

    if (item_level < 1) return 0;
    if (item_level <= skill_level) {
        difference = signed_value((uint32_t)skill_level - (uint32_t)item_level);
        if (skill_level < difference) difference = skill_level;
        rate = signed_value((uint32_t)difference * 8u + 48u);
        if (rate > 96) rate = 96;
    }
    if (equipment_bonus) {
        if (rate == 0) {
            difference = signed_value((uint32_t)item_level - (uint32_t)skill_level);
            if (difference < 1) difference = 1;
            divisor = item_level < 2 ? 2 : item_level;
            rate = (14 / difference) / (divisor - 1);
            if (rate < 1) rate = 1;
        }
        else {
            if (rate > 88) rate = 88;
            rate = signed_value((uint32_t)rate + 8u);
        }
    }
    return rate;
}

int cg_battle_skill_steal_rate_read(int character, int number,
                                    const cg_battle_skill_context *context, int32_t *rate)
{
    cg_character_runtime *owner;
    cg_character_inventory_entry *target;
    cg_character_inventory_entry *item;
    int index;
    int slot;
    int bonus = 0;

    if (context == NULL || context->actors == NULL || context->techs == NULL || rate == NULL ||
        (context->techs->count != 0 && context->techs->entries == NULL)) return 0;
    owner = cg_character_pool_get(context->actors->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    index = cg_tech_find_index(context->techs, owner->work_6ac);
    target = cg_item_pool_get(cg_character_pool_items(context->actors->characters), number);
    if (index < 0 || target == NULL) return 0;
    if (target->item.fields[11] > 0) {
        for (slot = 0; slot < 8; ++slot) {
            item = cg_character_pool_inventory_item(context->actors->characters, character, 0, slot);
            if (item != NULL && item->runtime_enabled != 0 && item->item.fields[45] == 9 &&
                item->item.fields[65] > 0) {
                bonus = 1;
                break;
            }
        }
    }
    *rate = cg_battle_skill_steal_rate(context->techs->entries[index].fields[3], target->item.fields[11], bonus);
    return 1;
}

static int32_t experience_threshold(const cg_skill_exp_table *table, int group, int level)
{
    int index = cg_skill_exp_find_index(table, group);

    return index < 0 || level < 0 || (size_t)level >= table->level_count ? -1 : table->entries[index].values[level];
}

static int gain_experience(cg_battle_runtime *battle, int character, int escape_slot, int passive,
                            const cg_battle_skill_experience_context *context)
{
    const cg_battle_skill_context *access;
    cg_character_runtime *owner;
    cg_character_skill *runtime;
    const cg_skill_record *skill;
    const cg_tech_record *tech;
    cg_battle_entry *entry;
    cg_battle_character_access characters = {0};
    size_t slot;
    int entry_slot;
    int index;
    int limit;
    int changed = 0;
    int notification_failed = 0;
    int active;
    int32_t previous;
    int32_t scale;
    int32_t divisor;
    int32_t whole;
    int32_t amount;
    double scaled;
    volatile float factor;
    volatile float rate;
    volatile float base;

    if (battle == NULL || context == NULL || context->skills == NULL || context->experience == NULL ||
        context->experience->level_count > 128 ||
        (context->experience->count != 0 && context->experience->entries == NULL) ||
        context->fever_updated == NULL || context->rejected == NULL ||
        (context->updated == NULL && context->notify_updated == NULL)) return -1;
    access = context->skills;
    if (access->actors == NULL || access->techs == NULL || access->skills == NULL || access->jobs == NULL ||
        (access->techs->count != 0 && access->techs->entries == NULL) ||
        (access->skills->count != 0 && access->skills->entries == NULL) ||
        (access->jobs->count != 0 && access->jobs->entries == NULL)) return -1;
    owner = cg_character_pool_get(access->actors->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1 || (escape_slot < 0 && owner->work_6ac == -1) || battle->type == 2 ||
        ((owner->other_flags & 1u) == 0 && (battle->skill_flags & 4u) != 0)) return 1;
    if (escape_slot >= 0 && (passive ? context->passive_gained == NULL : context->escape_gained == NULL)) return -1;
    characters.characters = access->actors->characters;
    entry_slot = cg_battle_roster_slot(&battle->roster, character, &characters);
    if (entry_slot < 0 || entry_slot >= 10 || owner->work_6a0 < 0 || owner->work_6a0 > 1) return -1;
    entry = &battle->roster.entries[owner->work_6a0][entry_slot];
    if (((uint32_t)entry->fields[3] & 4u) != 0) {
        context->rejected(context->context, owner, CG_BATTLE_SKILL_EXPERIENCE_LOCKED);
        return 1;
    }
    if (owner->skill_count != 0 && owner->skills == NULL) return -1;
    tech = NULL;
    if (escape_slot >= 0) {
        slot = (size_t)escape_slot;
        if (slot >= owner->skill_count) return -1;
        index = cg_skill_find_index(access->skills, owner->skills[slot].id);
        if (index < 0) return -1;
        skill = access->skills->entries + index;
    } else {
        index = cg_tech_find_index(access->techs, owner->work_6ac);
        if (index < 0) return 1;
        tech = access->techs->entries + index;
        index = cg_skill_find_index(access->skills, tech->fields[2]);
        if (index < 0) return 1;
        skill = access->skills->entries + index;
        if (skill->fields[15] == 1) return 1;
        for (slot = 0; slot < owner->skill_count; ++slot) {
            if (owner->skills[slot].id == skill->fields[0]) break;
        }
    }
    if (slot == owner->skill_count) {
        context->rejected(context->context, owner, CG_BATTLE_SKILL_EXPERIENCE_MISSING);
        return 1;
    }
    if (slot >= 30 || context->divisors == NULL || (size_t)index >= context->divisor_count) return -1;
    runtime = owner->skills + slot;
    limit = cg_skill_job_limit(access->skills, access->jobs, skill->fields[0], owner->state.integers[50]);
    if (limit <= runtime->level) {
        context->rejected(context->context, owner, CG_BATTLE_SKILL_EXPERIENCE_CAPPED);
        return 1;
    }
    if (escape_slot >= 0) factor = 10.0f;
    else {
        factor = (float)(tech->fields[3] < 1 ? 1 : tech->fields[3]) / (float)(runtime->level < 1 ? 1 : runtime->level);
        factor = factor * 10.0f;
    }
    scale = context->scale < 1 ? 1 : context->scale;
    divisor = context->divisors[index] < 1 ? 1 : context->divisors[index];
    scaled = ((double)skill->fields[11] / 1000.0) * scale;
    whole = scaled >= INT32_MIN && scaled < 2147483648.0 ? (int32_t)scaled : INT32_MIN;
    rate = (float)whole / (float)divisor;
    if (rate < 0.1f) rate = 0.1f;
    if (rate > 1.0f) rate = 1.0f;
    base = factor * rate;
    base = (float)context->base * base;
    previous = owner->fever_deadline;
    if (!cg_character_login_fever(&owner->state, context->current_time, context->fever_hours,
                                    0, &owner->fever_deadline, &active)) return -1;
    if (previous != 0 && owner->fever_deadline == 0) context->fever_updated(context->context, owner);
    if (!cg_character_skill_experience_amount(&owner->state, skill, base, active, &amount)) return -1;
    runtime->experience = signed_value((uint32_t)runtime->experience + (uint32_t)amount);
    owner->work_898 = signed_value((uint32_t)owner->work_898 + (uint32_t)amount);
    entry->fields[11 + slot] = signed_value((uint32_t)entry->fields[11 + slot] + (uint32_t)amount);
    if (escape_slot < 0 || passive) {
        if (context->passive_gained != NULL)
            (void)context->passive_gained(context->passive_context, owner,
                entry->fields[11 + slot], runtime->experience);
    } else if (context->escape_gained(context->escape_context, owner,
        entry->fields[11 + slot], runtime->experience) != 1) {
        notification_failed = 1;
    }
    limit = cg_skill_job_limit(access->skills, access->jobs, skill->fields[0], owner->state.integers[50]);
    if (limit > runtime->level &&
        runtime->experience >= experience_threshold(context->experience, skill->fields[8], runtime->level)) {
        runtime->level = signed_value((uint32_t)runtime->level + 1u);
        owner->state.integers[60] = signed_value((uint32_t)owner->state.integers[60] + 1u);
        if (owner->state.integers[60] > 100) owner->state.integers[60] = 100;
        entry->fields[41] = signed_value((uint32_t)entry->fields[41] | (UINT32_C(1) << slot));
        changed = 1;
    }
    if (limit <= runtime->level) {
        runtime->level = limit;
        runtime->experience = experience_threshold(context->experience, skill->fields[8],
                                                   signed_value((uint32_t)limit - 1u));
    }
    if (changed) {
        cg_battle_character_access characters = {0};

        if (context->updates == NULL || context->update_count == NULL || *context->update_count < 0 ||
            *context->update_count >= 20 || (size_t)*context->update_count >= context->update_capacity) {
            if (!passive) notification_failed = 1;
        } else {
            characters.characters = access->actors->characters;
            context->updates[*context->update_count] = cg_battle_roster_position(&battle->roster, character, &characters);
            ++*context->update_count;
        }
    }
    if (context->notify_updated != NULL &&
        context->notify_updated(context->notify_context, owner, (int)slot, changed) != 1 && !passive)
        notification_failed = 1;
    if (context->updated != NULL) context->updated(context->context, owner, (int)slot, changed);
    return notification_failed ? -1 : 1;
}

int cg_battle_skill_gain_experience(cg_battle_runtime *battle, int character,
                                    const cg_battle_skill_experience_context *context)
{
    return gain_experience(battle, character, -1, 0, context);
}

int cg_battle_skill_escape_experience(cg_battle_runtime *battle, int character, int slot,
                                        const cg_battle_skill_experience_context *context)
{
    if (slot < 0) return -1;
    return gain_experience(battle, character, slot, 0, context);
}

int cg_battle_skill_passive_experience(cg_battle_runtime *battle, int character, int slot,
                                         const cg_battle_skill_experience_context *context)
{
    if (slot < 0) return -1;
    return gain_experience(battle, character, slot, 1, context);
}

int cg_battle_skill_reward_passives(cg_battle_runtime *battle, int character,
                                       const cg_passive_skill_table *passive,
                                       const cg_battle_skill_experience_context *context)
{
    cg_character_runtime *owner;
    cg_battle_character_access characters = {0};
    uint32_t *applied;
    uint32_t skill_bit;
    int entry_slot;
    size_t slot;

    if (battle == NULL || passive == NULL || (passive->count != 0 && passive->ids == NULL) ||
        context == NULL || context->skills == NULL || context->skills->actors == NULL) return -1;
    owner = cg_character_pool_get(context->skills->actors->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1 || owner->skill_count > 30 ||
        (owner->skill_count != 0 && owner->skills == NULL)) return -1;
    characters.characters = context->skills->actors->characters;
    entry_slot = cg_battle_roster_slot(&battle->roster, character, &characters);
    if (owner->work_6a0 < 0 || owner->work_6a0 > 1 || entry_slot < 0 || entry_slot >= 10 ||
        battle->roster.entries[owner->work_6a0][entry_slot].character != character) return -1;
    applied = &battle->settlement_passive_skills[owner->work_6a0][entry_slot];
    for (slot = 0; slot < owner->skill_count; ++slot) {
        skill_bit = UINT32_C(1) << slot;
        if ((*applied & skill_bit) != 0 || !cg_passive_skill_contains(passive, owner->skills[slot].id)) continue;
        if (cg_battle_skill_passive_experience(battle, character, (int)slot, context) != 1) return -1;
        *applied |= skill_bit;
    }
    return 1;
}

static const cg_battle_fame_limit *fame_limit(const cg_battle_fame_context *context, int job)
{
    size_t i;

    for (i = 0; i < context->count; ++i) {
        if (context->limits[i].job == job) return context->limits + i;
    }
    return NULL;
}

int cg_battle_skill_reward_fame(cg_character_runtime *owner, const cg_battle_fame_context *context)
{
    const cg_battle_fame_limit *limit;
    int32_t maximum;
    int32_t remaining;
    int job;

    if (owner == NULL || owner->state.integers[0] != 1 || context == NULL ||
        context->minimum > context->maximum || (context->count != 0 && context->limits == NULL)) return -1;
    job = owner->state.integers[52];
    limit = fame_limit(context, job);
    if (limit == NULL) limit = fame_limit(context, owner->state.integers[50]);
    if (limit != NULL && limit->maximum > 0) maximum = limit->maximum;
    else if ((uint32_t)job - 200u < 170u) maximum = 47999;
    else if ((uint32_t)job - 370u < 80u) maximum = 57999;
    else maximum = (uint32_t)job - 450u < 30u ? 43999 : 160999;
    if (owner->state.integers[78] > 0) {
        if (owner->state.integers[61] > maximum) owner->state.integers[61] = maximum;
        else {
            owner->state.integers[61] = signed_value((uint32_t)owner->state.integers[61] + 10u);
            remaining = owner->state.integers[78] - 10;
            owner->state.integers[78] = remaining < 0 ? 0 : remaining;
        }
    }
    if (owner->state.integers[61] < context->minimum) owner->state.integers[61] = context->minimum;
    if (owner->state.integers[61] > context->maximum) owner->state.integers[61] = context->maximum;
    return 1;
}

static int fame_change(cg_character_runtime *owner, const cg_battle_fame_context *context, int32_t amount)
{
    const cg_battle_fame_limit *limit;
    int32_t maximum;
    int job;

    if (owner == NULL || context == NULL || context->minimum > context->maximum ||
        (context->count != 0 && context->limits == NULL)) return -1;
    if (owner->state.integers[0] != 1 || owner->state.integers[50] == 1) return 1;
    job = owner->state.integers[52];
    limit = fame_limit(context, job);
    if (limit == NULL) limit = fame_limit(context, owner->state.integers[50]);
    if (limit != NULL && limit->maximum > 0) maximum = limit->maximum;
    else if ((uint32_t)job - 200u <= 169u) maximum = 47999;
    else if ((uint32_t)job - 370u <= 79u) maximum = 57999;
    else maximum = (uint32_t)job - 450u < 30u ? 43999 : 160999;
    if (owner->state.integers[78] > 0) {
        if (owner->state.integers[61] > maximum) owner->state.integers[61] = maximum;
        else {
            owner->state.integers[61] = signed_value((uint32_t)owner->state.integers[61] + (uint32_t)amount);
            if (amount > 0) owner->state.integers[78] = owner->state.integers[78] < amount ?
                                                    0 : owner->state.integers[78] - amount;
        }
    }
    if (owner->state.integers[61] < context->minimum) owner->state.integers[61] = context->minimum;
    if (owner->state.integers[61] > context->maximum) owner->state.integers[61] = context->maximum;
    return 1;
}

int cg_battle_skill_finish_fame(cg_battle_runtime *battle, cg_character_runtime *owner,
                                  const cg_battle_fame_context *context)
{
    if (battle == NULL || owner == NULL || owner->state.integers[0] != 1) return -1;
    if ((owner->state.integers[52] != 100 && owner->state.integers[52] != 110) ||
        (owner->state.data_flags & UINT32_C(1)) != 0 || battle->type == 2) return 1;
    return fame_change(owner, context, 10);
}

int cg_battle_skill_attack_fame(cg_battle_runtime *battle, int attacker_position, int target_position,
                                int32_t source_job, const cg_battle_character_access *characters,
                                const cg_battle_fame_context *context, int *accepted)
{
    cg_battle_character_view source;
    cg_battle_character_view target;
    cg_character_runtime *owner;
    int attacker;
    int victim;

    if (battle == NULL || characters == NULL || accepted == NULL) return -1;
    *accepted = 0;
    attacker = cg_battle_roster_character(&battle->roster, attacker_position, characters);
    victim = cg_battle_roster_character(&battle->roster, target_position, characters);
    if (cg_battle_character_read(characters, attacker, &source) != 1 ||
        cg_battle_character_read(characters, victim, &target) != 1 ||
        (source.flags & 1u) != 0 || (target.flags & 1u) != 0) return 1;
    if (battle->type == 2 || attacker_position == target_position) {
        *accepted = 1;
        return 1;
    }
    if (source_job == 1) return 1;
    *accepted = 1;
    if (source.kind != 1 || (target.kind != 1 && target.kind != 3)) return 1;
    owner = cg_character_pool_get(characters->characters, attacker);
    return fame_change(owner, context, 0) == 1 ? 1 : -1;
}

int cg_battle_skill_escape_fame(cg_battle_runtime *battle, int position,
                                const cg_battle_character_access *characters, const cg_job_table *jobs,
                                const cg_battle_fame_context *context, int *accepted)
{
    cg_battle_character_view source;
    cg_character_runtime *owner;
    int number;
    int index;

    if (battle == NULL || characters == NULL || accepted == NULL) return -1;
    *accepted = 0;
    number = cg_battle_roster_character(&battle->roster, position, characters);
    if (cg_battle_character_read(characters, number, &source) != 1 || source.kind != 1 ||
        (source.flags & 1u) != 0) return 1;
    if (battle->type == 2) {
        *accepted = 1;
        return 1;
    }
    owner = cg_character_pool_get(characters->characters, number);
    if (owner == NULL) return -1;
    if (owner->state.integers[50] == 1) return 1;
    if (jobs == NULL || (jobs->count != 0 && jobs->entries == NULL)) return -1;
    index = cg_job_find_index(jobs, owner->state.integers[50]);
    if (index < 0) return -1;
    if (jobs->entries[index].fields[1] == 1 && fame_change(owner, context, -10) != 1) return -1;
    *accepted = 1;
    return 1;
}

int cg_battle_skill_capture_fame(cg_battle_runtime *battle, int position, int target,
                                const cg_battle_character_access *characters,
                                const cg_battle_fame_context *context)
{
    cg_battle_character_view source;
    cg_battle_character_view victim;
    cg_character_runtime *owner;
    int number;
    int target_number;

    if (battle == NULL || characters == NULL) return -1;
    number = cg_battle_roster_character(&battle->roster, position, characters);
    target_number = cg_battle_roster_character(&battle->roster, target, characters);
    if (cg_battle_character_read(characters, number, &source) != 1 ||
        cg_battle_character_read(characters, target_number, &victim) != 1) return -1;
    if (source.kind != 1 || (source.flags & 1u) != 0 || (victim.flags & 1u) != 0 ||
        battle->type == 2 || position == target) return 1;
    owner = cg_character_pool_get(characters->characters, number);
    if (owner == NULL) return -1;
    if (owner->state.integers[52] != 90) return 1;
    return fame_change(owner, context, 50);
}

int cg_battle_skill_support_fame(cg_battle_runtime *battle, cg_character_runtime *owner,
                                const cg_battle_fame_context *context)
{
    if (battle == NULL || owner == NULL || context == NULL || context->minimum > context->maximum ||
        (context->count != 0 && context->limits == NULL)) return -1;
    if (owner->state.integers[0] != 1 || owner->state.integers[52] != 130 ||
        (owner->state.data_flags & 1u) != 0 || battle->type == 2) return 1;
    return fame_change(owner, context, 10);
}

int cg_battle_skill_status_fame(cg_battle_runtime *battle, cg_character_runtime *owner,
                                const cg_battle_fame_context *context)
{
    if (battle == NULL || owner == NULL || context == NULL || context->minimum > context->maximum ||
        (context->count != 0 && context->limits == NULL)) return -1;
    if (owner->state.integers[0] != 1 || owner->state.integers[52] != 80 ||
        (owner->state.data_flags & 1u) != 0 || battle->type == 2) return 1;
    return fame_change(owner, context, 10);
}

int cg_battle_skill_random_fame(cg_battle_runtime *battle, cg_character_runtime *owner,
                                  const cg_battle_fame_context *context)
{
    if (battle == NULL || owner == NULL) return -1;
    if (owner->state.integers[0] != 1 || owner->state.integers[52] != 160 ||
        (owner->state.data_flags & 1u) != 0 || battle->type == 2) return 1;
    return fame_change(owner, context, 10);
}

int cg_battle_skill_revive_fame(cg_battle_runtime *battle, cg_character_runtime *owner,
                                const cg_battle_fame_context *context)
{
    if (battle == NULL || owner == NULL) return -1;
    if (owner->state.integers[0] != 1 || owner->state.integers[52] != 60 ||
        (owner->state.data_flags & 1u) != 0 || battle->type == 2) return 1;
    return fame_change(owner, context, 10);
}

int cg_battle_skill_heal_fame(cg_battle_runtime *battle, int caster_position, int target_position,
                                int support, const cg_battle_character_access *characters,
                                const cg_battle_fame_context *context)
{
    cg_battle_character_view source;
    cg_battle_character_view target;
    cg_character_runtime *owner;
    int caster;
    int victim;

    if (battle == NULL || characters == NULL || context == NULL || context->minimum > context->maximum ||
        (context->count != 0 && context->limits == NULL)) return -1;
    caster = cg_battle_roster_character(&battle->roster, caster_position, characters);
    victim = cg_battle_roster_character(&battle->roster, target_position, characters);
    if (cg_battle_character_read(characters, caster, &source) != 1 ||
        cg_battle_character_read(characters, victim, &target) != 1) return -1;
    if (battle->type == 2 || (source.flags & 1u) != 0 || (target.flags & 1u) != 0 ||
        source.kind != 1) return 1;
    owner = cg_character_pool_get(characters->characters, caster);
    if (owner == NULL) return -1;
    if (support) {
        if (owner->state.integers[52] != 60) return 1;
        return fame_change(owner, context, 10);
    }
    if (caster_position == target_position || target.kind != 2) return 1;
    return fame_change(owner, context, 0);
}

int cg_battle_skill_death_fame(cg_battle_runtime *battle, int attacker_position, int victim_position,
                                const cg_battle_character_access *characters,
                                const cg_battle_fame_context *context)
{
    cg_battle_character_view source;
    cg_battle_character_view target;
    cg_character_runtime *owner;
    int attacker;
    int victim;

    if (battle == NULL || characters == NULL || context == NULL || context->minimum > context->maximum ||
        (context->count != 0 && context->limits == NULL)) return -1;
    attacker = cg_battle_roster_character(&battle->roster, attacker_position, characters);
    victim = cg_battle_roster_character(&battle->roster, victim_position, characters);
    if (cg_battle_character_read(characters, attacker, &source) != 1 ||
        cg_battle_character_read(characters, victim, &target) != 1) return -1;
    if (battle->type == 2 || attacker_position == victim_position || target.kind != 1) return 1;
    owner = cg_character_pool_get(characters->characters, victim);
    if (owner == NULL) return -1;
    return fame_change(owner, context, -10);
}

int cg_battle_skill_kill_fame(cg_battle_runtime *battle, int attacker_position, int victim_position,
                                int32_t work_830, const cg_battle_character_access *characters,
                                const cg_job_table *jobs, const cg_battle_fame_context *context)
{
    cg_battle_character_view source;
    cg_battle_character_view target;
    cg_character_runtime *owner;
    int attacker;
    int victim;
    int index;
    int category;
    int eligible;

    if (battle == NULL || characters == NULL || context == NULL || context->minimum > context->maximum ||
        (context->count != 0 && context->limits == NULL)) return -1;
    attacker = cg_battle_roster_character(&battle->roster, attacker_position, characters);
    victim = cg_battle_roster_character(&battle->roster, victim_position, characters);
    if (cg_battle_character_read(characters, attacker, &source) != 1 ||
        cg_battle_character_read(characters, victim, &target) != 1) return -1;
    if (battle->type == 2 || attacker_position == victim_position || source.kind != 1 ||
        (source.flags & 1u) != 0 || (target.flags & 1u) != 0) return 1;
    owner = cg_character_pool_get(characters->characters, attacker);
    if (owner == NULL) return -1;
    if (owner->state.integers[50] == 1) return 1;
    if (jobs == NULL || (jobs->count != 0 && jobs->entries == NULL)) return -1;
    index = cg_job_find_index(jobs, owner->state.integers[50]);
    if (index < 0) return -1;
    category = jobs->entries[index].fields[1];
    eligible = (double)source.level * 0.5 - 3.0 <= (double)target.level;
    if (category == 1 && target.kind == 2 && eligible) {
        if (fame_change(owner, context, 10) != 1) return -1;
    }
    else if (category != 2) return 1;
    if (work_830 == 1) return fame_change(owner, context, eligible ? 50 : 0);
    return 1;
}

int cg_battle_skill_magic_fame(cg_battle_runtime *battle, int caster_position, int target_position,
                                const cg_battle_character_access *characters,
                                const cg_battle_fame_context *context)
{
    cg_battle_character_view source;
    cg_battle_character_view target;
    cg_character_runtime *owner;
    int caster;
    int victim;

    if (battle == NULL || characters == NULL || context == NULL || context->minimum > context->maximum ||
        (context->count != 0 && context->limits == NULL)) return -1;
    caster = cg_battle_roster_character(&battle->roster, caster_position, characters);
    victim = cg_battle_roster_character(&battle->roster, target_position, characters);
    if (cg_battle_character_read(characters, caster, &source) != 1 ||
        cg_battle_character_read(characters, victim, &target) != 1) return -1;
    if (battle->type == 2 || caster_position == target_position || source.kind != 1 ||
        (source.flags & 1u) != 0 || (target.flags & 1u) != 0) return 1;
    owner = cg_character_pool_get(characters->characters, caster);
    if (owner == NULL) return -1;
    if (owner->state.integers[52] != 70) return 1;
    return fame_change(owner, context, 5);
}

int cg_battle_skill_steal_fame(cg_battle_runtime *battle, int caster_position, int target_position,
                                const cg_battle_character_access *characters,
                                const cg_battle_fame_context *context)
{
    cg_battle_character_view source;
    cg_battle_character_view target;
    cg_character_runtime *owner;
    int caster;
    int victim;

    if (battle == NULL || characters == NULL || context == NULL || context->minimum > context->maximum ||
        (context->count != 0 && context->limits == NULL)) return -1;
    caster = cg_battle_roster_character(&battle->roster, caster_position, characters);
    victim = cg_battle_roster_character(&battle->roster, target_position, characters);
    if (cg_battle_character_read(characters, caster, &source) != 1 ||
        cg_battle_character_read(characters, victim, &target) != 1) return -1;
    if (battle->type == 2 || caster_position == target_position || source.kind != 1 ||
        (source.flags & 1u) != 0 || (target.flags & 1u) != 0) return 1;
    owner = cg_character_pool_get(characters->characters, caster);
    if (owner == NULL) return -1;
    if (owner->state.integers[52] != 120) return 1;
    return fame_change(owner, context, 15);
}

static int32_t converted(double value)
{
    return value >= INT32_MIN && value < 2147483648.0 ? (int32_t)value : INT32_MIN;
}

int32_t cg_battle_skill_fp_damage(int32_t current_fp, int32_t rate, int32_t source_percent,
                                    int32_t target_percent, uint32_t target_flags)
{
    int32_t amount;
    uint32_t product;
    volatile float scaled;

    amount = converted((double)(float)current_fp * ((double)(float)rate * 0.01));
    product = (uint32_t)amount * (uint32_t)source_percent * (uint32_t)target_percent + 5000u;
    amount = signed_value(product) / ((target_flags & UINT32_C(0x10)) != 0 ? 20000 : 10000);
    scaled = (float)amount;
    return converted(scaled);
}

int cg_battle_skill_experience_loss(int32_t current, int32_t rate, int type_state,
                                    int32_t *amount, int32_t *remaining)
{
    volatile float scaled;
    int32_t loss = 0;
    int32_t after = current;

    if (amount == NULL || remaining == NULL) return 0;
    if (type_state != 2) {
        scaled = (float)((double)(float)rate * 0.01);
        scaled *= (float)current;
        loss = converted(scaled);
        if (loss > 1000) loss = 1000;
        after = signed_value((uint32_t)current - (uint32_t)loss);
    }
    *amount = loss;
    *remaining = after < 0 ? 0 : after;
    return 1;
}

static int modifier_option(cg_character_runtime *owner, const cg_tech_record *tech, const char *key,
                            const cg_battle_skill_context *context, int32_t *parsed)
{
    cg_character_skill_option_context options = {0};
    const char *marker = strstr((const char *)tech->text[2], key);
    int selected;

    if (marker == NULL) return 0;
    sscanf(marker + 3, "%d", parsed);
    if (owner != NULL) {
        if (owner->active_suit_count > 16) return -1;
        options.suits = context->suits;
        options.active = owner->active_suits;
        options.count = owner->active_suit_count;
        options.random = context->random;
        options.context = context->random_context;
        if (!cg_character_skill_option_value(&owner->state, tech, key, *parsed, &options, parsed, &selected)) return -1;
        if (selected >= 0) owner->work_a94 = selected;
    }
    return 1;
}

int cg_battle_skill_revive_options(int character, const cg_battle_skill_context *context,
                                    cg_battle_revive_options *result)
{
    cg_battle_revive_options pending = {-1, 0, 0};
    cg_battle_actor_state actor;
    cg_character_runtime *owner;
    const cg_tech_record *tech;
    const char *marker;
    int index;

    if (context == NULL || context->actors == NULL || context->techs == NULL || result == NULL ||
        (context->techs->count != 0 && context->techs->entries == NULL) ||
        cg_battle_actor_read(context->actors, character, &actor) != 1) return 0;
    index = cg_tech_find_index(context->techs, actor.tech[0]);
    if (index < 0) return 0;
    tech = context->techs->entries + index;
    if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return 0;
    owner = cg_character_pool_get(context->actors->characters, character);
    if (owner != NULL && owner->state.integers[0] != 1) owner = NULL;
    if (modifier_option(owner, tech, "AR:", context, &pending.base) < 0) return 0;
    marker = strstr((const char *)tech->text[2], "MD:");
    if (marker != NULL) sscanf(marker + 3, "%d", &pending.mode);
    if (!cg_battle_skill_option(character, "AF:", 0, context, &pending.bonus)) return 0;
    *result = pending;
    return 1;
}

static int modifier_random(const cg_battle_skill_context *context, int first, int second, int *value)
{
    int low = first < second ? first : second;
    int high = first < second ? second : first;

    if (low == high) {
        *value = low;
        return 1;
    }
    if (context->random == NULL) return 0;
    *value = context->random(context->random_context, low, high);
    return *value >= low && *value <= high;
}

int cg_battle_skill_attack_option(int character, const char *key,
                                    const cg_battle_skill_context *context, int32_t *rate)
{
    cg_battle_actor_state state;
    cg_character_runtime *owner;
    const cg_tech_record *tech;
    int index;

    if (context == NULL || context->actors == NULL || context->techs == NULL || key == NULL || rate == NULL ||
        (context->techs->count != 0 && context->techs->entries == NULL) ||
        cg_battle_actor_read(context->actors, character, &state) != 1) return 0;
    *rate = 1;
    index = cg_tech_find_index(context->techs, state.tech[0]);
    if (index < 0) return 1;
    tech = context->techs->entries + index;
    if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return 0;
    owner = cg_character_pool_get(context->actors->characters, character);
    if (owner != NULL && owner->state.integers[0] != 1) owner = NULL;
    return modifier_option(owner, tech, key, context, rate) >= 0;
}

int cg_battle_skill_fp_rate(int character, const cg_battle_skill_context *context, int32_t *rate)
{
    cg_battle_actor_state state;
    cg_character_runtime *owner;
    const cg_tech_record *tech;
    int index;

    if (context == NULL || context->actors == NULL || context->techs == NULL || rate == NULL ||
        (context->techs->count != 0 && context->techs->entries == NULL) ||
        cg_battle_actor_read(context->actors, character, &state) != 1) return -1;
    index = cg_tech_find_index(context->techs, state.tech[0]);
    if (index < 0) return 0;
    tech = context->techs->entries + index;
    if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return -1;
    owner = cg_character_pool_get(context->actors->characters, character);
    if (owner != NULL && owner->state.integers[0] != 1) owner = NULL;
    return modifier_option(owner, tech, "FR:", context, rate);
}

int cg_battle_skill_aid_rate(int grade, int preferred_job, int special_item, int job,
                            int32_t option, int32_t sequence, int32_t power, int32_t intelligence,
                            int32_t *rate)
{
    static const int32_t preferred[10] = {99, 92, 85, 78, 71, 64, 57, 50, 43, 33};
    static const int32_t ordinary[10] = {50, 45, 40, 35, 30, 25, 20, 15, 10, 5};
    static const int32_t trained[10] = {75, 69, 63, 57, 51, 45, 39, 33, 27, 21};
    const int32_t *table;
    int add_sequence;
    int32_t value;
    int32_t first;
    int32_t second;

    if (rate == NULL) return 0;
    add_sequence = preferred_job && !special_item && job != 480;
    table = job == 480 || (preferred_job && special_item) ? preferred : preferred_job ? trained : ordinary;
    value = option;
    if (value < 0) {
        if (grade < 1) return 0;
        value = table[grade > 10 ? 9 : grade - 1];
    }
    if (add_sequence) value = signed_value((uint32_t)value + (uint32_t)sequence);
    value = signed_value((uint32_t)value * 100u);
    if (power < 50 && intelligence < 50) {
        first = signed_value(50u - (uint32_t)power);
        second = signed_value(50u - (uint32_t)intelligence);
        value = converted((double)value - ((double)first * 0.5 + (double)second * 0.5) * 0.1);
    }
    *rate = value;
    return 1;
}

int cg_battle_skill_aid_amount(int grade, int32_t option, int32_t power, int32_t intelligence,
                                int32_t *amount)
{
    static const int32_t amounts[10] = {30, 60, 100, 100, 200, 268, 312, 432, 580, 900};
    int32_t value = option;

    if (amount == NULL) return 0;
    if (value < 0) {
        if (grade < 1) return 0;
        value = amounts[grade > 10 ? 9 : grade - 1];
    }
    if (power > 50 && intelligence > 50)
        value = converted((((double)(power - 50) * 0.5 + (double)(intelligence - 50) * 0.5) * 0.001 + 1.0) * value);
    *amount = value;
    return 1;
}

int32_t cg_battle_skill_level_rate(int32_t base, int32_t attacker_level, int32_t target_level,
                                    int target_kind, int32_t target_tag)
{
    uint32_t difference = (uint32_t)attacker_level - (uint32_t)target_level;

    if (target_kind == 2 && target_tag != 0) return 0;
    if (attacker_level >= target_level) difference /= 10u;
    return signed_value((uint32_t)base + difference);
}

int32_t cg_battle_skill_modifier_rate(int32_t base, uint32_t equipment_flags, int32_t equipment_rate)
{
    uint32_t product;
    int32_t value;

    if ((equipment_flags & 4u) == 0) return base;
    product = (100u - (uint32_t)base) * (100u - (uint32_t)equipment_rate);
    value = signed_value(product) / 100;
    return signed_value(100u - (uint32_t)value);
}

int cg_battle_skill_reverse_draw(uint32_t (*random)(void *context), void *context, int *draw)
{
    uint64_t product;

    if (random == NULL || draw == NULL) return 0;
    do {
        product = (uint64_t)random(context) * 100u;
    } while ((uint32_t)product < 96u);
    *draw = (int)(product >> 32);
    return 1;
}

uint32_t cg_battle_skill_field_flags(int32_t effect, int32_t override)
{
    if (override >= 0) return (uint32_t)override;
    switch (effect) {
    case 50: return UINT32_C(1);
    case 51: return UINT32_C(2);
    case 52: return UINT32_C(4);
    case 53: return UINT32_C(8);
    case 88: return UINT32_C(0x10);
    default: return 0;
    }
}

int cg_battle_skill_status_visual(int32_t effect, int32_t override, int32_t grade, int client_version,
                                    cg_battle_skill_status_visual_result *result)
{
    uint32_t code;
    int32_t level = grade;

    if (result == NULL) return 0;
    code = (override < 0 ? (uint32_t)effect : (uint32_t)override + 32u) * 100u;
    if (grade < 1) level = 1;
    else if (grade < 16) code += (uint32_t)grade - 1u;
    else if (grade < 31) code += 14u;
    else {
        code += (uint32_t)grade - 1u;
        level = grade % 30;
    }
    result->code = signed_value(code);
    result->image = client_version == 2 ? effect : 0x49;
    result->level = client_version == 2 ? level : 0x1e;
    result->effect = effect;
    result->override = override;
    return 1;
}

int cg_battle_skill_status_visual_read(int character, int client_version,
                                        const cg_battle_skill_context *context,
                                        cg_battle_skill_status_visual_result *result)
{
    cg_battle_actor_state actor;
    const cg_tech_record *tech;
    int32_t override;
    int32_t effect;
    int index;

    if (context == NULL || context->actors == NULL || context->techs == NULL || result == NULL ||
        (context->techs->count != 0 && context->techs->entries == NULL) ||
        cg_battle_actor_read(context->actors, character, &actor) != 1) return 0;
    index = cg_tech_find_index(context->techs, actor.tech[0]);
    if (index < 0) return 0;
    tech = context->techs->entries + index;
    if (!cg_battle_skill_option(character, "MD:", -1, context, &override)) return 0;
    if (override == 255) {
        if (context->random == NULL) return 0;
        override = context->random(context->random_context, 0, 5);
        if (override < 0 || override > 5) return 0;
    }
    if (!cg_battle_skill_option(character, "SK:", -1, context, &effect)) return 0;
    if (effect < 0) effect = tech->fields[2];
    return cg_battle_skill_status_visual(effect, override, tech->fields[3], client_version, result);
}

int cg_battle_skill_death_attempt(int32_t base, int32_t attacker_level, int32_t target_level,
                                    int target_kind, int32_t target_tag, uint32_t defense, int draw,
                                    cg_battle_death_attempt_result *result)
{
    cg_battle_death_attempt_result pending = {0};

    if (result == NULL || draw < 0 || draw > 100) return 0;
    pending.rate = cg_battle_skill_level_rate(base, attacker_level, target_level, target_kind, target_tag);
    if (defense == UINT32_C(0x2000)) pending.rate = 100;
    pending.flags = 8;
    if (draw < pending.rate) {
        if (defense == UINT32_C(0x4000)) {
            pending.flags = UINT32_C(0x84000);
            pending.clear_effects = 1;
        } else if (defense == UINT32_C(0x8000)) {
            pending.flags = UINT32_C(0x88000);
            pending.nullified = 1;
        } else {
            pending.lethal = 1;
            pending.reflected = defense == UINT32_C(0x2000);
            pending.flags = pending.reflected ? UINT32_C(0x282020) : UINT32_C(0x280020);
        }
    }
    *result = pending;
    return 1;
}

int cg_battle_skill_extort_rate(int grade, int32_t target_level, int equipment_blocked, int32_t *rate)
{
    int32_t level = target_level / 10;
    int32_t value = 0;

    if (rate == NULL || grade < 1 || grade > 10) return 0;
    if (level < grade) {
        value = signed_value((uint32_t)grade - ((uint32_t)level + 1u));
        if (value < 0) value = 0;
        if (value > grade) value = grade;
        value = value * 8 + 48;
        if (value > 96) value = 96;
    }
    *rate = equipment_blocked ? 0 : value;
    return 1;
}

int cg_battle_skill_extort_rate_read(int character, int32_t target_level,
                                    const cg_battle_skill_context *context, int32_t *rate)
{
    cg_character_runtime *owner;
    cg_character_inventory_entry *item;
    int index;
    int slot;
    int blocked = 0;

    if (context == NULL || context->actors == NULL || context->techs == NULL || rate == NULL ||
        (context->techs->count != 0 && context->techs->entries == NULL)) return 0;
    owner = cg_character_pool_get(context->actors->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    index = cg_tech_find_index(context->techs, owner->work_6ac);
    if (index < 0 || context->techs->entries[index].fields[3] < 1 ||
        context->techs->entries[index].fields[3] > 10) return 0;
    for (slot = 0; slot < 8; ++slot) {
        item = cg_character_pool_inventory_item(context->actors->characters, character, 0, slot);
        if (item != NULL && item->runtime_enabled != 0 && item->item.fields[45] == 9 &&
            item->item.fields[65] > 0) {
            blocked = 1;
            break;
        }
    }
    return cg_battle_skill_extort_rate(context->techs->entries[index].fields[3], target_level, blocked, rate);
}

int cg_battle_skill_surgery_band(int32_t injury)
{
    uint32_t value = (uint32_t)injury;

    if (value <= 25u) return 1;
    if (value - 26u < 25u) return 2;
    if (value - 51u < 25u) return 3;
    return 4;
}

int cg_battle_skill_surgery_rate(int grade, int band, int preferred_job, int special_item, int job,
                                int32_t option, int32_t sequence, int32_t power, int32_t intelligence,
                                int32_t *rate)
{
    static const int32_t ordinary[4][10] = {
        {50, 45, 40, 35, 30, 25, 20, 15, 10, 5},
        {85, 75, 70, 67, 63, 60, 57, 45, 35, 20},
        {99, 84, 74, 70, 66, 62, 58, 54, 50, 45},
        {99, 99, 99, 99, 99, 90, 85, 82, 79, 70}
    };
    static const int32_t trained[4][10] = {
        {35, 30, 25, 20, 15, 10, 5, 1, 1, 1},
        {55, 45, 40, 35, 32, 29, 26, 20, 15, 5},
        {80, 65, 55, 52, 49, 46, 43, 40, 30, 20},
        {90, 80, 76, 72, 68, 64, 60, 56, 50, 40}
    };
    static const int32_t preferred[4][10] = {
        {15, 10, 5, 1, 1, 1, 1, 1, 0, 0},
        {30, 25, 21, 18, 16, 13, 9, 5, 1, 1},
        {55, 50, 45, 40, 35, 33, 31, 29, 20, 10},
        {80, 70, 65, 60, 55, 50, 45, 40, 30, 20}
    };
    const int32_t (*table)[10];
    int32_t value = option;

    if (rate == NULL || band < 1 || band > 4) return 0;
    table = job == 480 || (preferred_job && special_item) ? preferred : preferred_job ? trained : ordinary;
    if (value < 0) {
        if (grade < 1) return 0;
        value = 100 - table[band - 1][grade > 10 ? 9 : grade - 1];
    }
    if (preferred_job && !special_item && job != 480)
        value = signed_value((uint32_t)value + (uint32_t)sequence);
    value = signed_value((uint32_t)value * 100u);
    if (power < 50 && intelligence < 50)
        value = converted((double)value - ((double)signed_value(50u - (uint32_t)power) * 0.16 +
                            (double)signed_value(50u - (uint32_t)intelligence) * 0.84) * 0.1);
    *rate = value;
    return 1;
}

int cg_battle_skill_surgery_amount(int grade, int32_t option, int32_t power, int32_t intelligence,
                                    int32_t *amount)
{
    static const int32_t amounts[10] = {25, 30, 35, 40, 45, 50, 55, 60, 65, 100};
    int32_t value = option;

    if (amount == NULL) return 0;
    if (value < 0) {
        if (grade < 1) return 0;
        value = amounts[grade > 10 ? 9 : grade - 1];
    }
    if (power > 50 && intelligence > 50)
        value = converted((((double)(power - 50) * 0.16 + (double)(intelligence - 50) * 0.84) * 0.001 + 1.0) * value);
    *amount = value;
    return 1;
}

int cg_battle_skill_escape_rate(int character, const cg_battle_skill_context *context,
                                cg_battle_escape_skill_result *result)
{
    cg_character_runtime *owner;
    const cg_tech_record *tech;
    size_t slot;
    size_t level;
    int index;
    int limit;
    int status;

    if (context == NULL || context->actors == NULL || context->skills == NULL || context->jobs == NULL ||
        context->techs == NULL || result == NULL ||
        (context->techs->count != 0 && context->techs->entries == NULL)) return -1;
    memset(result, 0, sizeof(*result));
    result->slot = result->tech = -1;
    owner = cg_character_pool_get(context->actors->characters, character);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    if (owner->skill_count > INT_MAX ||
        (owner->skill_count != 0 && (owner->skills == NULL || owner->skill_tech_counts == NULL)) ||
        (owner->tech_limit != 0 && owner->skill_count > SIZE_MAX / owner->tech_limit)) return -1;
    for (slot = 0; slot < owner->skill_count; ++slot) {
        if (owner->skills[slot].id != 1008) continue;
        result->slot = (int)slot;
        level = owner->skill_tech_counts[slot];
        if (level > owner->tech_limit || (level != 0 && owner->skill_techs == NULL)) return -1;
        limit = cg_skill_job_limit(context->skills, context->jobs, 1008, owner->state.integers[50]);
        while (level != 0) {
            --level;
            index = cg_tech_find_index(context->techs, owner->skill_techs[slot * owner->tech_limit + level]);
            if (index < 0) continue;
            tech = context->techs->entries + index;
            if (tech->fields[2] != 1008 || tech->fields[3] > limit) continue;
            if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return -1;
            status = modifier_option(owner, tech, "SR:", context, &result->rate);
            if (status < 0) return -1;
            if (status == 0) continue;
            result->tech = tech->fields[0];
            result->grade = tech->fields[3];
            return 1;
        }
        return 1;
    }
    return 0;
}

int cg_battle_skill_assassination_select(int character, int pet_slot, int maximum_grade,
                                           const cg_battle_skill_context *context,
                                           cg_battle_assassination_skill_result *result)
{
    cg_character_runtime *owner;
    const cg_character_pet_slot *pet;
    const cg_tech_record *tech;
    const int32_t *candidates;
    size_t slot;
    size_t count;
    int32_t level;
    int job;
    int limit;
    int index;

    if (context == NULL || context->actors == NULL || context->skills == NULL || context->jobs == NULL ||
        context->techs == NULL || maximum_grade < 1 || result == NULL ||
        (context->skills->count != 0 && context->skills->entries == NULL) ||
        (context->jobs->count != 0 && context->jobs->entries == NULL) ||
        (context->techs->count != 0 && context->techs->entries == NULL)) return -1;
    result->tech = -1;
    result->grade = 0;
    owner = cg_character_pool_get(context->actors->characters, character);
    pet = cg_character_pool_pet_by_number(context->actors->characters, character);
    if (owner != NULL && owner->state.integers[0] == 1) {
        if ((owner->skill_count != 0 && owner->skills == NULL) ||
            (owner->tech_limit != 0 && owner->skill_count > SIZE_MAX / owner->tech_limit)) return -1;
        for (slot = 0; slot < owner->skill_count; ++slot) {
            if (owner->skills[slot].id == 96) break;
        }
        if (slot == owner->skill_count) return 0;
        count = owner->tech_limit;
        if (count != 0 && owner->skill_techs == NULL) return -1;
        candidates = count == 0 ? NULL : owner->skill_techs + slot * count;
        level = owner->state.integers[8] < owner->level_limit ? owner->state.integers[8] : owner->level_limit;
        job = owner->state.integers[50];
    } else if (pet != NULL && pet->pet.fields[0] == 3) {
        if (pet_slot < 0 || pet_slot >= 10) return -1;
        candidates = pet->pet.skills + pet_slot;
        count = 1;
        level = pet->pet.fields[8];
        job = pet->pet.fields[50];
    } else return 0;
    limit = cg_skill_job_limit(context->skills, context->jobs, 96, job);
    while (count != 0) {
        --count;
        index = cg_tech_find_index(context->techs, candidates[count]);
        if (index < 0) continue;
        tech = context->techs->entries + index;
        if (tech->fields[2] != 96 || tech->fields[3] > limit ||
            signed_value((uint32_t)tech->fields[3] * 10u - 10u) > level) continue;
        result->tech = candidates[count];
        result->grade = tech->fields[3] < 1 ? 1 :
                            tech->fields[3] > maximum_grade ? maximum_grade : tech->fields[3];
        return 1;
    }
    return 0;
}

int cg_battle_skill_assassination_rate(int character, const cg_battle_assassination_skill_result *selected,
                                         int32_t target_level, int battle_type, float other_job_rate,
                                         const cg_battle_skill_context *context, int32_t *rate)
{
    cg_character_runtime *owner;
    cg_character_skill_option_context options = {0};
    const cg_tech_record *tech;
    const char *key;
    volatile float scaled;
    int32_t value;
    int32_t band;
    int index;
    int skill;
    int suit;

    if (selected == NULL || selected->grade < 1 || context == NULL || context->actors == NULL ||
        context->techs == NULL || context->skills == NULL || rate == NULL ||
        (context->techs->count != 0 && context->techs->entries == NULL) ||
        (context->skills->count != 0 && context->skills->entries == NULL)) return 0;
    index = cg_tech_find_index(context->techs, selected->tech);
    if (index < 0) return 0;
    tech = context->techs->entries + index;
    if (tech->fields[2] != 96) return 0;
    if (battle_type == 2) {
        key = "PR:";
        value = signed_value((uint32_t)selected->grade * 2u);
    } else {
        key = "SR:";
        band = signed_value((uint32_t)target_level - 1u) / 10;
        if (signed_value((uint32_t)selected->grade + 1u) < band) {
            value = 8 >> (((uint32_t)band - (uint32_t)selected->grade - 1u) & 31u);
            if (value < 1) value = 1;
        } else value = signed_value(((uint32_t)selected->grade - (uint32_t)band) * 8u + 16u);
    }
    owner = cg_character_pool_get(context->actors->characters, character);
    if (owner != NULL && owner->state.integers[0] == 1) {
        if (owner->active_suit_count > 16) return 0;
        options.suits = context->suits;
        options.active = owner->active_suits;
        options.count = owner->active_suit_count;
        options.random = context->random;
        options.context = context->random_context;
        if (!cg_character_skill_option_value(&owner->state, tech, key, value, &options, &value, &suit)) return 0;
        if (suit >= 0) owner->work_a94 = suit;
    } else owner = NULL;
    value = signed_value((uint32_t)value * 10u);
    skill = cg_skill_find_index(context->skills, 96);
    if (owner != NULL && owner->state.integers[52] !=
        (skill < 0 ? -1 : context->skills->entries[skill].fields[16])) {
        scaled = (float)value * other_job_rate;
        value = scaled < 1.0f ? 1 : converted((double)scaled);
    }
    *rate = value;
    return 1;
}

int cg_battle_skill_attack_rate(int character, const cg_battle_skill_context *context, int32_t *rate)
{
    return cg_battle_skill_attack_option(character, "AR:", context, rate);
}

int cg_battle_skill_life_drain(int32_t damage, int32_t target_hp, int32_t current_hp,
                                int32_t maximum_hp, int32_t rate, int32_t limit,
                                int32_t *amount, int32_t *after)
{
    volatile float scaled;
    int32_t recovered;
    int32_t hp;

    if (amount == NULL || after == NULL) return 0;
    if (limit == 1) limit = -1;
    scaled = (float)damage * (float)rate;
    recovered = converted((double)scaled * 0.01);
    if (limit != -1 && limit < recovered) recovered = limit;
    if (target_hp < recovered) recovered = target_hp;
    hp = signed_value((uint32_t)current_hp + (uint32_t)recovered);
    if (maximum_hp < hp) hp = maximum_hp;
    *amount = recovered;
    *after = hp;
    return 1;
}

int cg_battle_skill_field_options(int character, const cg_battle_skill_context *context,
                                    int32_t *scratch, cg_battle_field_options *result)
{
    cg_battle_actor_state actor;
    cg_character_runtime *owner;
    const cg_tech_record *tech;
    int32_t low = 1;
    int32_t high = 1;
    int duration = 1;
    int present = 0;
    int index;
    int status;

    if (context == NULL || context->actors == NULL || context->techs == NULL || scratch == NULL || result == NULL ||
        (context->techs->count != 0 && context->techs->entries == NULL) ||
        cg_battle_actor_read(context->actors, character, &actor) != 1) return 0;
    index = cg_tech_find_index(context->techs, actor.tech[0]);
    if (index < 0) return 0;
    tech = context->techs->entries + index;
    if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return 0;
    owner = cg_character_pool_get(context->actors->characters, character);
    if (owner != NULL && owner->state.integers[0] != 1) owner = NULL;
    status = modifier_option(owner, tech, "AN:", context, &low);
    if (status < 0) return 0;
    if (status > 0) { duration = low; present = 1; }
    status = modifier_option(owner, tech, "AM:", context, &high);
    if (status < 0) return 0;
    if (status > 0) {
        if (!modifier_random(context, low, high, &duration)) return 0;
        present = 1;
    }
    if (present && duration == 0) duration = -1;
    *scratch = 0;
    if (modifier_option(owner, tech, "AR:", context, scratch) < 0) return 0;
    result->duration = duration;
    result->rate = *scratch;
    return 1;
}

int cg_battle_skill_sweep_count(int character, int32_t *scratch,
                                const cg_battle_skill_context *context, int *count)
{
    cg_battle_actor_state state;
    cg_character_runtime *owner;
    const cg_tech_record *tech;
    int index;
    int status;

    if (context == NULL || context->actors == NULL || context->techs == NULL || scratch == NULL || count == NULL ||
        (context->techs->count != 0 && context->techs->entries == NULL) ||
        cg_battle_actor_read(context->actors, character, &state) != 1) return 0;
    *count = 1;
    index = cg_tech_find_index(context->techs, state.tech[0]);
    if (index < 0) return 1;
    tech = context->techs->entries + index;
    if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return 0;
    owner = cg_character_pool_get(context->actors->characters, character);
    if (owner != NULL && owner->state.integers[0] != 1) owner = NULL;
    status = modifier_option(owner, tech, "AN:", context, scratch);
    if (status < 0) return 0;
    if (status > 0) *count = *scratch;
    status = modifier_option(owner, tech, "AM:", context, scratch);
    if (status < 0) return 0;
    if (status > 0 && !modifier_random(context, *count, *scratch, count)) return 0;
    return 1;
}

int cg_battle_skill_percent_options(int character, const cg_battle_skill_context *context,
                                    int32_t *scratch, int32_t *base, int32_t *bonus)
{
    cg_battle_actor_state state;
    cg_character_runtime *owner;
    const cg_tech_record *tech;
    int index;
    int status;

    if (context == NULL || context->actors == NULL || context->techs == NULL || scratch == NULL ||
        base == NULL || bonus == NULL ||
        (context->techs->count != 0 && context->techs->entries == NULL) ||
        cg_battle_actor_read(context->actors, character, &state) != 1) return 0;
    index = cg_tech_find_index(context->techs, state.tech[0]);
    if (index < 0) return 0;
    tech = context->techs->entries + index;
    if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return 0;
    owner = cg_character_pool_get(context->actors->characters, character);
    if (owner != NULL && owner->state.integers[0] != 1) owner = NULL;
    *base = 0;
    status = modifier_option(owner, tech, "D1:", context, scratch);
    if (status < 0) return 0;
    if (status > 0) *base = *scratch;
    status = modifier_option(owner, tech, "D2:", context, scratch);
    if (status < 0) return 0;
    if (status > 0 && !modifier_random(context, *base, *scratch, base)) return 0;
    return cg_battle_skill_option(character, "AF:", 0, context, bonus);
}

int cg_battle_skill_magic_attack_option(int character, const cg_battle_skill_context *context, int32_t *amount)
{
    cg_battle_actor_state state;
    cg_character_runtime *owner;
    const cg_tech_record *tech;
    int32_t low = 1;
    int32_t high = 1;
    int index;
    int status;

    if (context == NULL || context->actors == NULL || context->techs == NULL || amount == NULL ||
        (context->techs->count != 0 && context->techs->entries == NULL) ||
        cg_battle_actor_read(context->actors, character, &state) != 1 ||
        (state.action[0] != 46 && state.action[0] != 47)) return 0;
    index = cg_tech_find_index(context->techs, state.tech[0]);
    if (index < 0) return 0;
    tech = context->techs->entries + index;
    if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return 0;
    if (state.action[0] != 47 || (uint32_t)state.target[0] >= 21u)
        return cg_battle_skill_option(character, "AR:", 0, context, amount);
    owner = cg_character_pool_get(context->actors->characters, character);
    if (owner != NULL && owner->state.integers[0] != 1) owner = NULL;
    *amount = 0;
    if (modifier_option(owner, tech, "D1:", context, &low) < 0) return 0;
    status = modifier_option(owner, tech, "D2:", context, &high);
    if (status < 0) return 0;
    if (status > 0 && !modifier_random(context, low, high, amount)) return 0;
    return 1;
}

int cg_battle_skill_direct_damage_option(int character, int32_t target_hp, int32_t maximum_hp,
                                           int32_t scratch[2], const cg_battle_skill_context *context,
                                           int32_t *amount)
{
    cg_battle_actor_state state;
    cg_character_runtime *owner;
    const cg_tech_record *tech;
    const char *marker;
    int32_t mode = 0;
    int index;
    int status;

    if (context == NULL || context->actors == NULL || context->techs == NULL || scratch == NULL || amount == NULL ||
        (context->techs->count != 0 && context->techs->entries == NULL) ||
        cg_battle_actor_read(context->actors, character, &state) != 1 || state.action[0] != 82) return 0;
    index = cg_tech_find_index(context->techs, state.tech[0]);
    if (index < 0) return 0;
    tech = context->techs->entries + index;
    if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return 0;
    marker = strstr((const char *)tech->text[2], "MD:");
    if (marker != NULL) sscanf(marker + 3, "%d", &mode);
    owner = cg_character_pool_get(context->actors->characters, character);
    if (owner != NULL && owner->state.integers[0] != 1) owner = NULL;
    if (modifier_option(owner, tech, "D1:", context, scratch) < 0) return 0;
    status = modifier_option(owner, tech, "D2:", context, scratch + 1);
    if (status < 0) return 0;
    if (status > 0 && !modifier_random(context, scratch[0], scratch[1], scratch)) return 0;
    if (mode == 1 || mode == 2)
        scratch[0] = converted((double)(mode == 1 ? target_hp : maximum_hp) * ((double)scratch[0] / 100000.0));
    *amount = scratch[0];
    return 1;
}

int cg_battle_skill_random_effect_options(int character, const cg_battle_skill_context *context,
                                            cg_battle_random_effect_options *result)
{
    static const char *keys[11] = {"P1:", "O1:", "A1:", "N1:", "P2:", "O2:", "A2:", "N2:", "TU:", "N3:", "N4:"};
    int32_t values[11] = {0, -1, -1, 0, 0, -1, -1, 0, 0, 0, 0};
    cg_battle_actor_state state;
    cg_character_runtime *owner;
    const cg_tech_record *tech;
    cg_battle_random_effect_options pending;
    int index;
    int offset;
    int i;

    if (context == NULL || context->actors == NULL || context->techs == NULL || result == NULL ||
        (context->techs->count != 0 && context->techs->entries == NULL) ||
        cg_battle_actor_read(context->actors, character, &state) != 1 || state.action[0] != 66) return 0;
    index = cg_tech_find_index(context->techs, state.tech[0]);
    if (index < 0) return 0;
    tech = context->techs->entries + index;
    if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return 0;
    owner = cg_character_pool_get(context->actors->characters, character);
    if (owner != NULL && owner->state.integers[0] != 1) owner = NULL;
    for (i = 0; i < 11; ++i) {
        if (modifier_option(owner, tech, keys[i], context, values + i) < 0) return 0;
    }
    if (!modifier_random(context, 0, 99, &pending.draw)) return 0;
    pending.turn_update = values[8];
    pending.branch = pending.draw < values[0] ? 0 :
                        (pending.draw < signed_value((uint32_t)values[0] + (uint32_t)values[4]) ? 1 : -1);
    if (pending.branch < 0) {
        pending.target_mode = 0;
        pending.effect = 14;
        pending.duration = 0;
        pending.amount = 0;
    } else {
        offset = pending.branch * 4;
        pending.target_mode = values[offset + 1];
        pending.effect = values[offset + 2];
        pending.duration = values[offset + 3];
        pending.amount = values[9 + pending.branch];
    }
    *result = pending;
    return 1;
}

int cg_battle_skill_modifiers(cg_battle_modifier_actor *actor, cg_character_runtime *owner,
                                const cg_battle_skill_context *context, int *attacks)
{
    static const char *keys[9] = {"DR:", "MR:", "TR:", "QR:", "RR:", "CO:", "HR:", "CR:", "AV:"};
    const cg_tech_record *tech;
    int index;
    int result;
    int i;
    int count = 1;
    int minimum = 1;
    int maximum = 1;
    int draw;
    int32_t parsed = 0;
    volatile float change;
    volatile float value;

    if (actor == NULL || context == NULL || attacks == NULL || context->techs == NULL ||
        (context->techs->count != 0 && context->techs->entries == NULL)) return 0;
    *attacks = 1;
    if (actor->action == 9 || actor->tech < 0) return 1;
    index = cg_tech_find_index(context->techs, actor->tech);
    if (index < 0) return 1;
    tech = context->techs->entries + index;
    if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return 0;
    for (i = 0; i < 9; ++i) {
        if (i == 4 && (uint32_t)tech->fields[2] - 64u < 3u) continue;
        result = modifier_option(owner, tech, keys[i], context, &parsed);
        if (result < 0) return 0;
        if (!result) continue;
        switch (i) {
        case 0:
            value = (float)parsed;
            change = (float)(((double)value * 0.01) * (double)actor->values[3]);
            actor->modifiers[1] = converted(change);
            break;
        case 1:
        case 3:
            index = i == 1 ? 5 : 4;
            value = (float)parsed;
            change = (float)(((double)value * 0.01) * (double)actor->values[index]);
            actor->modifiers[i == 1 ? 3 : 2] = converted(change);
            value = (float)actor->values[index] + change;
            actor->values[index] = converted(value);
            break;
        case 2:
            value = (float)parsed;
            change = (float)(((double)value * 0.01) * (double)actor->values[2]);
            actor->modifiers[0] = converted(change);
            break;
        case 4:
            value = (float)parsed;
            change = (float)(((double)value * 0.01) * (double)actor->values[6]);
            value = change + (float)actor->values[6];
            actor->values[6] = converted(value);
            break;
        case 5:
            value = (float)parsed;
            if (actor->critical < 1) actor->critical = 0;
            result = modifier_option(owner, tech, "CM:", context, &parsed);
            if (result < 0) return 0;
            if (result) {
                if (!modifier_random(context, converted(value), parsed, &draw)) return 0;
                actor->modifiers[7] = draw;
            }
            else actor->modifiers[7] = converted(value);
            break;
        case 6: actor->modifiers[5] = parsed; break;
        case 7: actor->modifiers[4] = parsed; break;
        case 8: actor->modifiers[6] = parsed; break;
        }
    }
    result = modifier_option(owner, tech, "AN:", context, &parsed);
    if (result < 0) return 0;
    if (result) minimum = parsed;
    result = modifier_option(owner, tech, "AM:", context, &parsed);
    if (result < 0) return 0;
    if (actor->action == 16) {
        if (result) maximum = parsed;
        if ((uint32_t)tech->fields[3] - 5u < 6u) {
            if (!modifier_random(context, minimum, maximum, &count)) return 0;
        }
        else {
            if (!modifier_random(context, minimum, signed_value((uint32_t)maximum * 2u), &draw)) return 0;
            /* The native minimum draw keeps AM; other draws are halved and rounded upward. */
            count = draw == minimum ? maximum :
                        signed_value((uint32_t)draw + (uint32_t)(draw > 0 && draw % 2 != 0)) / 2;
        }
    }
    else {
        count = minimum;
        if (result && !modifier_random(context, count, parsed, &count)) return 0;
    }
    *attacks = count < 41 ? count : 40;
    return 1;
}

int cg_battle_skill_character_modifiers(int character, const cg_battle_skill_context *context, int *attacks)
{
    cg_battle_modifier_actor actor;
    cg_battle_actor_state state;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    int32_t *references[8];
    int32_t *values;
    int32_t *critical;
    int i;

    if (context == NULL || context->actors == NULL ||
        cg_battle_actor_read(context->actors, character, &state) != 1) return 0;
    owner = cg_character_pool_get(context->actors->characters, character);
    pet = cg_character_pool_pet_by_number(context->actors->characters, character);
    if (owner != NULL && owner->state.integers[0] == 1 && owner->status_valid) {
        values = owner->status.values;
        critical = &owner->details.fields[1];
        references[0] = &owner->work_70c;
        references[1] = &owner->work_710;
        references[2] = &owner->work_714;
        references[3] = &owner->work_718;
        references[4] = &owner->work_724;
        references[5] = &owner->work_728;
        references[6] = &owner->work_72c;
        references[7] = &owner->work_730;
    }
    else if (pet != NULL && pet->pet.fields[0] == 3 && pet->status_valid) {
        owner = NULL;
        values = pet->status.values;
        critical = &pet->status.combat[1];
        references[0] = &pet->work_70c;
        references[1] = &pet->work_710;
        references[2] = &pet->work_714;
        references[3] = &pet->work_718;
        references[4] = &pet->work_724;
        references[5] = &pet->work_728;
        references[6] = &pet->work_72c;
        references[7] = &pet->work_730;
    }
    else return 0;
    actor.action = state.action[0];
    actor.tech = state.tech[0];
    memcpy(actor.values, values, sizeof(actor.values));
    actor.critical = *critical;
    for (i = 0; i < 8; ++i) actor.modifiers[i] = *references[i];
    if (!cg_battle_skill_modifiers(&actor, owner, context, attacks)) return 0;
    memcpy(values, actor.values, sizeof(actor.values));
    *critical = actor.critical;
    for (i = 0; i < 8; ++i) *references[i] = actor.modifiers[i];
    return 1;
}

int cg_battle_skill_clear_modifiers(int character, const cg_battle_skill_context *context)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;

    if (context == NULL || context->actors == NULL) return 0;
    owner = cg_character_pool_get(context->actors->characters, character);
    if (owner != NULL && owner->state.integers[0] == 1) {
        owner->work_70c = owner->work_710 = owner->work_714 = owner->work_718 = 0;
        owner->work_720 = owner->work_724 = owner->work_728 = owner->work_72c = owner->work_730 = 0;
        return 1;
    }
    pet = cg_character_pool_pet_by_number(context->actors->characters, character);
    if (pet == NULL || pet->pet.fields[0] != 3) return 0;
    pet->work_70c = pet->work_710 = pet->work_714 = pet->work_718 = 0;
    pet->work_720 = pet->work_724 = pet->work_728 = pet->work_72c = pet->work_730 = 0;
    return 1;
}
