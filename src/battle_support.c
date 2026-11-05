#include "battle_support.h"
#include "battle_equipment.h"
#include "battle_heal.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

static cg_battle_entry *support_effects_entry(const cg_battle_support_context *context, int number,
                                             cg_battle_entry *roster_entry);
static int support_draw(const cg_battle_skill_context *skills, int32_t end, int32_t *value);

static int option(const cg_battle_support_context *context, cg_character_runtime *owner,
                    const cg_tech_record *tech, const char *key, int32_t *parsed, int32_t *value)
{
    cg_character_skill_option_context options = {0};
    const char *marker = strstr((const char *)tech->text[2], key);
    int selected;

    if (marker == NULL) return 1;
    sscanf(marker + 3, "%d", parsed);
    if (owner == NULL) *value = *parsed;
    else {
        if (owner->active_suit_count > 16) return 0;
        options.suits = context->skills->suits;
        options.active = owner->active_suits;
        options.count = owner->active_suit_count;
        options.random = context->skills->random;
        options.context = context->skills->random_context;
        if (!cg_character_skill_option_value(&owner->state, tech, key, *parsed, &options, value, &selected)) return 0;
        if (selected >= 0) owner->work_a94 = selected;
    }
    *parsed = *value;
    return 1;
}

int cg_battle_support_substitute(int position, const cg_battle_substitute_context *context)
{
    const cg_battle_support_context *command;
    cg_battle_actor_state actor;
    cg_character_runtime *owner;
    cg_character_runtime *target;
    const cg_tech_record *tech;
    int positions[21];
    int32_t parsed;
    int32_t duration = 0;
    int32_t high = 0;
    int32_t cost;
    uint32_t raw;
    int difference;
    int number;
    int count;
    int index;

    if (context == NULL || context->command == NULL || context->recalculate == NULL) return -1;
    command = context->command;
    if (command->battle == NULL || command->skills == NULL || command->skills->actors == NULL ||
        command->skills->techs == NULL || command->targets == NULL || command->targets->characters == NULL ||
        command->targets->actors != command->skills->actors ||
        command->targets->roster != &command->battle->roster ||
        command->targets->characters->characters != command->skills->actors->characters ||
        command->output == NULL || command->experience == NULL ||
        command->experience->skills != command->skills ||
        (command->skills->techs->count != 0 && command->skills->techs->entries == NULL)) return -1;
    number = cg_battle_roster_character(&command->battle->roster, position, command->targets->characters);
    owner = cg_character_pool_get(command->skills->actors->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1 ||
        cg_battle_actor_read(command->skills->actors, number, &actor) != 1) return 0;
    if (actor.action[0] != 2505 || (owner->work_5390 != -1 && owner->work_5398 > 0)) return 0;
    if (!cg_battle_skill_fp_cost(number, command->skills, &cost)) return -1;
    if (owner->state.integers[10] < cost) return 0;
    count = cg_battle_target_select(command->targets, position, actor.target[0], 1, positions);
    if (count < 0) return -1;
    if (count == 0) return 0;
    target = cg_character_pool_get(command->skills->actors->characters,
        cg_battle_roster_character(&command->battle->roster, positions[0], command->targets->characters));
    if (target == NULL || target->state.integers[0] != 1) return 0;
    index = cg_tech_find_index(command->skills->techs, actor.tech[0]);
    if (index < 0) return 0;
    tech = command->skills->techs->entries + index;
    if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return -1;
    parsed = actor.target[0];
    if (!option(command, owner, tech, "AN:", &parsed, &duration)) return -1;
    if (strstr((const char *)tech->text[2], "AM:") != NULL) {
        if (!option(command, owner, tech, "AM:", &parsed, &high)) return -1;
        if (duration != high) {
            int32_t minimum = duration < high ? duration : high;
            int32_t maximum = duration < high ? high : duration;

            if (command->skills->random == NULL) return -1;
            count = command->skills->random(command->skills->random_context, minimum, maximum);
            if (count < minimum || count > maximum) return -1;
            duration = count;
        }
    }
    difference = target->state.integers[8] / 10 - owner->state.integers[8] / 10;
    if (difference > 0) {
        raw = (uint32_t)duration - (uint32_t)difference;
        duration = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
    }
    owner->work_5390 = target->number;
    owner->work_5398 = duration < 2 ? 2 : duration;
    if (context->recalculate(context->context, number) != 1 ||
        !cg_battle_skill_fp_cost(number, command->skills, &cost) ||
        cg_battle_output_append(command->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|a%X|d%X|%X|",
            (unsigned)actor.tech[0], (unsigned)cost, (unsigned)position, (unsigned)positions[0],
            (unsigned)owner->state.integers[1]) < 0 ||
        cg_battle_skill_use(command->battle, number, command->skills, command->experience) < 0 ||
        cg_battle_output_append(command->output, "FF|") < 0) return -1;
    return 1;
}

static int erosion_slot(const cg_battle_erosion_context *context, const cg_character_runtime *owner, int slot)
{
    const cg_battle_equipment_flag_context *types = context->equipment->broken->types;
    const cg_character_login_calculation_context *calculation = context->calculation;
    const cg_character_inventory_entry *item = cg_character_pool_inventory_item(
        context->command->skills->actors->characters, owner->number, 0, slot);
    int type;
    int extended;
    int allowed;

    if (item == NULL || !item->present) return 0;
    type = item->item.fields[3];
    extended = types != NULL && types->category != NULL ? types->category(types->context, type) : -1;
    if (!cg_character_item_use_check(&owner->state, &item->item, calculation->jobs,
            cg_character_item_category(type, extended), owner->level_limit,
            calculation->extended_rank, calculation->context, &allowed)) return -1;
    return allowed;
}

int cg_battle_support_erosion(int position, const cg_battle_erosion_context *context)
{
    const cg_battle_support_context *command;
    cg_battle_actor_state actor;
    cg_battle_character_view view;
    cg_character_runtime *owner;
    cg_battle_equipment_aftermath_result aftermath;
    int positions[21];
    int changed[20];
    int changed_count = 0;
    uint32_t flags;
    uint32_t raw;
    int32_t cost;
    int32_t rate;
    int number;
    int target;
    int target_position;
    int count;
    int slot;
    int draw;
    int i;
    int allowed;

    if (context == NULL || context->command == NULL || context->equipment == NULL ||
        context->hit_counts == NULL || context->message == NULL ||
        context->calculation == NULL || context->calculation->jobs == NULL) return -1;
    command = context->command;
    if (command->battle == NULL || command->skills == NULL || command->skills->actors == NULL ||
        command->skills->random == NULL || command->targets == NULL || command->targets->characters == NULL ||
        command->targets->roster != &command->battle->roster || command->targets->actors != command->skills->actors ||
        command->targets->characters->characters != command->skills->actors->characters || command->output == NULL ||
        command->experience == NULL || command->experience->skills != command->skills ||
        context->equipment->broken == NULL || context->equipment->broken->output != command->output ||
        context->equipment->broken->removal == NULL ||
        context->equipment->broken->removal->skills != command->skills) return -1;
    number = cg_battle_roster_character(&command->battle->roster, position, command->targets->characters);
    if (cg_battle_actor_read(command->skills->actors, number, &actor) != 1 || actor.action[0] != 2600) return 0;
    count = cg_battle_target_select(command->targets, position, actor.target[0], 1, positions);
    if (count < 0 || count > 20 || !cg_battle_skill_fp_cost(number, command->skills, &cost)) return -1;
    if (cg_battle_output_append(command->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|a%X|",
        (unsigned)actor.tech[0], (unsigned)cost, (unsigned)position) < 0) return -1;
    for (i = 0; i < count; ++i) {
        target = cg_battle_roster_character(&command->battle->roster, positions[i], command->targets->characters);
        if (cg_battle_character_read(command->targets->characters, target, &view) != 1 ||
            (view.flags & UINT32_C(1)) != 0 || view.state == 5) continue;
        if (view.kind == 3) {
            cg_battle_character_view rider;

            if (cg_battle_character_read(command->targets->characters, view.rider, &rider) == 1) {
                target = view.rider;
                view = rider;
            }
        }
        owner = view.kind == 1 ? cg_character_pool_get(command->skills->actors->characters, target) : NULL;
        target_position = cg_battle_roster_position(&command->battle->roster, target, command->targets->characters);
        if (target_position >= 0 && target_position < 20) {
            raw = (uint32_t)context->hit_counts[target_position] + 1u;
            context->hit_counts[target_position] = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
        }
        flags = UINT32_C(1);
        if (owner != NULL && owner->state.integers[0] == 1) {
            if (owner->work_7f4 != 0) flags = UINT32_C(0x10000001);
            else {
                for (slot = 0; slot < 8; ++slot) {
                    allowed = erosion_slot(context, owner, slot);
                    if (allowed < 0) return -1;
                    if (allowed) break;
                }
                if (slot < 8) {
                    if (!cg_battle_skill_attack_option(number, "SR:", command->skills, &rate)) return -1;
                    draw = command->skills->random(command->skills->random_context, 0, 99);
                    if (draw < 0 || draw > 99) return -1;
                    if (draw < rate) {
                        uint32_t eligible = 0;

                        for (slot = 0; slot < 8; ++slot) {
                            allowed = erosion_slot(context, owner, slot);
                            if (allowed < 0) return -1;
                            if (allowed) eligible |= UINT32_C(1) << slot;
                        }
                        changed[changed_count++] = owner->number;
                        if (cg_battle_equipment_erode_all(command->skills->actors->characters, owner->number, eligible) < 0)
                            return -1;
                        flags = UINT32_C(0x80001);
                    }
                }
            }
        }
        if (cg_battle_output_append(command->output, "d%X|f%X|", (unsigned)positions[i], (unsigned)flags) < 0)
            return -1;
    }
    if (cg_battle_output_append_text(command->output, "FF|") < 0) return -1;
    for (i = 0; i < changed_count; ++i) {
        owner = cg_character_pool_get(command->skills->actors->characters, changed[i]);
        if (owner == NULL) continue;
        if (context->message(context->context, owner->number) != 1 ||
            cg_battle_equipment_aftermath(number, owner->number, context->equipment, &aftermath) < 0) return -1;
    }
    return cg_battle_skill_use(command->battle, number, command->skills, command->experience) < 0 ? -1 : 1;
}

int cg_battle_support_banish(int position, const cg_battle_banish_context *context)
{
    const cg_battle_support_context *command;
    cg_battle_actor_state actor;
    cg_battle_character_view view;
    cg_battle_character_view rider;
    cg_battle_player_fly_result player;
    cg_battle_exit_result pet;
    cg_battle_enemy *enemy;
    cg_battle_entry *entry;
    int positions[21];
    int32_t rate;
    int32_t cost;
    uint32_t flags;
    uint32_t raw;
    int number;
    int target;
    int target_position;
    int count;
    int draw;
    int side;
    int slot;
    int i;

    if (context == NULL || context->command == NULL || context->exit == NULL ||
        context->exit->death == NULL || context->hit_counts == NULL || context->enemies == NULL ||
        context->maximum_items < 0 || context->maximum_items > 28) return -1;
    command = context->command;
    if (command->battle == NULL || command->skills == NULL || command->skills->actors == NULL ||
        command->skills->random == NULL || command->targets == NULL || command->targets->characters == NULL ||
        command->targets->roster != &command->battle->roster || command->targets->actors != command->skills->actors ||
        command->targets->characters->characters != command->skills->actors->characters || command->output == NULL ||
        command->experience == NULL || command->experience->skills != command->skills ||
        context->exit->death->battle != command->battle ||
        context->exit->death->characters != command->targets->characters ||
        context->exit->death->skills != command->skills || context->exit->items == NULL ||
        (command->battle->type != 2 && (context->ai == NULL || context->talk == NULL ||
            context->ai->battle != command->battle || context->ai->characters != command->targets->characters ||
            context->ai->actors != command->skills->actors))) return -1;
    number = cg_battle_roster_character(&command->battle->roster, position, command->targets->characters);
    if (cg_battle_actor_read(command->skills->actors, number, &actor) != 1 || actor.action[0] != 2601) return 0;
    count = cg_battle_target_select(command->targets, position, actor.target[0], 1, positions);
    if (count < 0 || count > 20 || !cg_battle_skill_fp_cost(number, command->skills, &cost)) return -1;
    if (cg_battle_output_append(command->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|a%X|",
        (unsigned)actor.tech[0], (unsigned)cost, (unsigned)position) < 0) return -1;
    for (i = 0; i < count; ++i) {
        target = cg_battle_roster_character(&command->battle->roster, positions[i], command->targets->characters);
        if (cg_battle_character_read(command->targets->characters, target, &view) != 1 ||
            (view.flags & UINT32_C(1)) != 0 || view.state == 5) continue;
        target_position = cg_battle_roster_position(&command->battle->roster, target, command->targets->characters);
        if (target_position >= 0 && target_position < 20) {
            raw = (uint32_t)context->hit_counts[target_position] + 1u;
            context->hit_counts[target_position] = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
        }
        flags = view.type_state == 2 ? UINT32_C(0x10000001) : UINT32_C(1);
        if (view.type_state == 0) {
            if (!cg_battle_skill_attack_option(number, "SR:", command->skills, &rate)) return -1;
            draw = command->skills->random(command->skills->random_context, 0, 99);
            if (draw < 0 || draw > 99) return -1;
            if (draw < rate) {
                if (view.kind == 3 &&
                    cg_battle_character_read(command->targets->characters, view.rider, &rider) == 1) {
                    target = view.rider;
                    view = rider;
                }
                if (view.kind == 1) {
                    if (cg_battle_settlement_forced_player_exit(target, context->exit, context->fly, &player) < 0)
                        return -1;
                } else if (view.kind == 3) {
                    if (cg_battle_settlement_forced_pet_exit(target, context->exit, &pet) < 0) return -1;
                } else {
                    enemy = cg_battle_enemy_get(context->enemies, target);
                    if (enemy == NULL || cg_battle_actor_read(command->skills->actors, target, &actor) != 1) return -1;
                    actor.flags |= UINT32_C(1);
                    if (cg_battle_actor_write(command->skills->actors, target, &actor) != 1 ||
                        (command->battle->type != 2 && cg_battle_ai_talk_death(target,
                            command->battle->side_markers[1], context->ai, context->talk) < 0)) return -1;
                    if (view.kind == 2) {
                        if (cg_battle_enemy_leave(target, command->battle, context->enemies,
                            context->exit->items, context->maximum_items) < 0) return -1;
                    } else if (command->battle->active) {
                        for (side = 0; side < 2; ++side) {
                            for (slot = 0; slot < 10; ++slot) {
                                entry = &command->battle->roster.entries[side][slot];
                                if (entry->character != target) continue;
                                if (cg_battle_entry_leave(entry, context->exit->items) != 1) return -1;
                                enemy->actor.state = 6;
                                enemy->state.data_flags &= ~UINT32_C(1);
                                break;
                            }
                        }
                    }
                }
                flags = UINT32_C(0x80001);
            }
        }
        if (cg_battle_output_append(command->output, "d%X|f%X|", (unsigned)positions[i], (unsigned)flags) < 0)
            return -1;
    }
    if (cg_battle_output_append_text(command->output, "FF|") < 0) return -1;
    return cg_battle_skill_use(command->battle, number, command->skills, command->experience) < 0 ? -1 : 1;
}

int cg_battle_support_barrier(int position, const cg_battle_support_context *context)
{
    cg_battle_actor_state actor;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    const cg_tech_record *tech;
    int32_t fp;
    int32_t cost;
    int32_t low = 1;
    int32_t high = 1;
    int32_t parsed = 1;
    uint32_t duration;
    int number;
    int index;
    int side;
    int draw;

    if (context == NULL || context->battle == NULL || context->skills == NULL ||
        context->skills->actors == NULL || context->skills->techs == NULL || context->targets == NULL ||
        context->targets->characters == NULL || context->targets->actors != context->skills->actors ||
        context->targets->roster != &context->battle->roster ||
        context->targets->characters->characters != context->skills->actors->characters ||
        context->output == NULL || context->experience == NULL || context->experience->skills != context->skills ||
        (context->skills->techs->count != 0 && context->skills->techs->entries == NULL)) return -1;
    number = cg_battle_roster_character(&context->battle->roster, position, context->targets->characters);
    if (cg_battle_actor_read(context->skills->actors, number, &actor) != 1 || actor.action[0] != 2602) return 0;
    owner = cg_character_pool_get(context->skills->actors->characters, number);
    pet = cg_character_pool_pet_by_number(context->skills->actors->characters, number);
    if (owner != NULL) fp = owner->state.integers[10];
    else if (pet != NULL) fp = pet->pet.fields[10];
    else if (context->other_fp == NULL || context->other_fp(context->context, number, &fp) != 1) return -1;
    if (!cg_battle_skill_fp_cost(number, context->skills, &cost)) return -1;
    if (fp < cost) return 0;
    index = cg_tech_find_index(context->skills->techs, actor.tech[0]);
    if (index < 0) return 0;
    tech = context->skills->techs->entries + index;
    if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL ||
        !option(context, owner, tech, "AN:", &parsed, &low)) return -1;
    if (strstr((const char *)tech->text[2], "AM:") != NULL) {
        parsed = 1;
        if (!option(context, owner, tech, "AM:", &parsed, &high)) return -1;
        if (low != high) {
            int32_t minimum = low < high ? low : high;
            int32_t maximum = low < high ? high : low;

            if (context->skills->random == NULL) return -1;
            draw = context->skills->random(context->skills->random_context, minimum, maximum);
            if (draw < minimum || draw > maximum) return -1;
            low = draw;
        }
    }
    side = actor.target[0] == 40 ? 0 : 1;
    if (!cg_battle_skill_fp_cost(number, context->skills, &cost) ||
        cg_battle_output_append(context->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|%X|",
            (unsigned)actor.tech[0], (unsigned)cost, 0u, (unsigned)position, (unsigned)side) < 0) return -1;
    duration = low == 0 ? 0u : (uint32_t)low + 1u;
    context->battle->barriers[side].tech = actor.tech[0];
    context->battle->barriers[side].duration = duration <= INT32_MAX ? (int32_t)duration :
                                                -1 - (int32_t)(UINT32_MAX - duration);
    return cg_battle_skill_use(context->battle, number, context->skills, context->experience) < 0 ? -1 : 1;
}

static int aid_option(const cg_battle_support_context *context, cg_character_runtime *owner,
                        const cg_tech_record *tech, const char *key, int32_t *value)
{
    const char *marker = strstr((const char *)tech->text[2], key);
    cg_character_skill_option_context options = {0};
    int32_t parsed = -1;
    int selected;

    *value = -1;
    if (marker == NULL) return 1;
    sscanf(marker + strlen(key), "%d", &parsed);
    if (parsed < 0) return 1;
    if (owner == NULL) { *value = parsed; return 1; }
    if (owner->active_suit_count > 16) return 0;
    options.suits = context->skills->suits;
    options.active = owner->active_suits;
    options.count = owner->active_suit_count;
    options.random = context->skills->random;
    options.context = context->skills->random_context;
    if (!cg_character_skill_option_value(&owner->state, tech, key, parsed, &options, value, &selected)) return 0;
    if (selected >= 0) owner->work_a94 = selected;
    return 1;
}

static cg_battle_entry *target_entry(const cg_battle_support_context *context, int number, int position)
{
    int slot = cg_battle_roster_slot(&context->battle->roster, number, context->targets->characters);
    int side = position >= 10;

    if (slot == 50 || slot == 51) return &context->battle->roster.entries[slot - 50][10];
    if (slot < 0 || slot >= 10) return NULL;
    return &context->battle->roster.entries[side][slot];
}

static int chance(int position, int action, const cg_battle_support_context *context,
                    cg_battle_enemy_store *enemies, int32_t *scratch, cg_battle_chance_result *result)
{
    cg_battle_actor_state actor;
    cg_battle_character_view view;
    cg_battle_character_view source;
    cg_battle_enemy *enemy;
    cg_battle_entry *entry;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    const cg_tech_record *tech;
    int number;
    int target;
    int index;
    int status;
    int32_t fp;
    int32_t cost;
    int32_t rate;

    if (context == NULL || context->battle == NULL || context->skills == NULL || context->skills->actors == NULL ||
        context->skills->techs == NULL ||
        (context->skills->techs->count != 0 && context->skills->techs->entries == NULL) ||
        context->targets == NULL || context->targets->characters == NULL ||
        context->targets->actors != context->skills->actors || context->targets->roster != &context->battle->roster ||
        context->targets->characters->characters != context->skills->actors->characters ||
        context->output == NULL || (action == 29 &&
            (context->experience == NULL || context->experience->skills != context->skills)) ||
        context->skills->random == NULL || scratch == NULL || result == NULL) return -1;
    number = cg_battle_roster_character(&context->battle->roster, position, context->targets->characters);
    if (cg_battle_actor_read(context->skills->actors, number, &actor) != 1 || actor.action[0] != action) return 0;
    owner = cg_character_pool_get(context->skills->actors->characters, number);
    pet = cg_character_pool_pet_by_number(context->skills->actors->characters, number);
    if (action == 29) {
        if (owner != NULL) fp = owner->state.integers[10];
        else if (pet != NULL) fp = pet->pet.fields[10];
        else if (context->other_fp == NULL || context->other_fp(context->context, number, &fp) != 1) return -1;
        if (!cg_battle_skill_fp_cost(number, context->skills, &cost)) return -1;
        if (cost > fp || (uint32_t)actor.target[0] >= 20u) return 0;
    }
    target = cg_battle_roster_character(&context->battle->roster, actor.target[0], context->targets->characters);
    if (cg_battle_character_read(context->targets->characters, target, &view) != 1) {
        index = cg_battle_target_retarget(context->targets, position, actor.target[0]);
        if (index == -2) return -1;
        if (cg_battle_actor_read(context->skills->actors, number, &actor) != 1) return -1;
        actor.target[0] = index;
        if (cg_battle_actor_write(context->skills->actors, number, &actor) != 1) return -1;
        if (index < 0) return 0;
        target = cg_battle_roster_character(&context->battle->roster, index, context->targets->characters);
        if (cg_battle_character_read(context->targets->characters, target, &view) != 1) return 0;
    }
    if (action == 39) {
        owner = cg_character_pool_get(context->skills->actors->characters, number);
        pet = cg_character_pool_pet_by_number(context->skills->actors->characters, number);
        if (owner != NULL) fp = owner->state.integers[10];
        else if (pet != NULL) fp = pet->pet.fields[10];
        else if (context->other_fp == NULL || context->other_fp(context->context, number, &fp) != 1) return -1;
        if (!cg_battle_skill_fp_cost(number, context->skills, &cost)) return -1;
        if (cost > fp) return 0;
    }
    index = cg_tech_find_index(context->skills->techs, actor.tech[0]);
    if (index < 0 && action == 29) return 0;
    rate = *scratch;
    if (index >= 0) {
        tech = context->skills->techs->entries + index;
        if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL ||
            !option(context, owner, tech, "SR:", scratch, &rate)) return -1;
    }
    if (action == 39) {
        if (cg_battle_character_read(context->targets->characters, number, &source) != 1) return -1;
        enemy = view.kind == 2 ? cg_battle_enemy_get(enemies, target) : NULL;
        if (view.kind == 2 && enemy == NULL) return -1;
        *scratch = cg_battle_skill_level_rate(rate, source.level, view.level, view.kind,
                                                enemy == NULL ? 0 : enemy->work_830);
    }
    if (!cg_battle_skill_fp_cost(number, context->skills, &cost)) return -1;
    memset(result, 0, sizeof(*result));
    result->target = actor.target[0];
    result->rate = *scratch;
    result->cost = cost;
    if (cg_battle_output_append(context->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|",
            (unsigned)actor.tech[0], (unsigned)cost, (unsigned)context->animation, (unsigned)position) < 0) return -1;
    result->draw = context->skills->random(context->skills->random_context, 0, 99);
    if (result->draw < 0 || result->draw > 99) return -1;
    result->flags = result->draw < *scratch ? UINT32_C(0x80000) : 0;
    if (action == 39 && result->flags != 0) {
        entry = support_effects_entry(context, target, target_entry(context, target, actor.target[0]));
        if (entry != NULL) entry->fields[58] = 1;
    }
    if (cg_battle_output_append(context->output, action == 39 ? "d%X|f%X|" : "d%X|%X|",
                                (unsigned)actor.target[0], result->flags) < 0 ||
        cg_battle_output_append(context->output, "FF|") < 0) return -1;
    if (action == 29) {
        status = cg_battle_skill_use(context->battle, number, context->skills, context->experience);
        if (status < 0) return -1;
    }
    result->finished = 1;
    return 1;
}

int cg_battle_support_chance(int position, const cg_battle_support_context *context,
                                int32_t *scratch, cg_battle_chance_result *result)
{
    return chance(position, 29, context, NULL, scratch, result);
}

int cg_battle_support_mark(int position, const cg_battle_support_context *context,
                            cg_battle_enemy_store *enemies, int32_t *scratch, cg_battle_chance_result *result)
{
    return chance(position, 39, context, enemies, scratch, result);
}

int cg_battle_support_instant(int position, const cg_battle_instant_context *context,
                                int32_t *scratch, cg_battle_instant_result *result)
{
    const cg_battle_support_context *command;
    const cg_tech_record *tech;
    cg_battle_actor_state actor;
    cg_battle_character_view source;
    cg_battle_character_view target_view;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_entry *entry;
    cg_battle_entry *effects_entry;
    cg_battle_effects effects;
    int number;
    int target;
    int caster;
    int victim;
    int index;
    int status;
    int32_t fp;
    int32_t cost;
    int32_t rate;
    int32_t tag;
    uint32_t defense;

    if (context == NULL || context->command == NULL || context->death == NULL ||
        context->death->settlement == NULL || context->death->settlement->death == NULL ||
        scratch == NULL || result == NULL) return -1;
    command = context->command;
    if (command->battle == NULL || command->skills == NULL || command->skills->actors == NULL ||
        command->skills->techs == NULL ||
        (command->skills->techs->count != 0 && command->skills->techs->entries == NULL) ||
        command->targets == NULL || command->targets->characters == NULL ||
        command->targets->actors != command->skills->actors || command->targets->roster != &command->battle->roster ||
        command->targets->characters->characters != command->skills->actors->characters ||
        command->output == NULL || command->experience == NULL || command->experience->skills != command->skills ||
        command->skills->random == NULL || context->death->settlement->death->battle != command->battle ||
        context->death->settlement->death->characters != command->targets->characters ||
        context->death->settlement->death->skills != command->skills) return -1;
    number = cg_battle_roster_character(&command->battle->roster, position, command->targets->characters);
    if (cg_battle_actor_read(command->skills->actors, number, &actor) != 1 || actor.action[0] != 34 ||
        cg_battle_character_read(command->targets->characters, number, &source) != 1) return 0;
    target = cg_battle_roster_character(&command->battle->roster, actor.target[0], command->targets->characters);
    if (cg_battle_character_read(command->targets->characters, target, &target_view) != 1) {
        index = cg_battle_target_retarget(command->targets, position, actor.target[0]);
        if (index == -2 || cg_battle_actor_read(command->skills->actors, number, &actor) != 1) return -1;
        actor.target[0] = index;
        if (cg_battle_actor_write(command->skills->actors, number, &actor) != 1) return -1;
        if (index < 0) return 0;
        target = cg_battle_roster_character(&command->battle->roster, index, command->targets->characters);
        if (cg_battle_character_read(command->targets->characters, target, &target_view) != 1) return 0;
    }
    owner = source.kind == 1 ? cg_character_pool_get(command->skills->actors->characters, number) : NULL;
    pet = cg_character_pool_pet_by_number(command->skills->actors->characters, number);
    if (owner != NULL) fp = owner->state.integers[10];
    else if (pet != NULL) fp = pet->pet.fields[10];
    else if (command->other_fp == NULL || command->other_fp(command->context, number, &fp) != 1) return -1;
    if (!cg_battle_skill_fp_cost(number, command->skills, &cost)) return -1;
    if (cost > fp) return 0;
    index = cg_tech_find_index(command->skills->techs, actor.tech[0]);
    rate = *scratch;
    if (index >= 0) {
        tech = command->skills->techs->entries + index;
        if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL ||
            !option(command, owner, tech, "SR:", scratch, &rate)) return -1;
    }
    if (!cg_battle_settlement_credit_tag((void *)context->death->settlement, target, &tag) ||
        !cg_battle_skill_fp_cost(number, command->skills, &cost)) return -1;
    memset(result, 0, sizeof(*result));
    result->target = actor.target[0];
    if (cg_battle_output_append(command->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|",
            (unsigned)actor.tech[0], (unsigned)cost, (unsigned)command->animation, (unsigned)position) < 0) return -1;
    entry = target_entry(command, target, actor.target[0]);
    effects_entry = support_effects_entry(command, target, entry);
    cg_battle_entry_effects(effects_entry, &effects);
    defense = cg_battle_effects_physics(effects_entry == NULL ? NULL : &effects, target_view.type_state);
    result->draw = command->skills->random(command->skills->random_context, 0, 100);
    if (!cg_battle_skill_death_attempt(rate, source.level, target_view.level, target_view.kind, tag,
                                        defense, result->draw, &result->attempt)) return -1;
    *scratch = result->attempt.rate;
    result->flags = result->attempt.flags;
    caster = result->attempt.reflected ? target : number;
    victim = result->attempt.reflected ? number : target;
    result->caster = caster;
    if (result->attempt.clear_effects || result->attempt.nullified) {
        if (effects_entry == NULL) return -1;
        if (result->attempt.nullified && entry != NULL && entry->fields[7] > 1) --entry->fields[7];
        else {
            cg_battle_effects_consume(&effects);
            cg_battle_entry_set_effects(effects_entry, &effects);
        }
    }
    if (result->attempt.lethal) {
        status = cg_battle_settlement_instant_death(victim, caster, result->flags, context->death,
                                                    context->notifications, &result->death);
        result->flags = result->death.flags;
        if (status < 0) return -1;
    }
    if (cg_battle_output_append(command->output, "d%X|f%X|", (unsigned)result->target, result->flags) < 0 ||
        cg_battle_output_append(command->output, "FF|") < 0) return -1;
    if (cg_battle_skill_use(command->battle, caster, command->skills, command->experience) < 0) return -1;
    result->finished = 1;
    return 1;
}

int cg_battle_support_aid(int position, const cg_battle_aid_context *context, cg_battle_aid_result *result)
{
    const cg_battle_support_context *command;
    const cg_tech_record *tech;
    cg_character_runtime *owner;
    cg_character_runtime *target_owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    cg_character_inventory_entry *item;
    cg_battle_injury_actor injury;
    cg_battle_actor_state actor;
    cg_battle_character_view view;
    int number;
    int target;
    int index;
    int grade;
    int preferred = 0;
    int special = 0;
    int slot = -1;
    int status;
    int32_t fp;
    int32_t cost;
    int32_t value = -1;
    int32_t sequence = 0;
    int surgery;
    int band = 0;
    char rate_key[8];
    int32_t *hp;
    int32_t maximum;
    uint32_t raw;
    size_t count;
    size_t i;
    size_t j;
    const char *key;

    if (context == NULL || context->command == NULL || result == NULL ||
        (context->preferred_job_count != 0 && context->preferred_jobs == NULL)) return -1;
    command = context->command;
    if (command->battle == NULL || command->skills == NULL || command->skills->actors == NULL ||
        command->skills->techs == NULL ||
        (command->skills->techs->count != 0 && command->skills->techs->entries == NULL) ||
        command->targets == NULL || command->targets->characters == NULL ||
        command->targets->actors != command->skills->actors || command->targets->roster != &command->battle->roster ||
        command->targets->characters->characters != command->skills->actors->characters || command->output == NULL ||
        command->experience == NULL || command->experience->skills != command->skills || command->skills->random == NULL)
        return -1;
    number = cg_battle_roster_character(&command->battle->roster, position, command->targets->characters);
    owner = cg_character_pool_get(command->skills->actors->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1 ||
        cg_battle_actor_read(command->skills->actors, number, &actor) != 1 ||
        (actor.action[0] != 30 && actor.action[0] != 31) ||
        (uint32_t)actor.target[0] >= 20u) return 0;
    surgery = actor.action[0] == 31;
    target = cg_battle_roster_character(&command->battle->roster, actor.target[0], command->targets->characters);
    if (cg_battle_character_read(command->targets->characters, target, &view) != 1) {
        index = cg_battle_target_retarget(command->targets, position, actor.target[0]);
        if (index == -2 || cg_battle_actor_read(command->skills->actors, number, &actor) != 1) return -1;
        actor.target[0] = index;
        if (cg_battle_actor_write(command->skills->actors, number, &actor) != 1) return -1;
        if (index < 0) return 0;
        target = cg_battle_roster_character(&command->battle->roster, index, command->targets->characters);
        if (cg_battle_character_read(command->targets->characters, target, &view) != 1) return 0;
    }
    fp = owner->state.integers[10];
    if (!cg_battle_skill_fp_cost(number, command->skills, &cost)) return -1;
    if (cost > fp) return 0;
    index = cg_tech_find_index(command->skills->techs, actor.tech[0]);
    if (index < 0) return 0;
    tech = command->skills->techs->entries + index;
    if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL || owner->skill_count > INT_MAX ||
        (owner->tech_limit != 0 && owner->skill_count > SIZE_MAX / owner->tech_limit) ||
        (owner->skill_count != 0 && owner->tech_limit != 0 && owner->skill_techs == NULL)) return -1;
    if (owner->state.integers[33] < 1 && !surgery) return 0;
    count = owner->state.integers[33] < 1 ? 0 : owner->skill_count < (size_t)owner->state.integers[33] ?
                                                    owner->skill_count : (size_t)owner->state.integers[33];
    for (i = 0; i < count; ++i) {
        for (j = 0; j < owner->tech_limit; ++j) {
            index = owner->skill_techs[i * owner->tech_limit + j];
            if (index == actor.tech[0]) { slot = (int)i; break; }
            if (index == -1) break;
        }
    }
    if (slot < 0 && !surgery) return 0;
    if (slot < 0) slot = 0;
    if (surgery) {
        if (context->injury == NULL || context->injury->characters != command->targets->characters ||
            context->injury->random != command->skills->random ||
            context->injury->random_context != command->skills->random_context ||
            !cg_battle_injury_read(target, context->injury, &injury)) return -1;
        band = cg_battle_skill_surgery_band(injury.injury);
    }
    for (i = 0; i < context->preferred_job_count; ++i) {
        if (context->preferred_jobs[i] == owner->state.integers[52] ||
            context->preferred_jobs[i] == owner->state.integers[50]) { preferred = 1; break; }
    }
    if (preferred) {
        for (i = 0; i < 8; ++i) {
            item = cg_character_pool_inventory_item(command->skills->actors->characters, number, 0, (int)i);
            if (item != NULL && item->item.fields[0] == (surgery ? 0x4746 : 0x4745)) { special = 1; break; }
        }
    }
    key = owner->state.integers[52] == 480 || (preferred && special) ? "RP:" : preferred ? "RD:" : "RN:";
    if (surgery) {
        snprintf(rate_key, sizeof(rate_key), "%c%c%d:", key[0], key[1], band);
        key = rate_key;
    }
    if (!aid_option(command, owner, tech, key, &value)) return -1;
    if (key[1] == 'D' && (size_t)slot < owner->skill_count) {
        if (owner->skills == NULL) return -1;
        sequence = owner->skills[slot].sequence;
    }
    memset(result, 0, sizeof(*result));
    result->skill_slot = slot;
    result->target = actor.target[0];
    result->band = band;
    grade = tech->fields[3];
    if (surgery) status = cg_battle_skill_surgery_rate(grade, band, preferred, special, owner->state.integers[52],
                            value, sequence, owner->state.integers[57], owner->state.integers[59], &result->rate);
    else status = cg_battle_skill_aid_rate(grade, preferred, special, owner->state.integers[52], value,
                            sequence, owner->state.integers[57], owner->state.integers[59], &result->rate);
    if (!status || !cg_battle_skill_fp_cost(number, command->skills, &cost)) return -1;
    if (cg_battle_output_append(command->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|",
            (unsigned)actor.tech[0], (unsigned)cost, (unsigned)command->animation, (unsigned)position) < 0) return -1;
    result->draw = command->skills->random(command->skills->random_context, 1, 10000);
    if (result->draw < 1 || result->draw > 10000) return -1;
    if (result->draw < result->rate) {
        if (!aid_option(command, owner, tech, "AR:", &value)) return -1;
        if (surgery) {
            if (!cg_battle_skill_surgery_amount(grade, value, owner->state.integers[57], owner->state.integers[59],
                                                &result->amount) ||
                cg_battle_injury_surgery(target, band, 1, result->amount, context->injury, &result->surgery) != 1)
                return -1;
            result->flags = result->surgery.flags;
        } else {
            if (!cg_battle_skill_aid_amount(grade, value, owner->state.integers[57], owner->state.integers[59],
                                            &result->amount)) return -1;
            target_owner = cg_character_pool_get(command->skills->actors->characters, target);
            pet = cg_character_pool_pet_by_number(command->skills->actors->characters, target);
            if (target_owner != NULL && target_owner->status_valid) {
                hp = &target_owner->state.integers[9];
                maximum = target_owner->status.values[0];
            } else if (pet != NULL && pet->status_valid) {
                hp = &pet->pet.fields[9];
                maximum = pet->status.values[0];
            } else {
                enemy = cg_battle_enemy_get(context->enemies, target);
                if (enemy == NULL || !enemy->status_valid) return -1;
                hp = &enemy->state.integers[9];
                maximum = enemy->status.values[0];
            }
            raw = (uint32_t)*hp + (uint32_t)result->amount;
            result->hp = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
            if (maximum < result->hp) result->hp = maximum;
            *hp = result->hp;
            result->flags = UINT32_C(0x80000);
        }
    } else if (surgery) {
        if (cg_battle_injury_surgery(target, band, 0, 0, context->injury, &result->surgery) != 1) return -1;
        result->flags = result->surgery.flags;
    }
    if (surgery) status = cg_battle_output_append(command->output, "d%X|%X|", (unsigned)actor.target[0], result->flags);
    else status = cg_battle_output_append(command->output, "d%X|%X|%X|", (unsigned)actor.target[0], result->flags,
                                            (unsigned)result->amount);
    if (status < 0 || cg_battle_output_append(command->output, "FF|") < 0) return -1;
    status = cg_battle_skill_use(command->battle, number, command->skills, command->experience);
    if (status < 0) return -1;
    result->finished = 1;
    return 1;
}

int cg_battle_support_modifier(int position, const cg_battle_support_context *context,
                                cg_battle_enemy_store *enemies, int32_t *scratch)
{
    cg_battle_actor_state actor;
    cg_battle_actor_state victim;
    cg_battle_character_view view;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_entry *entry;
    const cg_tech_record *tech;
    int positions[21];
    int number;
    int target;
    int index;
    int count;
    int draw;
    int status;
    int i;
    int32_t fp;
    int32_t cost;
    int32_t rate = 0;
    int32_t turns = 0;
    int32_t amount = 0;
    int32_t end;
    uint32_t flags;

    if (context == NULL || context->battle == NULL || context->skills == NULL ||
        context->skills->actors == NULL || context->skills->techs == NULL || context->skills->random == NULL ||
        context->targets == NULL || context->targets->characters == NULL || context->output == NULL ||
        context->experience == NULL || context->experience->skills != context->skills || scratch == NULL ||
        context->targets->roster != &context->battle->roster || context->targets->actors != context->skills->actors ||
        context->targets->characters->characters != context->skills->actors->characters ||
        (context->skills->techs->count != 0 && context->skills->techs->entries == NULL)) return -1;
    number = cg_battle_roster_character(&context->battle->roster, position, context->targets->characters);
    if (cg_battle_actor_read(context->skills->actors, number, &actor) != 1) return 0;
    switch (actor.action[0]) {
    case 36: case 67: case 68: case 69: case 70: case 71: case 72: case 83: break;
    default: return 0;
    }
    owner = cg_character_pool_get(context->skills->actors->characters, number);
    pet = cg_character_pool_pet_by_number(context->skills->actors->characters, number);
    if (owner != NULL) fp = owner->state.integers[10];
    else if (pet != NULL) fp = pet->pet.fields[10];
    else if (context->other_fp == NULL || context->other_fp(context->context, number, &fp) != 1) return -1;
    if (!cg_battle_skill_fp_cost(number, context->skills, &cost)) return -1;
    if (cost > fp) return 0;
    index = cg_tech_find_index(context->skills->techs, actor.tech[0]);
    if (index < 0) goto finish;
    tech = context->skills->techs->entries + index;
    if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return -1;
    count = cg_battle_target_select(context->targets, position, actor.target[0], 1, positions);
    if (count < 0) return -1;
    if (count == 0) goto finish;
    if (!cg_battle_skill_fp_cost(number, context->skills, &cost) ||
        cg_battle_output_append(context->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|",
            (unsigned)actor.tech[0], (unsigned)cost, (unsigned)context->animation, (unsigned)position) < 0 ||
        !option(context, owner, tech, "SR:", scratch, &rate) ||
        !cg_battle_equipment_modifier_rate(context->skills->actors->characters, enemies, number, rate, &rate) ||
        !option(context, owner, tech, "AR:", scratch, &turns)) return -1;
    for (i = 0; i < count; ++i) {
        target = cg_battle_roster_character(&context->battle->roster, positions[i], context->targets->characters);
        if (cg_battle_actor_read(context->skills->actors, target, &victim) != 1) return -1;
        draw = context->skills->random(context->skills->random_context, 0, 99);
        if (draw < 0 || draw > 99) return -1;
        flags = 0;
        if (draw < rate) {
            if ((victim.flags & UINT32_C(0x40000)) != 0) flags = UINT32_C(0x80000);
            else {
                entry = target_entry(context, target, positions[i]);
                if (entry == NULL || cg_battle_character_read(context->targets->characters, entry->character, &view) != 1)
                    continue;
                if (!option(context, owner, tech, "D1:", scratch, &amount)) return -1;
                end = amount;
                if (!option(context, owner, tech, "D2:", scratch, &end)) return -1;
                if (strstr((const char *)tech->text[2], "D2:") != NULL &&
                    !support_draw(context->skills, end, &amount)) return -1;
                status = cg_battle_entry_modifier(entry, actor.action[0], amount, turns, number == target, &victim.flags);
                if (status != 1 || cg_battle_actor_write(context->skills->actors, target, &victim) != 1) return -1;
                flags = UINT32_C(0x80000);
            }
        }
        if (cg_battle_output_append(context->output, "%X|f%X|", (unsigned)positions[i], flags) < 0) return -1;
    }
    if (cg_battle_output_append(context->output, "FF|") < 0) return -1;
finish:
    if (cg_battle_skill_use(context->battle, number, context->skills, context->experience) < 0) return -1;
    return 1;
}

int cg_battle_support_status(int position, const cg_battle_status_skill_context *context,
                                int32_t *option_scratch, int32_t *resistance_scratch)
{
    const cg_battle_support_context *command;
    cg_battle_actor_state actor;
    cg_battle_actor_state target_actor;
    cg_battle_character_view view;
    cg_battle_status_application_actor target_status;
    cg_battle_skill_status_visual_result visual;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_entry *entry;
    cg_battle_effects effects;
    const cg_tech_record *tech;
    int positions[21];
    int number;
    int target;
    int index;
    int count;
    int status;
    int i;
    int32_t fp;
    int32_t cost;
    int32_t rate = 0;
    int32_t duration = 0;
    uint32_t flags;

    if (context == NULL || context->command == NULL || context->application == NULL ||
        context->barrier == NULL || option_scratch == NULL || resistance_scratch == NULL) return -1;
    command = context->command;
    if (command->battle == NULL || command->skills == NULL || command->skills->actors == NULL ||
        command->skills->techs == NULL || command->targets == NULL || command->targets->characters == NULL ||
        command->output == NULL || command->experience == NULL || command->experience->skills != command->skills ||
        context->application->skills != command->skills || context->barrier->sides != command->battle->barriers ||
        context->barrier->characters != command->targets->characters || context->barrier->actors != command->skills->actors ||
        context->barrier->techs != command->skills->techs ||
        command->targets->roster != &command->battle->roster || command->targets->actors != command->skills->actors ||
        command->targets->characters->characters != command->skills->actors->characters ||
        (command->skills->techs->count != 0 && command->skills->techs->entries == NULL)) return -1;
    number = cg_battle_roster_character(&command->battle->roster, position, command->targets->characters);
    if (cg_battle_actor_read(command->skills->actors, number, &actor) != 1 || actor.action[0] != 48) return 0;
    owner = cg_character_pool_get(command->skills->actors->characters, number);
    pet = cg_character_pool_pet_by_number(command->skills->actors->characters, number);
    if (owner != NULL) fp = owner->state.integers[10];
    else if (pet != NULL) fp = pet->pet.fields[10];
    else if (command->other_fp == NULL || command->other_fp(command->context, number, &fp) != 1) return -1;
    if (!cg_battle_skill_fp_cost(number, command->skills, &cost)) return -1;
    if (cost > fp) return 0;
    if (cg_battle_skill_use(command->battle, number, command->skills, command->experience) < 0) return -1;
    count = cg_battle_target_select(command->targets, position, actor.target[0], 1, positions);
    if (count < 0) return -1;
    if (count == 0) return 1;
    index = cg_tech_find_index(command->skills->techs, actor.tech[0]);
    if (index < 0) return 1;
    tech = command->skills->techs->entries + index;
    if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL ||
        !cg_battle_skill_status_visual_read(number, context->client_version, command->skills, &visual) ||
        !cg_battle_skill_fp_cost(number, command->skills, &cost)) return -1;
    if (cg_battle_output_append(command->output, "SKL|s%X|f%X|i%X|l%X|pFFFFFFFF|%X|a%X|",
            (unsigned)visual.code, (unsigned)cost, (unsigned)visual.image, (unsigned)visual.level,
            (unsigned)command->animation, (unsigned)position) < 0) return -1;
    if ((command->battle->magic_flags & UINT32_C(0x10)) != 0 && command->battle->magic_duration > 0) {
        if (command->blocked == NULL || cg_battle_output_append_text(command->output, "FF|") < 0 ||
            cg_battle_output_append_text(command->output, "CHT|14|4|3|0|") < 0 ||
            !command->blocked(command->context, number, command->output)) return -1;
        return 1;
    }
    target = cg_battle_roster_character(&command->battle->roster, positions[0], command->targets->characters);
    status = cg_battle_barrier_check(context->barrier, number, target);
    if (status < 0) return -1;
    if (status != 0) return 1;
    if (owner != NULL && owner->state.integers[0] == 1 && owner->state.integers[52] == 80 &&
        cg_battle_skill_status_fame(command->battle, owner, command->fame) != 1) return -1;
    if (!option(command, owner, tech, "SR:", option_scratch, &rate) ||
        !option(command, owner, tech, "CH:", option_scratch, &duration)) return -1;
    for (i = 0; i < count; ++i) {
        target = cg_battle_roster_character(&command->battle->roster, positions[i], command->targets->characters);
        if (cg_battle_character_read(command->targets->characters, target, &view) != 1) return -1;
        flags = view.type_state == 2 ? UINT32_C(0x10000000) : 0;
        entry = support_effects_entry(command, target, target_entry(command, target, positions[i]));
        if (view.type_state != 2 && entry != NULL) {
            cg_battle_entry_effects(entry, &effects);
            if (effects.work_10c < 1 && effects.work_110 < 1 && effects.work_114 < 1 &&
                effects.work_118 < 1 && effects.work_11c < 1 && effects.work_120 < 1) {
                status = view.kind == 1 || view.kind == 3 ?
                    cg_battle_status_application_character_read(command->skills->actors->characters,
                                                                target, &target_status) :
                    cg_battle_enemy_status_application_read(context->enemies, context->tactics, target, &target_status);
                if (!status || cg_battle_actor_read(command->skills->actors, target, &target_actor) != 1 ||
                    !cg_battle_status_application_bind(&target_status, command->battle, target_actor.side,
                                                        command->targets->characters, entry)) return -1;
                if (cg_battle_status_skill_inflict(&target_status, view.type_state, visual.effect, visual.override,
                        rate, duration, resistance_scratch, context->application, &flags) < 0) return -1;
            }
        }
        if (cg_battle_output_append(command->output, "%X|f%X|", (unsigned)positions[i], flags) < 0) return -1;
    }
    return cg_battle_output_append(command->output, "FF|") < 0 ? -1 : 1;
}

int cg_battle_support_cure(int position, const cg_battle_cure_context *context)
{
    const cg_battle_support_context *command;
    cg_battle_actor_state actor;
    cg_battle_character_view view;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_entry *entry;
    cg_battle_cure_result result;
    int positions[21];
    int number;
    int target;
    int count;
    int status;
    int i;
    int32_t fp;
    int32_t cost;
    int32_t rate;

    if (context == NULL || context->command == NULL || context->barrier == NULL || context->message == NULL) return -1;
    command = context->command;
    if (command->battle == NULL || command->skills == NULL || command->skills->actors == NULL ||
        command->skills->techs == NULL || command->skills->random == NULL ||
        command->targets == NULL || command->targets->characters == NULL || command->output == NULL ||
        command->experience == NULL || command->experience->skills != command->skills ||
        context->barrier->sides != command->battle->barriers ||
        context->barrier->characters != command->targets->characters || context->barrier->actors != command->skills->actors ||
        context->barrier->techs != command->skills->techs ||
        command->targets->roster != &command->battle->roster || command->targets->actors != command->skills->actors ||
        command->targets->characters->characters != command->skills->actors->characters ||
        (command->skills->techs->count != 0 && command->skills->techs->entries == NULL)) return -1;
    number = cg_battle_roster_character(&command->battle->roster, position, command->targets->characters);
    if (cg_battle_actor_read(command->skills->actors, number, &actor) != 1 || actor.action[0] != 49) return 0;
    if (cg_tech_find_index(command->skills->techs, actor.tech[0]) < 0) return 0;
    owner = cg_character_pool_get(command->skills->actors->characters, number);
    pet = cg_character_pool_pet_by_number(command->skills->actors->characters, number);
    if (owner != NULL) fp = owner->state.integers[10];
    else if (pet != NULL) fp = pet->pet.fields[10];
    else if (command->other_fp == NULL || command->other_fp(command->context, number, &fp) != 1) return -1;
    if (!cg_battle_skill_fp_cost(number, command->skills, &cost)) return -1;
    if (fp < cost) return 0;
    position = cg_battle_roster_position(&command->battle->roster, number, command->targets->characters);
    if (position < 0) return 0;
    count = cg_battle_target_select(command->targets, position, actor.target[0], 0, positions);
    if (count < 0) return -1;
    if (!cg_battle_skill_fp_cost(number, command->skills, &cost) ||
        cg_battle_output_append(command->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|",
            (unsigned)actor.tech[0], (unsigned)cost, (unsigned)command->animation, (unsigned)position) < 0) return -1;
    if ((command->battle->magic_flags & UINT32_C(0x10)) != 0 && command->battle->magic_duration > 0) {
        if (command->blocked == NULL || cg_battle_output_append_text(command->output, "FF|") < 0 ||
            cg_battle_output_append_text(command->output, "CHT|14|4|3|0|") < 0 ||
            !command->blocked(command->context, number, command->output)) return -1;
        return 1;
    }
    target = cg_battle_roster_character(&command->battle->roster, positions[0], command->targets->characters);
    status = cg_battle_barrier_check(context->barrier, number, target);
    if (status < 0) return -1;
    if (status != 0) return 1;
    if (!cg_battle_skill_attack_option(number, "SR:", command->skills, &rate)) return -1;
    for (i = 0; i < count; ++i) {
        target = cg_battle_roster_character(&command->battle->roster, positions[i], command->targets->characters);
        if (cg_battle_character_read(command->targets->characters, target, &view) != 1) continue;
        entry = support_effects_entry(command, target, target_entry(command, target, positions[i]));
        if (cg_battle_status_cure(entry, view.type_state, rate, command->skills->random,
                                    command->skills->random_context, &result) < 0 ||
            cg_battle_output_append(command->output, "%X|f%X|", (unsigned)positions[i], result.flags) < 0) return -1;
        context->message(context->context, command->battle->number, number, target, &result);
    }
    if (cg_battle_output_append(command->output, "FF|") < 0 ||
        cg_battle_skill_use(command->battle, number, command->skills, command->experience) < 0) return -1;
    return 1;
}

int cg_battle_support_random_effect(int position, const cg_battle_random_effect_context *context)
{
    const cg_battle_support_context *command;
    cg_battle_actor_state actor;
    cg_battle_character_view view;
    cg_battle_random_effect_options options;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_entry *entry;
    int number;
    int target;
    int slot;
    int side;
    int status = 0;
    int32_t fp;
    int32_t cost;

    if (context == NULL || context->command == NULL || position < 0 || position >= 20) return -1;
    command = context->command;
    if (command->battle == NULL || command->targets == NULL || command->targets->characters == NULL ||
        command->skills == NULL || command->skills->actors == NULL || command->output == NULL ||
        command->targets->roster != &command->battle->roster || command->targets->actors != command->skills->actors ||
        command->targets->characters->characters != command->skills->actors->characters) return -1;
    number = cg_battle_roster_character(&command->battle->roster, position, command->targets->characters);
    if (cg_battle_actor_read(command->skills->actors, number, &actor) != 1 || actor.action[0] != 66) return 0;
    owner = cg_character_pool_get(command->skills->actors->characters, number);
    pet = cg_character_pool_pet_by_number(command->skills->actors->characters, number);
    if (owner != NULL) fp = owner->state.integers[10];
    else if (pet != NULL) fp = pet->pet.fields[10];
    else if (command->other_fp == NULL || command->other_fp(command->context, number, &fp) != 1) return -1;
    if (!cg_battle_skill_fp_cost(number, command->skills, &cost)) return -1;
    if (fp < cost) return 0;
    if (cg_battle_skill_use(command->battle, number, command->skills, command->experience) < 0) return -1;
    if (!cg_battle_skill_random_effect_options(number, command->skills, &options)) return 0;
    target = cg_battle_target_random_effect_mode(command->targets, position, options.target_mode, options.effect);
    if (target == -2) return -1;
    if (target < 0) return 0;
    if (owner != NULL && cg_battle_skill_random_fame(command->battle, owner, command->fame) < 0) return -1;
    if (cg_battle_actor_read(command->skills->actors, number, &actor) != 1 ||
        !cg_battle_skill_fp_cost(number, command->skills, &cost) ||
        cg_battle_output_append(command->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|0|%X|a%X|",
            (unsigned)actor.tech[0], (unsigned)cost, (unsigned)options.effect, (unsigned)position) < 0) return -1;
    switch (options.effect) {
    case 0: case 1: case 2: case 3: case 4:
        if (context->status == NULL || context->status->command != command) return -1;
        status = cg_battle_support_random_status(position, target, options.effect, options.duration,
                                                    command, context->status->application);
        break;
    case 5:
        if (context->status == NULL || context->status->command != command) return -1;
        status = cg_battle_support_random_seal(position, target, options.duration, context->status);
        break;
    case 6:
        status = cg_battle_support_random_factor(position, target, options.duration, options.amount, command);
        break;
    case 7:
        status = cg_battle_support_random_position(position, target, command, context->positions);
        break;
    case 8:
        status = cg_battle_support_random_recall(position, target, command, context->exit);
        break;
    case 9:
        if (context->death == NULL || context->death->command != command) return -1;
        status = cg_battle_support_random_death(position, target, context->death);
        break;
    case 10:
        status = cg_battle_support_random_cure(position, target, command);
        break;
    case 11:
        if (context->revive == NULL || context->revive->command != command) return -1;
        status = cg_battle_support_random_revive(position, target, context->revive);
        break;
    case 12: case 13:
        if (target >= 20) break;
        if (context->sacrifice == NULL || context->sacrifice->damage == NULL ||
            context->sacrifice->damage->sacrifice == NULL ||
            context->sacrifice->damage->sacrifice->command != command) return -1;
        status = options.effect == 12 ? cg_battle_support_random_sacrifice(target, context->sacrifice) :
                                       cg_battle_support_random_full_heal(target, context->sacrifice);
        break;
    }
    if (status < 0 || cg_battle_output_append(command->output, "FF|") < 0) return -1;
    slot = cg_battle_roster_slot(&command->battle->roster, number, command->targets->characters);
    side = position >= 10;
    if (slot == 50 + side) slot = 10;
    if (slot >= 0 && slot < 11) {
        entry = &command->battle->roster.entries[side][slot];
        if (cg_battle_character_read(command->targets->characters, entry->character, &view) == 1)
            entry->fields[43] = options.turn_update;
    }
    return 1;
}

static cg_battle_entry *random_effect_entry(const cg_battle_support_context *context, int number, int position)
{
    return support_effects_entry(context, number, target_entry(context, number, position));
}

int cg_battle_support_random_status(int position, int target, int effect, int32_t duration,
                                       const cg_battle_support_context *context,
                                       const cg_battle_status_application_context *application)
{
    cg_battle_actor_state actor;
    cg_battle_entry *entry;
    cg_battle_effects effects;
    int positions[21];
    int number;
    int victim;
    int count;
    int status;
    int i;
    uint32_t flags;

    if (context == NULL || context->battle == NULL || context->skills == NULL || context->skills->actors == NULL ||
        context->targets == NULL || context->targets->characters == NULL || context->output == NULL ||
        context->targets->roster != &context->battle->roster || context->targets->actors != context->skills->actors ||
        context->targets->characters->characters != context->skills->actors->characters ||
        effect < 0 || effect > 4 || application == NULL || application->skills != context->skills ||
        (effect < 4 && application->messages_enabled && application->message == NULL)) return -1;
    number = cg_battle_roster_character(&context->battle->roster, position, context->targets->characters);
    if (cg_battle_actor_read(context->skills->actors, number, &actor) != 1 || actor.action[0] != 66) return 0;
    count = cg_battle_target_select(context->targets, position, target, 1, positions);
    if (count < 0) return -1;
    for (i = 0; i < count; ++i) {
        victim = cg_battle_roster_character(&context->battle->roster, positions[i], context->targets->characters);
        entry = random_effect_entry(context, victim, positions[i]);
        if (entry != NULL) cg_battle_entry_effects(entry, &effects);
        status = cg_battle_effects_random_status(entry == NULL ? NULL : &effects, effect, duration,
                                                   context->skills->random, context->skills->random_context, &flags);
        if (status < 0) return -1;
        if (status == 1) {
            cg_battle_entry_set_effects(entry, &effects);
            if (effect < 4 && application->messages_enabled)
                application->message(application->context, 0x2bd + effect * 2, victim, positions[i], duration);
        }
        if (cg_battle_output_append(context->output, "%X|f%X|", (unsigned)positions[i], flags) < 0) return -1;
    }
    return count;
}

int cg_battle_support_random_cure(int position, int target, const cg_battle_support_context *context)
{
    cg_battle_actor_state actor;
    cg_battle_character_view view;
    cg_battle_entry *entry;
    cg_battle_effects effects;
    int positions[21];
    int number;
    int victim;
    int count;
    int draw;
    int status;
    int applied = 0;
    int i;
    uint32_t flags;

    if (context == NULL || context->battle == NULL || context->skills == NULL || context->skills->actors == NULL ||
        context->targets == NULL || context->targets->characters == NULL || context->targets->random_u32 == NULL ||
        context->output == NULL || context->targets->roster != &context->battle->roster ||
        context->targets->actors != context->skills->actors ||
        context->targets->characters->characters != context->skills->actors->characters) return -1;
    number = cg_battle_roster_character(&context->battle->roster, position, context->targets->characters);
    if (cg_battle_actor_read(context->skills->actors, number, &actor) != 1 || actor.action[0] != 66) return 0;
    count = cg_battle_target_select(context->targets, position, target, 0, positions);
    if (count < 0) return -1;
    for (i = 0; i < count; ++i) {
        victim = cg_battle_roster_character(&context->battle->roster, positions[i], context->targets->characters);
        if (cg_battle_character_read(context->targets->characters, victim, &view) != 1) continue;
        if (!cg_battle_skill_reverse_draw(context->targets->random_u32, context->targets->random_context, &draw)) return -1;
        entry = random_effect_entry(context, victim, positions[i]);
        if (entry == NULL) continue;
        cg_battle_entry_effects(entry, &effects);
        status = cg_battle_effects_cure(&effects, 0, 1, &flags);
        if (status < 0) return -1;
        if (status == 0) continue;
        cg_battle_entry_set_effects(entry, &effects);
        if (cg_battle_output_append(context->output, "%X|f%X|", (unsigned)positions[i], flags) < 0) return -1;
        ++applied;
    }
    return applied;
}

int cg_battle_support_random_recall(int position, int target, const cg_battle_support_context *context,
                                       const cg_battle_exit_context *exit)
{
    cg_battle_actor_state actor;
    cg_battle_pet_recall_result result;
    int targets[21];
    int number;
    int count;
    int status;
    int applied = 0;
    int i;

    if (context == NULL || context->battle == NULL || context->skills == NULL || context->skills->actors == NULL ||
        context->targets == NULL || context->targets->characters == NULL || context->output == NULL ||
        context->targets->roster != &context->battle->roster || context->targets->actors != context->skills->actors ||
        context->targets->characters->characters != context->skills->actors->characters || exit == NULL ||
        exit->death == NULL || exit->death->battle != context->battle ||
        exit->death->characters != context->targets->characters || exit->death->skills != context->skills) return -1;
    number = cg_battle_roster_character(&context->battle->roster, position, context->targets->characters);
    if (cg_battle_actor_read(context->skills->actors, number, &actor) != 1 || actor.action[0] != 66) return 0;
    count = cg_battle_target_select(context->targets, position, target, 1, targets);
    if (count < 0) return -1;
    for (i = 0; i < count; ++i) {
        status = cg_battle_pet_random_recall(targets + i, exit, context->output, &result);
        if (status < 0) return -1;
        applied += status;
    }
    return applied;
}

int cg_battle_support_random_position(int position, int target, const cg_battle_support_context *context,
                                         const cg_battle_position_context *positions)
{
    cg_battle_actor_state actor;
    cg_battle_character_view view;
    cg_battle_random_position_plan plan;
    int targets[21];
    int number;
    int victim;
    int output_position;
    int status;
    int processed = 0;
    int i;

    if (context == NULL || context->battle == NULL || context->skills == NULL || context->skills->actors == NULL ||
        context->targets == NULL || context->targets->characters == NULL || context->output == NULL ||
        context->targets->roster != &context->battle->roster || context->targets->actors != context->skills->actors ||
        context->targets->characters->characters != context->skills->actors->characters || positions == NULL ||
        positions->roster != &context->battle->roster || positions->characters != context->targets->characters ||
        positions->output != context->output) return -1;
    number = cg_battle_roster_character(&context->battle->roster, position, context->targets->characters);
    if (cg_battle_actor_read(context->skills->actors, number, &actor) != 1 || actor.action[0] != 66) return 0;
    status = cg_battle_target_select(context->targets, position, target, 1, targets);
    if (status < 0) return -1;
    if (status == 0) return 0;
    status = cg_battle_position_random_plan(position, context->battle->type, targets, positions, &plan);
    if (status <= 0) return status;
    for (i = 0; i < 10; ++i) {
        if (plan.positions[i] < 0) continue;
        victim = cg_battle_roster_character(&context->battle->roster, plan.positions[i], context->targets->characters);
        if (cg_battle_character_read(context->targets->characters, victim, &view) != 1) continue;
        if (cg_battle_position_random_swap(plan.positions[i], positions, &output_position) != 1) return -1;
        if (plan.positions[i] == plan.caster_positions[i]) output_position = plan.positions[i];
        if (cg_battle_output_append(context->output, "%X|", (unsigned)output_position) < 0) return -1;
        ++processed;
    }
    return processed;
}

int cg_battle_support_random_factor(int position, int target, int32_t duration, int32_t amount,
                                       const cg_battle_support_context *context)
{
    cg_battle_actor_state actor;
    cg_battle_character_view view;
    cg_battle_entry *entry;
    int positions[21];
    int number;
    int victim;
    int slot;
    int count;
    int applied = 0;
    int i;

    if (context == NULL || context->battle == NULL || context->skills == NULL || context->skills->actors == NULL ||
        context->targets == NULL || context->targets->characters == NULL || context->output == NULL ||
        context->targets->roster != &context->battle->roster || context->targets->actors != context->skills->actors ||
        context->targets->characters->characters != context->skills->actors->characters) return -1;
    number = cg_battle_roster_character(&context->battle->roster, position, context->targets->characters);
    if (cg_battle_actor_read(context->skills->actors, number, &actor) != 1 || actor.action[0] != 66) return 0;
    count = cg_battle_target_select(context->targets, position, target, 1, positions);
    if (count < 0) return -1;
    for (i = 0; i < count; ++i) {
        victim = cg_battle_roster_character(&context->battle->roster, positions[i], context->targets->characters);
        if (cg_battle_character_read(context->targets->characters, victim, &view) != 1 || (view.flags & 1u) != 0)
            continue;
        slot = cg_battle_roster_slot(&context->battle->roster, victim, context->targets->characters);
        if (slot < 0 || slot >= 10) continue;
        entry = &context->battle->roster.entries[positions[i] >= 10][slot];
        if (cg_battle_character_read(context->targets->characters, entry->character, &view) != 1 ||
            entry->fields[44] > 0) continue;
        entry->fields[45] = amount;
        entry->fields[44] = duration;
        if (cg_battle_output_append(context->output, "%X|", (unsigned)positions[i]) < 0) return -1;
        ++applied;
    }
    return applied;
}

int cg_battle_support_random_seal(int position, int target, int32_t duration,
                                     const cg_battle_status_skill_context *context)
{
    const cg_battle_support_context *command;
    cg_battle_actor_state caster;
    cg_battle_status_application_actor actor;
    cg_battle_entry *entry;
    int positions[21];
    int number;
    int victim;
    int side = 1;
    int slot;
    int count;
    int blocked;
    int status;
    int i;
    int j;
    uint32_t flags;

    if (context == NULL || context->command == NULL || context->application == NULL) return -1;
    command = context->command;
    if (command->battle == NULL || command->targets == NULL || command->targets->characters == NULL ||
        command->skills == NULL || command->skills->actors == NULL || command->output == NULL ||
        command->targets->roster != &command->battle->roster || command->targets->actors != command->skills->actors ||
        command->targets->characters->characters != command->skills->actors->characters ||
        context->application->skills != command->skills) return -1;
    number = cg_battle_roster_character(&command->battle->roster, position, command->targets->characters);
    if (cg_battle_actor_read(command->skills->actors, number, &caster) != 1 || caster.action[0] != 66) return 0;
    count = cg_battle_target_select(command->targets, position, target, 1, positions);
    if (count < 0) return -1;
    for (i = 0; i < count; ++i) {
        flags = 0;
        victim = cg_battle_roster_character(&command->battle->roster, positions[i], command->targets->characters);
        entry = random_effect_entry(command, victim, positions[i]);
        blocked = entry == NULL;
        if (entry != NULL) for (j = 65; j <= 70; ++j) if (entry->fields[j] > 0) blocked = 1;
        if (!blocked) {
            if (positions[i] < 10) side = 0;
            else side |= positions[i] != 10;
            slot = cg_battle_roster_slot(&command->battle->roster, victim, command->targets->characters);
            status = cg_battle_status_application_character_read(command->skills->actors->characters, victim, &actor);
            if (!status) status = cg_battle_enemy_status_application_read(context->enemies, context->tactics, victim, &actor);
            if (!status) return -1;
            actor.effects_entry = entry;
            actor.roster_entry = slot >= 0 && slot < 10 ? &command->battle->roster.entries[side][slot] : NULL;
            actor.slot = positions[i];
            if (cg_battle_status_random_seal(&actor, duration, context->application, command->battle,
                                                command->experience, &flags) < 0) return -1;
        }
        if (cg_battle_output_append(command->output, "%X|f%X|", (unsigned)positions[i], flags) < 0) return -1;
    }
    return count;
}

int cg_battle_support_forced_death(int position, const cg_battle_forced_death_context *context)
{
    const cg_battle_support_context *command;
    cg_battle_actor_state actor;
    cg_battle_character_view view;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_physical_death_result death;
    int positions[21];
    int number;
    int target;
    int count;
    int draw;
    int succeeded;
    int i;
    int32_t fp;
    int32_t cost;
    int32_t rate;
    uint32_t flags;

    if (context == NULL || context->command == NULL || context->death == NULL ||
        context->death->settlement == NULL || context->death->settlement->death == NULL || context->message == NULL)
        return -1;
    command = context->command;
    if (command->battle == NULL || command->skills == NULL || command->skills->actors == NULL ||
        command->skills->random == NULL || command->targets == NULL || command->targets->characters == NULL ||
        command->output == NULL || command->targets->roster != &command->battle->roster ||
        command->targets->actors != command->skills->actors ||
        command->targets->characters->characters != command->skills->actors->characters ||
        context->death->settlement->death->battle != command->battle ||
        context->death->settlement->death->characters != command->targets->characters ||
        context->death->settlement->death->skills != command->skills) return -1;
    number = cg_battle_roster_character(&command->battle->roster, position, command->targets->characters);
    if (cg_battle_actor_read(command->skills->actors, number, &actor) != 1 || actor.action[0] != 73) return 0;
    owner = cg_character_pool_get(command->skills->actors->characters, number);
    pet = cg_character_pool_pet_by_number(command->skills->actors->characters, number);
    if (owner != NULL) fp = owner->state.integers[10];
    else if (pet != NULL) fp = pet->pet.fields[10];
    else if (command->other_fp == NULL || command->other_fp(command->context, number, &fp) != 1) return -1;
    if (!cg_battle_skill_fp_cost(number, command->skills, &cost)) return -1;
    if (fp < cost) return 0;
    count = cg_battle_target_select(command->targets, position, actor.target[0], 0, positions);
    if (count < 0) return -1;
    if (count == 0) return 0;
    if (!cg_battle_skill_fp_cost(number, command->skills, &cost) ||
        cg_battle_output_append(command->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|",
            (unsigned)actor.tech[0], (unsigned)cost, (unsigned)command->animation, (unsigned)position) < 0) return -1;
    if ((command->battle->magic_flags & UINT32_C(0x10)) != 0 && command->battle->magic_duration > 0) {
        if (command->blocked == NULL || cg_battle_output_append_text(command->output, "FF|") < 0 ||
            cg_battle_output_append_text(command->output, "CHT|14|4|3|0|") < 0 ||
            !command->blocked(command->context, number, command->output)) return -1;
        return 1;
    }
    if (!cg_battle_skill_attack_option(number, "SR:", command->skills, &rate)) return -1;
    for (i = 0; i < count; ++i) {
        target = cg_battle_roster_character(&command->battle->roster, positions[i], command->targets->characters);
        if (cg_battle_character_read(command->targets->characters, target, &view) != 1) continue;
        draw = command->skills->random(command->skills->random_context, 0, 99);
        if (draw < 0 || draw > 99) return -1;
        succeeded = draw < rate;
        if (context->message(context->context, command->battle->number, target, rate, succeeded) != 1) return -1;
        flags = 0;
        if (succeeded) {
            if (cg_battle_settlement_forced_normal_death(target, number, context->death,
                                                        context->notifications, &death) < 0) return -1;
            flags = death.flags;
        }
        if (cg_battle_output_append(command->output, "%X|f%X|", (unsigned)positions[i], flags) < 0) return -1;
    }
    if (cg_battle_skill_use(command->battle, number, command->skills, command->experience) < 0 ||
        cg_battle_output_append(command->output, "FF|") < 0) return -1;
    return 1;
}

int cg_battle_support_random_death(int position, int target, const cg_battle_sacrifice_context *context)
{
    const cg_battle_support_context *command;
    cg_battle_actor_state actor;
    cg_battle_character_view view;
    cg_battle_physical_death_result death;
    int positions[21];
    int number;
    int victim;
    int count;
    int draw;
    int processed = 0;
    int i;

    if (context == NULL || context->command == NULL || context->death == NULL ||
        context->death->settlement == NULL || context->death->settlement->death == NULL) return -1;
    command = context->command;
    if (command->battle == NULL || command->skills == NULL || command->skills->actors == NULL ||
        command->targets == NULL || command->targets->characters == NULL || command->targets->random_u32 == NULL ||
        command->output == NULL || command->targets->roster != &command->battle->roster ||
        command->targets->actors != command->skills->actors ||
        command->targets->characters->characters != command->skills->actors->characters ||
        context->death->settlement->death->battle != command->battle ||
        context->death->settlement->death->characters != command->targets->characters ||
        context->death->settlement->death->skills != command->skills) return -1;
    number = cg_battle_roster_character(&command->battle->roster, position, command->targets->characters);
    if (cg_battle_actor_read(command->skills->actors, number, &actor) != 1 || actor.action[0] != 66) return 0;
    count = cg_battle_target_select(command->targets, position, target, 0, positions);
    if (count < 0) return -1;
    for (i = 0; i < count; ++i) {
        victim = cg_battle_roster_character(&command->battle->roster, positions[i], command->targets->characters);
        if (cg_battle_character_read(command->targets->characters, victim, &view) != 1) continue;
        if (!cg_battle_skill_reverse_draw(command->targets->random_u32, command->targets->random_context, &draw) ||
            cg_battle_settlement_random_death_prepare(victim, number, context->death->settlement,
                                                        context->notifications, &death) != 1 ||
            cg_battle_settlement_random_death_resolve(victim, number, context->death, &death.resolution) < 0 ||
            cg_battle_output_append(command->output, "%X|f%X|", (unsigned)positions[i], death.flags) < 0) return -1;
        ++processed;
    }
    return processed;
}

static void sacrifice_synchronize(void *context, cg_battle_hit_actor *actor)
{
    const cg_battle_sacrifice_context *access = context;

    cg_battle_hit_character_synchronize(access->command->skills->actors->characters, actor);
    cg_battle_enemy_hit_synchronize(access->death->settlement->enemies, actor);
}

static int sacrifice_target(int caster, int target, int position, int32_t damage, int random_effect,
                                         cg_battle_sacrifice_hit_state *state,
                                         const cg_battle_sacrifice_context *context,
                                         cg_battle_physical_death_result *result)
{
    const cg_battle_support_context *command;
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    cg_battle_entry *entry;
    cg_battle_effects effects;
    cg_battle_hit_actor actor;
    cg_battle_hit_context hit = {0};
    uint32_t flags;
    int severity;

    if (context == NULL || context->command == NULL || context->death == NULL ||
        context->death->settlement == NULL || context->death->settlement->death == NULL ||
        state == NULL || result == NULL) return -1;
    command = context->command;
    if (command->battle == NULL || command->targets == NULL || command->targets->characters == NULL ||
        command->skills == NULL || command->skills->actors == NULL ||
        command->targets->roster != &command->battle->roster || command->targets->actors != command->skills->actors ||
        command->targets->characters->characters != command->skills->actors->characters ||
        context->death->settlement->death->battle != command->battle ||
        context->death->settlement->death->characters != command->targets->characters ||
        context->death->settlement->death->skills != command->skills) return -1;
    characters = command->skills->actors->characters;
    entry = support_effects_entry(command, target, target_entry(command, target, position));
    if (entry != NULL) cg_battle_entry_effects(entry, &effects);
    if (!cg_battle_hit_character_read(characters, target, 0, 0, entry == NULL ? NULL : &effects, &actor) &&
        !cg_battle_enemy_hit_read(context->death->settlement->enemies, target, 0, 0,
                                     entry == NULL ? NULL : &effects, &actor)) return 0;
    hit.synchronize = sacrifice_synchronize;
    hit.context = (void *)context;
    severity = cg_battle_hit_sacrifice(&actor, damage, state, &hit, &flags);
    if (severity < 0) return -1;
    owner = cg_character_pool_get(characters, target);
    if (owner != NULL) {
        owner->state.integers[35] = actor.damage_count;
        owner->work_760 = actor.overkill;
    } else {
        pet = cg_character_pool_pet_by_number(characters, target);
        if (pet != NULL) {
            pet->pet.fields[35] = actor.damage_count;
            pet->work_760 = actor.overkill;
        } else {
            enemy = cg_battle_enemy_get(context->death->settlement->enemies, target);
            if (enemy == NULL) return -1;
            enemy->state.integers[35] = actor.damage_count;
            enemy->actor.overkill = actor.overkill;
        }
    }
    if (entry != NULL) cg_battle_entry_set_effects(entry, &effects);
    memset(result, 0, sizeof(*result));
    result->flags = flags;
    result->pet_change.owner = result->pet_change.previous_pet = -1;
    if (actor.hp < 1) {
        int status = random_effect ?
            cg_battle_settlement_random_sacrifice_target_death(target, caster, severity != 0, flags,
                                                                  context->death, context->notifications, result) :
            cg_battle_settlement_sacrifice_target_death(target, caster, severity != 0, flags,
                                                           context->death, context->notifications, result);

        if (status < 0) return -1;
    }
    return 1;
}

int cg_battle_support_sacrifice_target(int caster, int target, int position, int32_t damage,
                                         cg_battle_sacrifice_hit_state *state,
                                         const cg_battle_sacrifice_context *context,
                                         cg_battle_physical_death_result *result)
{
    return sacrifice_target(caster, target, position, damage, 0, state, context, result);
}

int cg_battle_support_random_sacrifice_target(int caster, int target, int position, int32_t damage,
                                                cg_battle_sacrifice_hit_state *state,
                                                const cg_battle_sacrifice_context *context,
                                                cg_battle_physical_death_result *result)
{
    return sacrifice_target(caster, target, position, damage, 1, state, context, result);
}

int cg_battle_support_random_sacrifice_hits(int position, const cg_battle_sacrifice_damage_context *equipment)
{
    const cg_battle_sacrifice_context *context;
    const cg_battle_support_context *command;
    cg_battle_character_view source;
    cg_battle_character_view view;
    cg_battle_physical_death_result death;
    cg_battle_sacrifice_hit_state state = {0};
    cg_battle_equipment_wear_scan scans[2];
    cg_battle_equipment_restore_result restored;
    cg_battle_equipment_flag_result durability;
    cg_battle_equipment_aftermath_result aftermath;
    int positions[21];
    int number;
    int target;
    int count;
    int status;
    int i;
    int32_t amount;
    uint32_t flags;
    size_t scan_count;

    if (equipment == NULL || equipment->sacrifice == NULL || position < 0 || position >= 20) return -1;
    context = equipment->sacrifice;
    command = context->command;
    if (command == NULL || command->battle == NULL || command->targets == NULL ||
        command->targets->characters == NULL || command->skills == NULL || command->skills->actors == NULL ||
        command->output == NULL || context->death == NULL || context->death->settlement == NULL ||
        context->death->settlement->death == NULL ||
        command->targets->roster != &command->battle->roster || command->targets->actors != command->skills->actors ||
        command->targets->characters->characters != command->skills->actors->characters ||
        context->death->settlement->death->battle != command->battle ||
        context->death->settlement->death->characters != command->targets->characters ||
        context->death->settlement->death->skills != command->skills ||
        equipment->wear == NULL || equipment->floors == NULL || equipment->hints == NULL ||
        equipment->protection == NULL || equipment->types == NULL || equipment->aftermath == NULL ||
        equipment->hints->characters != command->skills->actors->characters ||
        equipment->protection->characters != command->skills->actors->characters ||
        equipment->types->characters != command->skills->actors->characters ||
        equipment->protection->enemies != context->death->settlement->enemies ||
        equipment->types->enemies != context->death->settlement->enemies ||
        equipment->protection->items != equipment->types->items ||
        equipment->aftermath->enemies != context->death->settlement->enemies ||
        equipment->aftermath->floors != equipment->floors ||
        equipment->hints->output != command->output || equipment->protection->output != command->output) return -1;
    number = cg_battle_roster_character(&command->battle->roster, position, command->targets->characters);
    if (cg_battle_character_read(command->targets->characters, number, &source) != 1) return 0;
    count = cg_battle_target_select(command->targets, position, position < 10 ? 41 : 40, 0, positions);
    if (count <= 0) return count;
    amount = source.hp / count;
    if (amount < 1) amount = 1;
    if (cg_battle_output_append(command->output, "%X|", (unsigned)position) < 0) return -1;
    for (i = 0; i < count; ++i) {
        target = cg_battle_roster_character(&command->battle->roster, positions[i], command->targets->characters);
        if (cg_battle_character_read(command->targets->characters, target, &view) != 1) continue;
        status = cg_battle_support_random_sacrifice_target(number, target, positions[i], amount, &state, context, &death);
        if (status < 0) return -1;
        if (status == 0) continue;
        flags = death.flags;
        if (!death.resolution.removed || view.kind == 1 || view.kind == 3) {
            if (cg_battle_equipment_wear_hit_output(command->skills->actors->characters, target,
                    equipment->wear, equipment->floors, equipment->hints, scans, &scan_count) < 0 ||
                cg_battle_equipment_restore_actors(number, target, context->death->settlement->enemies,
                    equipment->floors, equipment->protection, equipment->types, &restored, &durability) < 0) return -1;
            flags += durability.flags;
        }
        if (cg_battle_output_append(command->output, "%X|f%X|d%X|", (unsigned)positions[i], flags,
                                       (unsigned)amount) < 0) return -1;
        if ((!death.resolution.removed || view.kind == 1 || view.kind == 3) &&
            cg_battle_equipment_aftermath(number, target, equipment->aftermath, &aftermath) < 0) return -1;
    }
    return count;
}

static int random_sacrifice_finish(int position, int number, const cg_battle_random_sacrifice_context *context)
{
    const cg_battle_sacrifice_context *sacrifice;
    const cg_battle_support_context *command;
    cg_battle_death_pet_change pet_change;
    cg_battle_death_resolution_result resolution;
    cg_battle_duel_escape_result duel;
    cg_battle_duel_update score;
    int notify;

    if (context == NULL || context->damage == NULL || context->damage->sacrifice == NULL ||
        context->damage->sacrifice->command == NULL) return -1;
    sacrifice = context->damage->sacrifice;
    command = sacrifice->command;
    if (command->battle == NULL || command->targets == NULL) return -1;
    if (cg_battle_settlement_random_self_prepare(number, sacrifice->death, sacrifice->notifications, &pet_change) < 0)
        return -1;
    if (command->battle->type == 2) {
        if (cg_battle_settlement_duel_sacrifice(number, sacrifice->death->settlement, &duel) < 0 ||
            cg_battle_settlement_duel_score(position / 10, position % 10, sacrifice->death->settlement->enemies,
                sacrifice->death->settlement->death, &score, &notify) < 0) return -1;
        if (notify && context->score_updated != NULL)
            (void)context->score_updated(context->context, &score);
    }
    if (cg_battle_settlement_random_self_exit(number, sacrifice->death, &resolution) < 0) return -1;
    return 1;
}

int cg_battle_support_random_sacrifice(int position, const cg_battle_random_sacrifice_context *context)
{
    const cg_battle_support_context *command;
    int number;
    int count;

    if (context == NULL || context->damage == NULL || context->damage->sacrifice == NULL ||
        context->damage->sacrifice->command == NULL) return -1;
    command = context->damage->sacrifice->command;
    if (command->battle == NULL || command->targets == NULL) return -1;
    number = cg_battle_roster_character(&command->battle->roster, position, command->targets->characters);
    count = cg_battle_support_random_sacrifice_hits(position, context->damage);
    if (count <= 0) return count;
    return random_sacrifice_finish(position, number, context) < 0 ? -1 : count;
}

int cg_battle_support_random_full_heal(int position, const cg_battle_random_sacrifice_context *context)
{
    const cg_battle_sacrifice_context *sacrifice;
    const cg_battle_support_context *command;
    cg_battle_character_view view;
    int positions[21];
    int number;
    int target;
    int count;
    int status;
    int i;
    int32_t amount;

    if (context == NULL || context->damage == NULL || context->damage->sacrifice == NULL ||
        position < 0 || position >= 20) return -1;
    sacrifice = context->damage->sacrifice;
    command = sacrifice->command;
    if (command == NULL || command->battle == NULL || command->targets == NULL ||
        command->targets->characters == NULL || command->skills == NULL || command->skills->actors == NULL ||
        command->output == NULL || sacrifice->death == NULL || sacrifice->death->settlement == NULL ||
        sacrifice->death->settlement->death == NULL ||
        command->targets->roster != &command->battle->roster || command->targets->actors != command->skills->actors ||
        command->targets->characters->characters != command->skills->actors->characters ||
        sacrifice->death->settlement->death->battle != command->battle ||
        sacrifice->death->settlement->death->characters != command->targets->characters ||
        sacrifice->death->settlement->death->skills != command->skills) return -1;
    count = cg_battle_target_select(command->targets, position, position < 10 ? 40 : 41, 0, positions);
    if (count < 0) return -1;
    number = cg_battle_roster_character(&command->battle->roster, position, command->targets->characters);
    if (cg_battle_character_read(command->targets->characters, number, &view) != 1) return 0;
    if (cg_battle_output_append(command->output, "%X|", (unsigned)position) < 0) return -1;
    for (i = 0; i < count; ++i) {
        if (positions[i] == position) continue;
        target = cg_battle_roster_character(&command->battle->roster, positions[i], command->targets->characters);
        status = cg_battle_heal_random_full_target(command->skills->actors->characters,
                                                     sacrifice->death->settlement->enemies, target, &amount);
        if (status < 0) return -1;
        if (status == 0) continue;
        if (cg_battle_output_append(command->output, "%X|f1|d%X|", (unsigned)positions[i], (unsigned)amount) < 0)
            return -1;
    }
    return random_sacrifice_finish(position, number, context);
}

static int sacrifice(int position, int action, const cg_battle_sacrifice_context *context,
                         const cg_battle_sacrifice_damage_context *equipment)
{
    const cg_battle_support_context *command;
    cg_battle_actor_state actor;
    cg_battle_character_view view;
    cg_battle_physical_death_result death;
    cg_battle_sacrifice_hit_state hit_state = {0};
    cg_battle_equipment_wear_scan scans[2];
    cg_battle_equipment_restore_result restored;
    cg_battle_equipment_flag_result durability;
    cg_battle_equipment_aftermath_result aftermath;
    cg_battle_status_actor target_status;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    int positions[21];
    int number;
    int target;
    int count;
    int recipients = 0;
    int status;
    int i;
    int32_t fp;
    int32_t cost;
    int32_t rate;
    int32_t amount;
    int32_t option_scratch[2] = {0, 0};
    uint32_t flags;
    size_t scan_count;

    if (context == NULL || context->command == NULL || context->death == NULL ||
        context->death->settlement == NULL || context->death->settlement->death == NULL) return -1;
    command = context->command;
    if (command->battle == NULL || command->skills == NULL || command->skills->actors == NULL ||
        command->targets == NULL || command->targets->characters == NULL || command->output == NULL ||
        command->targets->roster != &command->battle->roster || command->targets->actors != command->skills->actors ||
        command->targets->characters->characters != command->skills->actors->characters ||
        context->death->settlement->death->battle != command->battle ||
        context->death->settlement->death->characters != command->targets->characters ||
        context->death->settlement->death->skills != command->skills) return -1;
    if (equipment != NULL && (equipment->wear == NULL || equipment->floors == NULL || equipment->hints == NULL ||
        equipment->protection == NULL || equipment->types == NULL || equipment->aftermath == NULL ||
        equipment->hints->characters != command->skills->actors->characters ||
        equipment->protection->characters != command->skills->actors->characters ||
        equipment->types->characters != command->skills->actors->characters ||
        equipment->protection->enemies != context->death->settlement->enemies ||
        equipment->types->enemies != context->death->settlement->enemies ||
        equipment->protection->items != equipment->types->items ||
        equipment->aftermath->enemies != context->death->settlement->enemies ||
        equipment->aftermath->floors != equipment->floors ||
        equipment->hints->output != command->output || equipment->protection->output != command->output)) return -1;
    number = cg_battle_roster_character(&command->battle->roster, position, command->targets->characters);
    if (cg_battle_actor_read(command->skills->actors, number, &actor) != 1 ||
        actor.action[0] != action) return 0;
    owner = cg_character_pool_get(command->skills->actors->characters, number);
    pet = cg_character_pool_pet_by_number(command->skills->actors->characters, number);
    if (owner != NULL) fp = owner->state.integers[10];
    else if (pet != NULL) fp = pet->pet.fields[10];
    else if (command->other_fp == NULL || command->other_fp(command->context, number, &fp) != 1) return -1;
    if (!cg_battle_skill_fp_cost(number, command->skills, &cost)) return -1;
    if (fp < cost) return 0;
    count = cg_battle_target_select(command->targets, position,
                                      equipment == NULL ? (position > 9 ? 41 : 40) : (position < 10 ? 41 : 40),
                                      0, positions);
    if (count < 0) return -1;
    if (count == 0) return 0;
    if (!cg_battle_skill_fp_cost(number, command->skills, &cost) ||
        cg_battle_output_append(command->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|",
            (unsigned)actor.tech[0], (unsigned)cost, (unsigned)command->animation, (unsigned)position) < 0) return -1;
    amount = 0;
    if (action == 82) {
        if (command->skills->techs == NULL ||
            (command->skills->techs->count != 0 && command->skills->techs->entries == NULL)) return -1;
        if (cg_tech_find_index(command->skills->techs, actor.tech[0]) < 0) return 1;
    } else {
        if (!cg_battle_skill_attack_option(number, "SR:", command->skills, &rate) ||
            cg_battle_character_read(command->targets->characters, number, &view) != 1) return -1;
        if (equipment != NULL) recipients = count;
        else for (i = 0; i < count; ++i) if (positions[i] != position) ++recipients;
        if (recipients < 1) recipients = 1;
        amount = view.hp / recipients;
        if (amount < 1) amount = 1;
    }
    for (i = 0; i < count; ++i) {
        if (equipment == NULL && positions[i] == position) continue;
        target = cg_battle_roster_character(&command->battle->roster, positions[i], command->targets->characters);
        if (equipment == NULL) {
            status = cg_battle_heal_sacrifice_target(command->skills->actors->characters,
                                                       context->death->settlement->enemies, target, amount);
            flags = 1;
        } else {
            if (cg_battle_character_read(command->targets->characters, target, &view) != 1) continue;
            if (action == 82) {
                if (!cg_battle_status_character_read(command->skills->actors->characters, target, &target_status) &&
                    !cg_battle_enemy_status_read(context->death->settlement->enemies, target, &target_status)) continue;
                if (!cg_battle_skill_direct_damage_option(number, view.hp, target_status.maximum_hp,
                                                              option_scratch, command->skills, &amount)) return -1;
            }
            status = cg_battle_support_sacrifice_target(number, target, positions[i], amount, &hit_state, context, &death);
            if (status < 0) return -1;
            if (status == 0) continue;
            flags = death.flags;
            if (!death.resolution.removed || view.kind == 1 || view.kind == 3) {
                if (cg_battle_equipment_wear_hit_output(command->skills->actors->characters, target,
                        equipment->wear, equipment->floors, equipment->hints, scans, &scan_count) < 0 ||
                    cg_battle_equipment_restore_actors(number, target, context->death->settlement->enemies,
                        equipment->floors, equipment->protection, equipment->types, &restored, &durability) < 0) return -1;
                flags += durability.flags;
            }
        }
        if (status < 0) return -1;
        if (status == 0) continue;
        if (cg_battle_output_append(command->output, "%X|f%X|d%X|", (unsigned)positions[i], flags, (unsigned)amount) < 0)
            return -1;
        if (equipment != NULL && (!death.resolution.removed || view.kind == 1 || view.kind == 3) &&
            cg_battle_equipment_aftermath(number, target, equipment->aftermath, &aftermath) < 0) return -1;
    }
    if (cg_battle_skill_use(command->battle, number, command->skills, command->experience) < 0 ||
        (action != 82 && cg_battle_settlement_sacrifice_death(number, context->death, context->notifications, &death) < 0) ||
        cg_battle_output_append(command->output, "FF|") < 0) return -1;
    return 1;
}

int cg_battle_support_sacrifice_heal(int position, const cg_battle_sacrifice_context *context)
{
    return sacrifice(position, 79, context, NULL);
}

int cg_battle_support_sacrifice_damage(int position, const cg_battle_sacrifice_damage_context *context)
{
    if (context == NULL) return -1;
    return sacrifice(position, 78, context->sacrifice, context);
}

int cg_battle_support_direct_damage(int position, const cg_battle_sacrifice_damage_context *context)
{
    if (context == NULL) return -1;
    return sacrifice(position, 82, context->sacrifice, context);
}

int cg_battle_support_bind_summon_generation(cg_battle_summon_context *summon,
                                               cg_battle_enemy_generation_access *generation)
{
    const cg_character_pet_source_context *source;

    if (summon == NULL || summon->command == NULL || summon->command->skills == NULL || summon->finish == NULL ||
        generation == NULL || generation->generation == NULL || generation->generation->source == NULL ||
        generation->reserve == NULL || generation->release == NULL || summon->enemies == NULL ||
        summon->enemies != generation->store || summon->finish->items != generation->generation->items ||
        (summon->context != NULL && summon->context != generation)) return 0;
    source = generation->generation->source;
    if (summon->definitions == NULL || summon->definitions != source->enemies ||
        source->random != summon->command->skills->random ||
        source->random_context != summon->command->skills->random_context) return 0;
    summon->generate = cg_battle_enemy_summon_generate;
    summon->context = generation;
    return 1;
}

int cg_battle_support_summon(int position, const cg_battle_summon_context *context)
{
    const cg_battle_support_context *command;
    cg_battle_actor_state actor;
    cg_battle_enemy *caster;
    cg_battle_enemy *enemy;
    int slots[10];
    int positions[10];
    int number;
    int generated;
    int selected;
    int alternative;
    int definition;
    int count;
    int slot;
    int status;
    int draw;
    int i;
    int32_t cost;
    int32_t requested;
    uint32_t flags = 1;

    if (context == NULL || context->command == NULL || context->enemies == NULL || context->definitions == NULL ||
        context->entry == NULL || context->finish == NULL || context->generate == NULL) return -1;
    command = context->command;
    if (command->battle == NULL || command->skills == NULL || command->skills->actors == NULL ||
        command->targets == NULL || command->targets->characters == NULL || command->output == NULL ||
        command->targets->roster != &command->battle->roster || command->targets->actors != command->skills->actors ||
        command->targets->characters->characters != command->skills->actors->characters ||
        context->entry->battle != command->battle || context->entry->characters != command->targets->characters ||
        context->entry->actors != command->skills->actors || context->finish->output != command->output ||
        (context->definitions->count != 0 && context->definitions->entries == NULL)) return -1;
    number = cg_battle_roster_character(&command->battle->roster, position, command->targets->characters);
    if (cg_battle_actor_read(command->skills->actors, number, &actor) != 1 || actor.action[0] != 81) return 0;
    caster = cg_battle_enemy_get(context->enemies, number);
    if (caster == NULL || caster->state.integers[0] != 2) return 0;
    selected = caster->work_83c[0];
    alternative = caster->work_83c[1];
    if (!cg_battle_skill_fp_cost(number, command->skills, &cost) ||
        cg_battle_output_append(command->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|",
            (unsigned)actor.tech[0], (unsigned)cost, (unsigned)command->animation, (unsigned)position) < 0) return -1;
    if (selected == 0 && alternative == 0) goto finish;
    if (selected == 0) selected = alternative;
    else if (alternative != 0) {
        if (command->skills->random == NULL) return -1;
        draw = command->skills->random(command->skills->random_context, 0, 1);
        if (draw < 0 || draw > 1) return -1;
        if (draw != 0) selected = alternative;
    }
    definition = cg_enemy_find_index((void *)context->definitions, selected);
    count = cg_battle_roster_summon_slots(&command->battle->roster, command->targets->characters, slots, positions);
    if (count < 0) return -1;
    if (count == 0) goto finish;
    if (!cg_battle_skill_attack_rate(number, command->skills, &requested)) return -1;
    if (requested < count) count = requested;
    for (i = 0; i < count; ++i) {
        generated = -1;
        status = context->generate(context->context, command->battle->number, definition, &generated);
        if (status < 0) return -1;
        if (status == 0) continue;
        enemy = cg_battle_enemy_get(context->enemies, generated);
        if (enemy == NULL) continue;
        slot = -1;
        status = cg_battle_entry_begin(generated, 1, slots[i], context->entry, &slot);
        if (status == 0) {
            if (cg_battle_enemy_summon_finish(enemy, &command->battle->roster.entries[1][slot], positions[i],
                                                &flags, context->finish) == 1) continue;
            status = -1;
        }
        if (context->generate == cg_battle_enemy_summon_generate) {
            const cg_battle_enemy_generation_access *access = context->context;

            if (access->release(access->context, generated) != 1) return -1;
            if (slot >= 0 && slot < 10 && command->battle->roster.entries[1][slot].character == generated)
                cg_battle_entry_reset(&command->battle->roster.entries[1][slot]);
        }
        if (status < 0) return -1;
    }
finish:
    return cg_battle_output_append(command->output, "FF|") < 0 ? -1 : 1;
}

int cg_battle_support_sabotage(int position, const cg_battle_sabotage_command_context *context)
{
    const cg_battle_support_context *command;
    const cg_battle_equipment_flag_context *types;
    cg_battle_actor_state actor;
    cg_battle_character_view view;
    cg_battle_sabotage_selection selection;
    cg_battle_sabotage_result result;
    cg_battle_sabotage_context equipment;
    cg_battle_sabotage_message_context message_context;
    char message_data[258];
    cg_battle_output message = {message_data, sizeof(message_data), 0, NULL};
    int positions[21];
    int number;
    int target;
    int target_position;
    int source_position = position;
    int draw;
    int status;
    int temporary;
    int i;
    int32_t rate;
    int32_t cost;

    if (context == NULL || context->command == NULL || context->equipment == NULL ||
        context->equipment->types == NULL || context->equipment->removal == NULL ||
        context->equipment->protection == NULL || context->snapshot == NULL || context->counter == NULL) return -1;
    command = context->command;
    types = context->equipment->types;
    if (command->battle == NULL || command->skills == NULL || command->skills->actors == NULL ||
        command->skills->random == NULL || command->targets == NULL || command->targets->characters == NULL ||
        command->output == NULL ||
        command->targets->roster != &command->battle->roster || command->targets->actors != command->skills->actors ||
        command->targets->characters->characters != command->skills->actors->characters ||
        types->characters != command->skills->actors->characters || context->equipment->removal->skills != command->skills ||
        context->snapshot->roster != &command->battle->roster ||
        context->snapshot->characters != command->targets->characters || context->snapshot->enemies != types->enemies ||
        context->snapshot->output != command->output) return -1;
    number = cg_battle_roster_character(&command->battle->roster, position, command->targets->characters);
    if (cg_battle_actor_read(command->skills->actors, number, &actor) != 1 || actor.action[0] != 75) return 0;
    draw = command->skills->random(command->skills->random_context, 1, 20);
    if (draw < 1 || draw > 20) return -1;
    status = cg_battle_target_select(command->targets, position, actor.target[0], 1, positions);
    if (status < 0) return -1;
    if (status == 0) return 0;
    target_position = positions[0];
    target = cg_battle_roster_character(&command->battle->roster, target_position, command->targets->characters);
    if (cg_battle_character_read(command->targets->characters, target, &view) != 1) return 0;
    if (!cg_battle_skill_fp_cost(number, command->skills, &cost) ||
        cg_battle_output_append(command->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|",
            (unsigned)actor.tech[0], (unsigned)cost, (unsigned)command->animation, (unsigned)position) < 0) return -1;
    status = cg_battle_equipment_sabotage_select(types->characters, types->enemies, target, draw, &selection);
    if (status < 0) return -1;
    message_data[0] = '\0';
    message_context.characters = types->characters;
    message_context.enemies = types->enemies;
    message_context.messages = context->equipment->protection->messages;
    message_context.output = &message;
    equipment = *context->equipment;
    equipment.message = cg_battle_equipment_sabotage_message;
    equipment.context = &message_context;
    if (status == 1) {
        if (!cg_battle_skill_attack_option(number, "SR:", command->skills, &rate)) return -1;
        draw = command->skills->random(command->skills->random_context, 0, 99);
        if (draw < 0 || draw > 99) return -1;
        status = draw < rate;
    }
    if (cg_battle_equipment_sabotage_apply(&selection, status, &equipment, &result) != 1 ||
        cg_battle_output_append(command->output, "d%X|f%X|%X|", (unsigned)target_position,
                                    result.flags, (unsigned)result.amount) < 0) return -1;
    if (result.appearance && cg_battle_equipment_appearance(selection.character, context->snapshot, command->output) < 0)
        return -1;
    for (i = 0; i < 10; ++i) {
        if (cg_battle_actor_read(command->skills->actors, number, &actor) != 1) return -1;
        if (actor.action[0] == 18 || actor.action[0] == 4000) break;
        status = context->counter(context->counter_context, target_position, source_position);
        if (status < 0) return -1;
        if (status == 0) break;
        temporary = target_position;
        target_position = source_position;
        source_position = temporary;
    }
    if (cg_battle_output_append(command->output, "FF|") < 0) return -1;
    if (result.amount != 0) {
        if (result.changed && cg_battle_output_append_text(command->output, message.data) < 0) return -1;
        if (cg_battle_equipment_snapshot(selection.character, context->snapshot) < 0) return -1;
    }
    if (cg_battle_skill_use(command->battle, number, command->skills, command->experience) < 0) return -1;
    return 1;
}

int cg_battle_support_random_revive(int position, int target, const cg_battle_revive_context *context)
{
    const cg_battle_support_context *command;
    cg_battle_actor_state actor;
    cg_battle_character_view view;
    cg_battle_status_actor status_actor;
    cg_battle_revive_result result;
    int positions[41] = {0};
    int number;
    int victim;
    int count;
    int restored;
    int status;
    int processed = 0;
    int i;
    int32_t amount;

    if (context == NULL || context->command == NULL) return -1;
    command = context->command;
    if (command->battle == NULL || command->skills == NULL || command->skills->actors == NULL ||
        command->targets == NULL || command->targets->characters == NULL || command->targets->random_u32 == NULL ||
        command->output == NULL || command->targets->roster != &command->battle->roster ||
        command->targets->actors != command->skills->actors ||
        command->targets->characters->characters != command->skills->actors->characters) return -1;
    number = cg_battle_roster_character(&command->battle->roster, position, command->targets->characters);
    if (cg_battle_actor_read(command->skills->actors, number, &actor) != 1 || actor.action[0] != 66) return 0;
    count = cg_battle_target_revive(command->targets, position, target, positions);
    if (count < 0) return -1;
    for (i = 0; i < count; ++i) {
        victim = cg_battle_roster_character(&command->battle->roster, positions[i], command->targets->characters);
        if (victim == number || cg_battle_character_read(command->targets->characters, victim, &view) != 1) continue;
        memset(&result, 0, sizeof(result));
        if ((view.flags & 1u) != 0) {
            if (!cg_battle_status_character_read(command->skills->actors->characters, victim, &status_actor) &&
                !cg_battle_enemy_status_read(context->enemies, victim, &status_actor)) return -1;
            if (!cg_battle_heal_random_revive_amount(status_actor.maximum_hp, command->targets->random_u32,
                                                       command->targets->random_context, &amount)) return -1;
            status = cg_battle_heal_revive_target(command->skills->actors->characters, context->enemies, victim,
                                                    0, 0, amount, NULL, NULL, NULL, &result);
            if (status != 1 || cg_battle_heal_revive_soul(command->skills->actors->characters, victim, &restored) < 0)
                return -1;
            if (restored && (context->soul_restored == NULL || context->soul_restored(context->context, victim) != 1))
                return -1;
        }
        if (cg_battle_output_append(command->output, "%X|f%X|%X|", (unsigned)positions[i], result.flags,
                                        (unsigned)result.display_hp) < 0) return -1;
        if ((view.flags & 1u) != 0 && !cg_battle_heal_random_revive_credit(number, view.kind, command->battle,
                                                                           context->enemies, command->skills)) return -1;
        ++processed;
    }
    return processed;
}

int cg_battle_support_revive(int position, const cg_battle_revive_context *context)
{
    const cg_battle_support_context *command;
    cg_battle_actor_state actor;
    cg_battle_actor_state target_actor;
    cg_battle_character_view view;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_revive_options options;
    cg_battle_revive_result result;
    cg_battle_entry *entry;
    cg_battle_effects effects;
    const cg_battle_effects *active;
    int number;
    int target;
    int count;
    int slot;
    int status;
    int restored;
    int i;
    int32_t fp;
    int32_t cost;

    if (context == NULL || context->command == NULL || context->positions == NULL ||
        context->revived == NULL || context->soul_restored == NULL) return -1;
    command = context->command;
    if (command->battle == NULL || command->skills == NULL || command->skills->actors == NULL ||
        command->targets == NULL || command->targets->characters == NULL || command->output == NULL ||
        command->experience == NULL || command->experience->skills != command->skills ||
        command->targets->roster != &command->battle->roster || command->targets->actors != command->skills->actors ||
        command->targets->characters->characters != command->skills->actors->characters) return -1;
    number = cg_battle_roster_character(&command->battle->roster, position, command->targets->characters);
    if (cg_battle_actor_read(command->skills->actors, number, &actor) != 1 || actor.action[0] != 50) return 0;
    owner = cg_character_pool_get(command->skills->actors->characters, number);
    pet = cg_character_pool_pet_by_number(command->skills->actors->characters, number);
    if (owner != NULL) fp = owner->state.integers[10];
    else if (pet != NULL) fp = pet->pet.fields[10];
    else if (command->other_fp == NULL || command->other_fp(command->context, number, &fp) != 1) return -1;
    if (!cg_battle_skill_fp_cost(number, command->skills, &cost)) return -1;
    if (cost > fp) return 0;
    if (!cg_battle_skill_revive_options(number, command->skills, &options)) return -1;
    position = cg_battle_roster_position(&command->battle->roster, number, command->targets->characters);
    if (position < 0) return 0;
    count = cg_battle_target_revive(command->targets, position, actor.target[0], context->positions);
    if (count < 0) return -1;
    if (context->positions[0] < 0) return 0;
    if (!cg_battle_skill_fp_cost(number, command->skills, &cost) ||
        cg_battle_output_append(command->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|",
            (unsigned)actor.tech[0], (unsigned)cost, (unsigned)command->animation, (unsigned)position) < 0) return -1;
    if ((command->battle->magic_flags & UINT32_C(0x10)) != 0 && command->battle->magic_duration > 0) {
        if (command->blocked == NULL || cg_battle_output_append_text(command->output, "FF|") < 0 ||
            cg_battle_output_append_text(command->output, "CHT|14|4|3|0|") < 0 ||
            !command->blocked(command->context, number, command->output)) return -1;
        return 1;
    }
    if (owner != NULL && owner->state.integers[0] == 1 && owner->state.integers[52] == 60 &&
        cg_battle_skill_revive_fame(command->battle, owner, command->fame) != 1) return -1;
    for (i = 0; i < count && (uint32_t)context->positions[i] < 20u; ++i) {
        target = cg_battle_roster_character(&command->battle->roster, context->positions[i], command->targets->characters);
        if (cg_battle_character_read(command->targets->characters, target, &view) != 1) continue;
        slot = cg_battle_roster_slot(&command->battle->roster, target, command->targets->characters);
        active = NULL;
        entry = NULL;
        if (slot >= 0 && slot < 10 && cg_battle_actor_read(command->skills->actors, target, &target_actor) == 1 &&
            target_actor.side >= 0 && target_actor.side < 2) {
            entry = &command->battle->roster.entries[target_actor.side][slot];
        }
        entry = support_effects_entry(command, target, entry);
        if (entry != NULL) {
            cg_battle_entry_effects(entry, &effects);
            active = &effects;
        }
        status = cg_battle_heal_revive_target(command->skills->actors->characters, context->enemies, target,
                    options.mode, options.base, options.bonus, active, command->skills->random,
                    command->skills->random_context, &result);
        if (status < 0) return -1;
        if (status == 1) {
            context->revived(context->context, command->battle->number, target);
            if (cg_battle_heal_revive_soul(command->skills->actors->characters, target, &restored) < 0 ||
                (restored && context->soul_restored(context->context, target) != 1)) return -1;
        }
        if (cg_battle_output_append(command->output, "%X|f%X|%X|", (unsigned)context->positions[i], result.flags,
                                        (unsigned)result.display_hp) < 0) return -1;
        if (status == 1 && !cg_battle_heal_revive_credit(number, target, command->battle, context->enemies,
                                                        command->skills, context->loyalty_job_rate)) return -1;
    }
    if (cg_battle_skill_use(command->battle, number, command->skills, command->experience) < 0 ||
        cg_battle_output_append(command->output, "FF|") < 0) return -1;
    return 1;
}

int cg_battle_support_field(int position, const cg_battle_support_context *context, int32_t *scratch)
{
    cg_battle_actor_state actor;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_field_options options;
    int number;
    int index;
    int32_t fp;
    int32_t cost;
    int32_t override;
    int32_t effect;
    uint32_t duration;

    if (context == NULL || context->battle == NULL || context->skills == NULL ||
        context->skills->actors == NULL || context->skills->techs == NULL || context->targets == NULL ||
        context->targets->characters == NULL || context->output == NULL || scratch == NULL ||
        context->experience == NULL || context->experience->skills != context->skills ||
        context->targets->roster != &context->battle->roster || context->targets->actors != context->skills->actors ||
        context->targets->characters->characters != context->skills->actors->characters ||
        (context->skills->techs->count != 0 && context->skills->techs->entries == NULL)) return -1;
    number = cg_battle_roster_character(&context->battle->roster, position, context->targets->characters);
    if (cg_battle_actor_read(context->skills->actors, number, &actor) != 1 || actor.action[0] != 58) return 0;
    owner = cg_character_pool_get(context->skills->actors->characters, number);
    pet = cg_character_pool_pet_by_number(context->skills->actors->characters, number);
    if (owner != NULL) fp = owner->state.integers[10];
    else if (pet != NULL) fp = pet->pet.fields[10];
    else if (context->other_fp == NULL || context->other_fp(context->context, number, &fp) != 1) return -1;
    if (!cg_battle_skill_fp_cost(number, context->skills, &cost)) return -1;
    if (cost > fp) return 0;
    index = cg_tech_find_index(context->skills->techs, actor.tech[0]);
    if (index < 0) return 0;
    if (!cg_battle_skill_field_options(number, context->skills, scratch, &options) ||
        !cg_battle_skill_fp_cost(number, context->skills, &cost)) return -1;
    if (cg_battle_output_append(context->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|",
            (unsigned)actor.tech[0], (unsigned)cost, (unsigned)context->animation, (unsigned)position) < 0) return -1;
    if ((context->battle->magic_flags & UINT32_C(0x10)) != 0 && context->battle->magic_duration > 0) {
        if (context->blocked == NULL || cg_battle_output_append_text(context->output, "FF|") < 0 ||
            cg_battle_output_append_text(context->output, "CHT|14|4|3|0|") < 0 ||
            !context->blocked(context->context, number, context->output)) return -1;
        return 1;
    }
    if (cg_battle_output_append(context->output, "0|") < 0) return -1;
    duration = (uint32_t)options.duration + 1u;
    context->battle->magic_duration = duration <= INT32_MAX ? (int32_t)duration :
                                        -1 - (int32_t)(UINT32_MAX - duration);
    context->battle->work_3c = options.rate;
    if (!cg_battle_skill_option(number, "MD:", -1, context->skills, &override) ||
        !cg_battle_skill_option(number, "SK:", -1, context->skills, &effect)) return -1;
    if (effect < 0) effect = context->skills->techs->entries[index].fields[2];
    context->battle->magic_flags = cg_battle_skill_field_flags(effect, override);
    if (cg_battle_skill_use(context->battle, number, context->skills, context->experience) < 0) return -1;
    return 1;
}

static cg_battle_entry *support_effects_entry(const cg_battle_support_context *context, int number,
                                             cg_battle_entry *roster_entry)
{
    cg_character_pool *pool = context->skills->actors->characters;
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_pet_slot *pet;
    cg_battle_entry **cached;
    int battle;
    int side;
    int slot;

    if (owner != NULL && owner->state.integers[0] == 1) {
        cached = &owner->work_820;
        battle = owner->work_69c;
        side = owner->work_6a0;
    } else {
        pet = cg_character_pool_pet_by_number(pool, number);
        if (pet != NULL && pet->pet.fields[0] == 3) {
            cached = &pet->work_820;
            battle = pet->work_69c;
            side = pet->work_6a0;
        } else if (context->targets->characters->other == cg_battle_enemy_character_read) {
            cg_battle_enemy *enemy = cg_battle_enemy_get(context->targets->characters->context, number);

            if (enemy == NULL || (enemy->state.integers[0] != 2 && enemy->state.integers[0] != 70))
                return roster_entry;
            cached = &enemy->work_820;
            battle = enemy->actor.battle;
            side = enemy->actor.side;
        } else return roster_entry;
    }
    if (*cached == NULL || battle != context->battle->number || side < 0 || side > 1) return NULL;
    for (slot = 0; slot < 11; ++slot) {
        if (*cached == &context->battle->roster.entries[side][slot]) return *cached;
    }
    *cached = NULL;
    return NULL;
}

int cg_battle_support_reverse(int position, const cg_battle_reverse_context *context, int32_t *scratch)
{
    const cg_battle_support_context *command;
    cg_battle_actor_state actor;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_entry *entry;
    cg_battle_effects effects;
    int positions[21];
    int number;
    int count;
    int duration;
    int draw;
    int enabled;
    int i;
    int32_t rate;
    int32_t fp;
    int32_t cost;
    uint32_t flags;

    if (context == NULL || context->command == NULL || context->message == NULL || scratch == NULL) return -1;
    command = context->command;
    if (command->battle == NULL || command->skills == NULL || command->skills->actors == NULL ||
        command->targets == NULL || command->targets->characters == NULL || command->targets->random_u32 == NULL ||
        command->output == NULL || command->experience == NULL || command->experience->skills != command->skills ||
        command->targets->roster != &command->battle->roster || command->targets->actors != command->skills->actors ||
        command->targets->characters->characters != command->skills->actors->characters) return -1;
    number = cg_battle_roster_character(&command->battle->roster, position, command->targets->characters);
    if (cg_battle_actor_read(command->skills->actors, number, &actor) != 1 || actor.action[0] != 59) return 0;
    owner = cg_character_pool_get(command->skills->actors->characters, number);
    pet = cg_character_pool_pet_by_number(command->skills->actors->characters, number);
    if (owner != NULL) fp = owner->state.integers[10];
    else if (pet != NULL) fp = pet->pet.fields[10];
    else if (command->other_fp == NULL || command->other_fp(command->context, number, &fp) != 1) return -1;
    if (!cg_battle_skill_fp_cost(number, command->skills, &cost)) return -1;
    if (cost > fp) return 0;
    count = cg_battle_target_select(command->targets, position, actor.target[0], 0, positions);
    if (count < 0) return -1;
    if (count == 0) goto finish;
    if (!cg_battle_skill_fp_cost(number, command->skills, &cost) ||
        cg_battle_output_append(command->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|",
            (unsigned)actor.tech[0], (unsigned)cost, (unsigned)command->animation, (unsigned)position) < 0) return -1;
    if ((command->battle->magic_flags & UINT32_C(0x10)) != 0 && command->battle->magic_duration > 0) {
        if (command->blocked == NULL || cg_battle_output_append_text(command->output, "FF|") < 0 ||
            cg_battle_output_append_text(command->output, "CHT|14|4|3|0|") < 0 ||
            !command->blocked(command->context, number, command->output)) return -1;
        goto finish;
    }
    if (!cg_battle_skill_attack_option(number, "SR:", command->skills, &rate) ||
        !cg_battle_skill_sweep_count(number, scratch, command->skills, &duration)) return -1;
    for (i = 0; i < count; ++i) {
        if (!cg_battle_skill_reverse_draw(command->targets->random_u32, command->targets->random_context, &draw)) return -1;
        flags = 0;
        if (draw < rate) {
            entry = target_entry(command, number, position);
            entry = support_effects_entry(command, number, entry);
            if (entry != NULL) cg_battle_entry_effects(entry, &effects);
            enabled = cg_battle_effects_reverse(entry == NULL ? NULL : &effects, duration, &actor.flags);
            if (enabled < 0 || cg_battle_actor_write(command->skills->actors, number, &actor) != 1) return -1;
            if (entry != NULL) cg_battle_entry_set_effects(entry, &effects);
            if (context->message(context->context, command->battle->number, number, enabled) != 1) return -1;
            flags = UINT32_C(0x80000);
        }
        if (cg_battle_output_append(command->output, "%X|f%X|", (unsigned)positions[i], flags) < 0) return -1;
    }
    if (cg_battle_output_append(command->output, "FF|") < 0) return -1;
finish:
    if (cg_battle_skill_use(command->battle, number, command->skills, command->experience) < 0) return -1;
    return 1;
}

static int support_draw(const cg_battle_skill_context *skills, int32_t end, int32_t *value)
{
    int32_t low = *value < end ? *value : end;
    int32_t high = *value < end ? end : *value;
    int draw;

    if (low == high) return 1;
    if (skills->random == NULL) return 0;
    draw = skills->random(skills->random_context, low, high);
    if (draw < low || draw > high) return 0;
    *value = draw;
    return 1;
}

int cg_battle_support_execute(int position, const cg_battle_support_context *context)
{
    cg_battle_actor_state state;
    cg_battle_character_view view;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_entry *entry;
    cg_battle_entry *effects_entry;
    cg_battle_effects effects;
    const cg_tech_record *tech;
    int positions[21];
    int number;
    int destination;
    int count;
    int index;
    int i;
    int result;
    int32_t fp;
    int32_t cost;
    int32_t parsed = 0;
    int32_t duration = 1;
    int32_t parameter = 1;
    int32_t end;
    uint32_t flags = 0;

    if (context == NULL || context->battle == NULL || context->skills == NULL || context->targets == NULL ||
        context->output == NULL || context->experience == NULL || context->fame == NULL || context->blocked == NULL ||
        context->experience->skills != context->skills ||
        context->targets->roster != &context->battle->roster ||
        context->targets->actors != context->skills->actors || context->skills->actors == NULL) return -1;
    number = cg_battle_roster_character(&context->battle->roster, position, context->targets->characters);
    if (cg_battle_actor_read(context->skills->actors, number, &state) != 1 ||
        cg_battle_character_read(context->targets->characters, number, &view) != 1) return 0;
    if (state.action[0] < 51 || state.action[0] > 57) return 0;
    owner = cg_character_pool_get(context->skills->actors->characters, number);
    pet = cg_character_pool_pet_by_number(context->skills->actors->characters, number);
    if (owner != NULL && view.kind == 1) fp = owner->state.integers[10];
    else if (pet != NULL && view.kind == 3) fp = pet->pet.fields[10];
    else if (context->other_fp == NULL || !context->other_fp(context->context, number, &fp)) return -1;
    if (!cg_battle_skill_fp_cost(number, context->skills, &cost)) return -1;
    if (fp < cost) return 0;
    if (cg_battle_skill_use(context->battle, number, context->skills, context->experience) < 0) return -1;
    count = cg_battle_target_select(context->targets, position, state.target[0], state.action[0] != 57, positions);
    if (count < 0) return -1;
    if (count == 0) return 0;
    if (!cg_battle_skill_fp_cost(number, context->skills, &cost) ||
        cg_battle_output_append(context->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|",
                                (unsigned)state.tech[0], (unsigned)cost, (unsigned)context->animation,
                                (unsigned)position) < 0) return -1;
    if ((context->battle->magic_flags & 0x10u) != 0 && context->battle->magic_duration > 0) {
        if (cg_battle_output_append_text(context->output, "FF|") < 0 ||
            cg_battle_output_append_text(context->output, "CHT|14|4|3|0|") < 0 ||
            !context->blocked(context->context, number, context->output)) return -1;
        return 1;
    }
    if (owner != NULL && view.kind == 1 &&
        cg_battle_skill_support_fame(context->battle, owner, context->fame) < 0) return -1;
    index = cg_tech_find_index(context->skills->techs, state.tech[0]);
    if (index < 0) return -1;
    tech = context->skills->techs->entries + index;
    if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return -1;
    if (view.kind != 1) owner = NULL;
    for (i = 0; i < count; ++i) {
        destination = cg_battle_roster_character(&context->battle->roster, positions[i], context->targets->characters);
        if (cg_battle_character_read(context->targets->characters, destination, &view) != 1) continue;
        entry = target_entry(context, destination, positions[i]);
        if (entry == NULL) continue;
        effects_entry = support_effects_entry(context, destination, entry);
        if (effects_entry == NULL) {
            if (state.action[0] != 57) continue;
            effects_entry = entry;
        }
        cg_battle_entry_effects(effects_entry, &effects);
        if (state.action[0] == 57) {
            if (view.kind == 70) break;
            if (entry->character != destination && (view.kind != 3 || entry->character != view.rider)) break;
            flags = view.type_state == 2 ? UINT32_C(0x10000000) :
                        effects.recovery_count < 1 ? UINT32_C(0x80000) : 0;
        }
        else if (view.type_state == 2) flags = UINT32_C(0x10000000);
        if (cg_battle_output_append(context->output, "%X|f%X|", (unsigned)positions[i], (unsigned)flags) < 0) return -1;
        if (state.action[0] == 57) {
            if (flags != UINT32_C(0x80000)) continue;
            if (!option(context, owner, tech, "RR:", &parsed, &duration)) return -1;
            parameter = duration;
            if (!option(context, owner, tech, "CH:", &parsed, &parameter)) return -1;
            result = cg_battle_effects_apply(&effects, view.type_state, 57, duration, parameter, state.tech[0], &flags);
            if (result < 0) return -1;
            entry->fields[5] = effects.recovery_parameter;
            effects_entry->fields[71] = effects.recovery_count;
            duration = parameter;
            continue;
        }
        else {
            if (flags != 0 || cg_battle_effects_physics(&effects, 0) != 0 || cg_battle_effects_magic(&effects, 0) != 0) continue;
            if (!option(context, owner, tech, "D1:", &parsed, &duration)) return -1;
            end = duration;
            if (!option(context, owner, tech, "D2:", &parsed, &end)) return -1;
            if (strstr((const char *)tech->text[2], "D2:") != NULL &&
                !support_draw(context->skills, end, &duration)) return -1;
            if (state.action[0] == 53 || state.action[0] == 56) {
                if (!option(context, owner, tech, "CH:", &parsed, &parameter)) return -1;
            }
            else {
                if (!option(context, owner, tech, "RS:", &parsed, &parameter)) return -1;
                end = parameter;
                if (!option(context, owner, tech, "RE:", &parsed, &end)) return -1;
                if (strstr((const char *)tech->text[2], "RE:") != NULL &&
                    !support_draw(context->skills, end, &parameter)) return -1;
            }
            result = cg_battle_effects_apply(&effects, view.type_state, state.action[0], duration, parameter, state.tech[0], &flags);
            if (result > 0) {
                cg_battle_entry *parameter_entry = view.kind == 70 ? effects_entry : entry;

                parameter_entry->fields[7] = effects.effect_parameter;
            }
            effects.effect_parameter = effects_entry->fields[7];
        }
        if (result < 0) return -1;
        cg_battle_entry_set_effects(effects_entry, &effects);
    }
    return cg_battle_output_append(context->output, "FF|") < 0 ? -1 : 1;
}
