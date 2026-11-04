#include "battle_action.h"
#include "battle_magic.h"

#include <string.h>
#include <limits.h>

static cg_battle_entry *entry(const cg_battle_action_context *context, int character, int side)
{
    int slot;

    if (side < 0 || side > 1) return NULL;
    slot = cg_battle_roster_slot(&context->battle->roster, character, context->targets->characters);
    if (slot == 50 + side) slot = 10;
    return slot < 0 || slot > 10 ? NULL : &context->battle->roster.entries[side][slot];
}

static int valid(const cg_battle_action_context *context)
{
    return context != NULL && context->battle != NULL && context->targets != NULL &&
                context->targets->actors != NULL && context->targets->characters != NULL &&
                context->targets->random != NULL && context->targets->roster == &context->battle->roster;
}

static cg_battle_entry *cached_action_entry(const cg_battle_action_context *context, int number,
                                            const cg_battle_actor_state *state)
{
    cg_character_pool *characters = context->targets->actors->characters;
    cg_character_runtime *owner = cg_character_pool_get(characters, number);
    cg_character_pet_slot *pet = cg_character_pool_pet_by_number(characters, number);
    cg_battle_enemy *enemy;
    cg_battle_entry **cached;
    int slot;

    if (owner != NULL && owner->state.integers[0] == 1) cached = &owner->work_820;
    else if (pet != NULL && pet->pet.fields[0] == 3) cached = &pet->work_820;
    else if (context->targets->characters->other == cg_battle_enemy_character_read) {
        enemy = cg_battle_enemy_get(context->targets->characters->context, number);
        if (enemy == NULL) return NULL;
        cached = &enemy->work_820;
    }
    else return entry(context, number, state->side);
    if (*cached == NULL || state->battle != context->battle->number ||
        state->side < 0 || state->side > 1) return NULL;
    for (slot = 0; slot < 11; ++slot) {
        if (*cached == &context->battle->roster.entries[state->side][slot]) return *cached;
    }
    *cached = NULL;
    return NULL;
}

int cg_battle_action_confusion(int character, int mode, const cg_battle_action_context *context)
{
    cg_battle_actor_state state;
    cg_battle_entry *current;
    int draw;
    int position;

    if (!valid(context) || cg_battle_actor_read(context->targets->actors, character, &state) != 1) return -1;
    current = cached_action_entry(context, character, &state);
    if (current != NULL && current->fields[69] < 1) return 1;
    if (mode == 2) return 0;
    if (context->targets->random_u32 != NULL) {
        if (!cg_battle_skill_reverse_draw(context->targets->random_u32,
                                           context->targets->random_context, &draw)) return -1;
    } else {
        draw = context->targets->random(context->targets->random_context, 0, 99);
    }
    if (draw < 0 || draw > 99) return -1;
    if (draw < 20) return 1;
    if (draw < 30) state.action[0] = 0;
    else if (draw < 40) state.action[0] = 2;
    else if (draw < 50) state.action[0] = 1;
    else {
        state.action[0] = 4;
        draw = context->targets->random(context->targets->random_context, 0, 19);
        if (draw < 0 || draw > 19) return -1;
        state.target[0] = draw;
    }
    state.tech[0] = 0;
    if (cg_battle_actor_write(context->targets->actors, character, &state) != 1) return -1;
    if (state.action[0] == 4) {
        position = cg_battle_roster_position(&context->battle->roster, character, context->targets->characters);
        draw = cg_battle_target_retarget(context->targets, position, state.target[0]);
        if (draw == -2) return -1;
        state.target[0] = draw;
        state.flags |= UINT32_C(0x8000);
        if (cg_battle_actor_write(context->targets->actors, character, &state) != 1) return -1;
    }
    return 0;
}

int cg_battle_action_passive_cost(int character, const cg_battle_action_context *context)
{
    const cg_battle_skill_context *skills;
    cg_battle_actor_state state;
    const cg_tech_record *tech;
    int index;
    int position;
    int status;
    int32_t cost;

    if (context == NULL || context->battle == NULL || context->targets == NULL ||
        context->targets->characters == NULL || context->skills == NULL || context->skills->actors == NULL ||
        context->targets->actors != context->skills->actors ||
        context->targets->characters->characters != context->skills->actors->characters ||
        context->targets->roster != &context->battle->roster || context->output == NULL) return -1;
    skills = context->skills;
    if (skills->techs == NULL || skills->skills == NULL ||
        (skills->techs->count != 0 && skills->techs->entries == NULL) ||
        (skills->skills->count != 0 && skills->skills->entries == NULL) ||
        cg_battle_actor_read(skills->actors, character, &state) != 1) return -1;
    index = cg_tech_find_index(skills->techs, state.tech[0]);
    if (index < 0) return 0;
    tech = &skills->techs->entries[index];
    if (!cg_battle_skill_fp_cost(character, skills, &cost)) return -1;
    if (tech->fields[2] == -1) return 0;
    index = cg_skill_find_index(skills->skills, tech->fields[2]);
    if (index < 0 || skills->skills->entries[index].fields[2] != 2) return 0;
    status = cg_battle_skill_use(context->battle, character, skills, context->experience);
    if (status < 0) return -1;
    if (status == 0) {
        if (cg_battle_actor_read(skills->actors, character, &state) != 1) return -1;
        state.tech[0] = -1;
        state.action[0] = 0;
        state.target[0] = -1;
        return cg_battle_actor_write(skills->actors, character, &state) == 1 ? 1 : -1;
    }
    position = cg_battle_roster_position(&context->battle->roster, character, context->targets->characters);
    return cg_battle_output_append(context->output, "CFP|a%X|d%X|", (unsigned)position, (unsigned)cost) < 0 ? -1 : 1;
}

static int pet_obedience_group(int32_t loyalty)
{
    if (loyalty < 0 || loyalty > 100) return -1;
    return loyalty < 1 ? 0 : loyalty < 5 ? 1 : loyalty / 5 + 1;
}

int cg_battle_action_pet_obedience_roll(int32_t loyalty, uint32_t (*random)(void *context),
                                           void *context, int *result)
{
    static const int weights[22][8] = {
        {0, 82, 18, 0, 0, 0, 0, 0},
        {0, 62, 14, 24, 0, 0, 0, 0},
        {0, 44, 10, 18, 28, 0, 0, 0},
        {0, 0, 6, 14, 24, 28, 28, 0},
        {0, 0, 2, 10, 20, 27, 27, 14},
        {0, 0, 0, 6, 16, 26, 26, 26},
        {0, 0, 0, 2, 12, 25, 25, 36},
        {0, 0, 0, 0, 8, 24, 24, 44},
        {0, 0, 0, 0, 4, 23, 23, 50},
        {0, 0, 0, 0, 0, 22, 22, 56},
        {0, 0, 0, 0, 0, 19, 19, 62},
        {0, 0, 0, 0, 0, 16, 16, 68},
        {0, 0, 0, 0, 0, 13, 13, 74},
        {0, 0, 0, 0, 0, 10, 10, 80},
        {0, 0, 0, 0, 0, 7, 7, 86},
        {0, 0, 0, 0, 0, 4, 4, 92},
        {0, 0, 0, 0, 0, 2, 2, 96},
        {0, 0, 0, 0, 0, 0, 0, 100},
        {0, 0, 0, 0, 0, 0, 0, 100},
        {0, 0, 0, 0, 0, 0, 0, 100},
        {0, 0, 0, 0, 0, 0, 0, 100},
        {0, 0, 0, 0, 0, 0, 0, 100}
    };
    const int *row;
    uint64_t product;
    int draw;
    int total;
    int next;
    int group;
    int i;

    if (random == NULL || result == NULL || loyalty < 0 || loyalty > 100) return -1;
    do {
        product = (uint64_t)random(context) * UINT32_C(99);
    } while ((uint32_t)product < 4u);
    draw = (int)(product >> 32) + 1;
    group = pet_obedience_group(loyalty);
    if (group < 0) return -1;
    row = weights[group];
    total = row[0] == -1 ? 0 : row[1];
    if (row[0] != -1 && draw <= total) {
        *result = 0;
        return 1;
    }
    for (i = 1; i < 7; ++i) {
        next = row[i] == -1 ? total : total + row[i + 1];
        if (row[i] != -1 && total <= draw && draw <= next) {
            *result = i;
            return 1;
        }
        total = next;
    }
    *result = 7;
    return 1;
}

int cg_battle_action_pet_obedience_command(int character, const cg_battle_action_context *context, int *result)
{
    static const int weights[22][5] = {
        {0, 0, 0, 0, 100},
        {0, 0, 0, 0, 100},
        {0, 0, 0, 0, 100},
        {0, 28, 6, 66, 0},
        {0, 6, 2, 64, 28},
        {0, 0, 0, 62, 38},
        {0, 0, 0, 58, 42},
        {0, 0, 0, 54, 46},
        {0, 0, 0, 50, 50},
        {0, 0, 0, 46, 54},
        {0, 0, 0, 42, 58},
        {0, 0, 0, 36, 64},
        {0, 0, 0, 30, 70},
        {0, 0, 0, 24, 76},
        {0, 0, 0, 18, 82},
        {0, 0, 0, 12, 88},
        {0, 0, 0, 6, 94},
        {0, 0, 0, 0, 100},
        {0, 0, 0, 0, 100},
        {0, 0, 0, 0, 100},
        {0, 0, 0, 0, 100},
        {0, 0, 0, 0, 100}
    };
    cg_battle_character_view view;
    cg_battle_actor_state state;
    cg_character_pet_slot *pet;
    const int *row;
    int group;
    int choice;
    int total;
    int discarded;
    int position;
    int target;
    int lower;

    if (!valid(context) || result == NULL) return -1;
    if (cg_battle_character_read(context->targets->characters, character, &view) != 1 || view.kind != 3 ||
        cg_battle_character_read(context->targets->characters, view.rider, &view) == 1) return 0;
    pet = cg_character_pool_pet_by_number(context->targets->actors->characters, character);
    if (pet == NULL || !pet->status_valid || context->targets->random_u32 == NULL ||
        cg_battle_actor_read(context->targets->actors, character, &state) != 1) return -1;
    if (cg_battle_action_pet_obedience_roll(pet->status.loyalty, context->targets->random_u32,
                                              context->targets->random_context, &choice) < 0) return -1;
    switch (choice) {
    case 1:
        state.action[0] = 7;
        break;
    case 2:
        state.action[0] = 2;
        break;
    case 3:
        state.action[0] = 0;
        state.target[0] = -1;
        state.tech[0] = -1;
        break;
    case 4:
        state.action[0] = 1;
        state.tech[0] = 0x1ce8;
        break;
    case 5:
        state.action[0] = 4;
        if (cg_battle_actor_write(context->targets->actors, character, &state) != 1 ||
            !cg_battle_skill_reverse_draw(context->targets->random_u32,
                                             context->targets->random_context, &discarded)) return -1;
        group = pet_obedience_group(pet->status.loyalty);
        if (group < 0) return -1;
        row = weights[group];
        total = row[0] == -1 ? 0 : row[1];
        if (row[0] != -1 && total > 0) {
            state.target[0] = cg_battle_roster_position(&context->battle->roster, pet->owner_number,
                                                         context->targets->characters);
        } else {
            if (row[1] != -1) total += row[2];
            position = cg_battle_roster_position(&context->battle->roster, character, context->targets->characters);
            lower = -1;
            if (row[1] != -1 && total > 0) lower = position > 9 ? 10 : 0;
            else {
                if (row[2] != -1) total += row[3];
                if (row[2] != -1 && total > 0) lower = position > 9 ? 0 : 10;
            }
            if (lower >= 0) {
                target = context->targets->random(context->targets->random_context, lower, lower + 9);
                if (target < lower || target > lower + 9) return -1;
                state.target[0] = target;
            }
        }
        state.tech[0] = 0x1c84;
        break;
    default:
        *result = choice;
        return 1;
    }
    if (cg_battle_actor_write(context->targets->actors, character, &state) != 1) return -1;
    *result = choice;
    return 1;
}

int cg_battle_action_pet_obedience(int position, int mode, const cg_battle_pet_obedience_context *context)
{
    const cg_battle_action_context *action;
    const cg_battle_exit_context *exit;
    cg_character_pool *characters;
    cg_character_pet_slot *pet;
    cg_character_runtime *owner;
    cg_battle_exit_result result;
    uint32_t raw;
    int32_t charm;
    int number;
    int selected;
    int status;
    int choice;

    if (context == NULL || context->action == NULL || !valid(context->action)) return -2;
    action = context->action;
    number = cg_battle_roster_character(&action->battle->roster, position, action->targets->characters);
    status = cg_battle_action_pet_obedience_command(number, action, &choice);
    if (status < 0) return -2;
    if (status == 0 || choice == 6) return -1;
    if (mode == 1) return 1;
    if (action->output == NULL || cg_battle_output_append(action->output, "PNO|a%X|", (unsigned)position) < 0)
        return -2;
    if (choice != 0) return 1;
    characters = action->targets->actors->characters;
    pet = cg_character_pool_pet_by_number(characters, number);
    owner = pet == NULL ? NULL : cg_character_pool_get(characters, pet->owner_number);
    exit = context->exit;
    if (owner == NULL || owner->state.integers[0] != 1 || exit == NULL || exit->death == NULL ||
        exit->death->battle != action->battle || exit->death->characters != action->targets->characters ||
        exit->death->skills == NULL || exit->death->skills->actors != action->targets->actors ||
        exit->pet_changed == NULL) return -2;
    selected = owner->state.integers[64];
    if (cg_character_pool_pet(characters, owner->number, 0, selected) != pet) return -2;
    if (cg_battle_output_append(action->output, "PLV|a%X|", (unsigned)position) < 0) return -2;
    raw = (uint32_t)owner->state.integers[60] - 5u;
    charm = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
    owner->state.integers[60] = charm < 0 ? 0 : charm;
    if (cg_battle_exit_complete(number, exit, &result) < 0) return -2;
    if (cg_character_pool_store_carried_pet(characters, owner->number, selected) != number) return -2;
    pet = cg_character_pool_pet_by_number(characters, number);
    if (pet == NULL) return -2;
    pet->pet.fields[70] = 0;
    owner->state.integers[64] = -1;
    exit->pet_changed(exit->context, owner->number, selected, UINT32_C(0x1000000));
    if (!cg_character_pool_release_stored_pet(characters, number)) return -2;
    return 2;
}

int cg_battle_action_combination_ready(cg_battle_turn_order *order, size_t index,
                                         const cg_battle_pet_obedience_context *context)
{
    const cg_battle_action_context *action;
    cg_battle_actor_state source;
    cg_battle_actor_state state;
    cg_battle_character_view view;
    cg_battle_entry *current;
    int number;
    int position;
    int ranged;
    int status;
    int group;
    int clear_tech = 0;
    size_t i;

    if (context == NULL || !valid(context->action) || (context->action->targets->ranged == NULL && context->action->targets->weapons == NULL) ||
        order == NULL || order->count > 42 || index >= order->count) return -1;
    action = context->action;
    number = order->actions[index].character;
    if (cg_battle_actor_read(action->targets->actors, number, &source) != 1) return -1;
    if (source.action[0] != 11) return 0;
    group = order->actions[index].combination;
    ranged = cg_battle_target_ranged(action->targets, number);
    if (ranged < 0) return -1;
    if (ranged == 1) {
        clear_tech = 1;
        order->actions[index].combination = -1;
    } else {
        for (i = index + 1; i < order->count; ++i) {
            if (cg_battle_character_read(action->targets->characters, order->actions[i].character, &view) != 1 ||
                order->actions[i].combination != group) break;
            if (cg_battle_actor_read(action->targets->actors, order->actions[i].character, &state) != 1) return -1;
            if (state.state == 0 || state.state == 6) break;
            position = cg_battle_roster_position(&action->battle->roster, order->actions[i].character,
                                                    action->targets->characters);
            status = cg_battle_action_pet_obedience(position, 1, context);
            if (status == -2) return -1;
            if (status != -1) {
                order->actions[i].combination = -1;
                break;
            }
            status = cg_battle_action_confusion(order->actions[i].character, 1, action);
            if (status < 0) return -1;
            if (status == 0) {
                order->actions[i].combination = -1;
                break;
            }
            ranged = cg_battle_target_ranged(action->targets, order->actions[i].character);
            if (ranged < 0) return -1;
            if (ranged == 1) {
                if (cg_battle_actor_read(action->targets->actors, order->actions[i].character, &state) != 1) return -1;
                state.action[0] = 4;
                state.tech[0] = 0;
                if (cg_battle_actor_write(action->targets->actors, order->actions[i].character, &state) != 1) return -1;
                break;
            }
            current = cached_action_entry(action, order->actions[i].character, &state);
            if (view.hp > 0 && (current == NULL || (current->fields[66] < 1 && current->fields[67] < 1))) return 1;
        }
    }
    if (cg_battle_actor_read(action->targets->actors, number, &state) != 1) return -1;
    state.action[0] = 4;
    if (clear_tech) state.tech[0] = 0;
    return cg_battle_actor_write(action->targets->actors, number, &state) == 1 ? 0 : -1;
}

static int reflect_status(int character, int position, cg_battle_entry *current,
                              const cg_battle_action_context *context)
{
    const cg_battle_character_access *characters = context->targets->characters;
    cg_battle_entry *effects;
    cg_battle_status_actor status;
    cg_battle_actor_state state;
    cg_battle_character_view view;
    int unchanged;

    if (!cg_battle_status_character_read(context->targets->actors->characters, character, &status)) {
        if (context->other_status != NULL)
            return context->other_status(context->context, character, current, position, context->status);
        if (characters->other == cg_battle_enemy_character_read &&
            cg_battle_character_read(characters, character, &view) == 1 &&
            (view.kind == 2 || view.kind == 70)) {
            if (!cg_battle_enemy_status_read(characters->context, character, &status) ||
                cg_battle_actor_read(context->targets->actors, character, &state) != 1) return -1;
            effects = cached_action_entry(context, character, &state);
            if (view.kind == 70) current = effects;
            unchanged = cg_battle_status_reflect(&status, effects, current, position, context->status);
            if (!cg_battle_enemy_status_write(characters->context, &status)) return -1;
            return unchanged;
        }
        return -1;
    }
    if (cg_battle_actor_read(context->targets->actors, character, &state) != 1) return -1;
    unchanged = cg_battle_status_reflect(&status, cached_action_entry(context, character, &state),
                                        current, position, context->status);
    if (!cg_battle_status_character_write(context->targets->actors->characters, &status)) return -1;
    return unchanged;
}

static int record_position(int position, const cg_battle_action_position_queue *queue)
{
    if (queue->count == NULL || queue->positions == NULL || *queue->count < 0 ||
        (size_t)*queue->count >= queue->capacity || *queue->count == INT_MAX) return -1;
    queue->positions[*queue->count] = position;
    ++*queue->count;
    return 1;
}

int cg_battle_action_combination_members(const cg_battle_turn_order *order, size_t index, int target,
                                            const cg_battle_combination_members_context *context,
                                            cg_battle_combination_members *result)
{
    const cg_battle_action_context *action;
    cg_battle_actor_state state;
    cg_battle_character_view view;
    cg_battle_entry *current;
    int number;
    int position;
    int group;
    int status;
    int draw;
    size_t i;

    if (context == NULL || !valid(context->action) || context->action->status == NULL ||
        order == NULL || order->count > 42 || index >= order->count || result == NULL) return -1;
    action = context->action;
    memset(result, 0, sizeof(*result));
    for (i = 0; i < 11; ++i) result->positions[i] = -1;
    result->credit_index = -1;
    result->positions[0] = order->actions[index].position + order->actions[index].side * 10;
    result->order_indices[0] = index;
    result->count = 1;
    group = order->actions[index].combination;
    for (i = index + 1; i < order->count && order->actions[i].combination == group; ++i) {
        number = order->actions[i].character;
        if (cg_battle_character_read(action->targets->characters, number, &view) != 1) continue;
        if (cg_battle_actor_read(action->targets->actors, number, &state) != 1) return -1;
        if (state.state == 0 || state.state == 6) continue;
        position = order->actions[i].position + order->actions[i].side * 10;
        current = entry(action, number, state.side);
        status = reflect_status(number, position, current, action);
        if (status < 0) return -1;
        if (status == 0) {
            if (context->flush == NULL) return -1;
            status = context->flush(context->context);
            if (status == CG_BATTLE_OUTPUT_TRANSCRIPT_FULL) break;
            if (status != 1) return -1;
        }
        if (cg_battle_character_read(action->targets->characters, number, &view) != 1) return -1;
        current = cached_action_entry(action, number, &state);
        if (view.hp < 1 || (current != NULL && (current->fields[66] > 0 || current->fields[67] > 0))) continue;
        if (position == target) {
            if (cg_battle_actor_read(action->targets->actors, number, &state) != 1) return -1;
            state.action[0] = 4;
            if (cg_battle_actor_write(action->targets->actors, number, &state) != 1) return -1;
        } else {
            if (result->count >= 10) return -1;
            if (record_position(position, &context->secondary) < 0 ||
                record_position(position, &context->modifiers) < 0) return -1;
            result->positions[result->count] = position;
            result->order_indices[result->count] = i;
            ++result->count;
        }
    }
    draw = 0;
    if (result->count > 1)
        draw = action->targets->random(action->targets->random_context, 0, (int)result->count - 1);
    if (draw < 0 || (size_t)draw >= result->count) return -1;
    result->credit_index = draw;
    return 1;
}

int cg_battle_action_combinations(cg_battle_turn_order *order, const cg_battle_action_context *context)
{
    cg_battle_actor_state state;
    cg_battle_actor_state first;
    cg_battle_character_view view;
    cg_battle_entry *current;
    int selected[20] = {0};
    int joined[20] = {0};
    int candidate = -1;
    int candidate_position = -1;
    int candidate_target = -3;
    int candidate_side = -3;
    int group = 1;
    int number;
    int position;
    int side;
    int secondary;
    int action;
    int target;
    int ready;
    int active;
    int ranged;
    int reachable;
    int draw;
    size_t i;

    if (!valid(context) || (context->targets->ranged == NULL && context->targets->weapons == NULL) || order == NULL || order->count > 42) return -1;
    for (i = 0; i < order->count; ++i) {
        number = order->actions[i].character;
        if (cg_battle_character_read(context->targets->characters, number, &view) != 1) break;
        if (cg_battle_actor_read(context->targets->actors, number, &state) != 1) return -1;
        position = cg_battle_roster_position(&context->battle->roster, number, context->targets->characters);
        if (view.kind == 70 && (position == 50 || position == 51)) {
            order->actions[i].combination = 0;
            candidate = -1;
            continue;
        }
        if (position < 0 || position >= 20) return -1;
        current = cached_action_entry(context, number, &state);
        active = current != NULL && current->fields[69] < 1 && current->fields[58] == 0;
        secondary = selected[position] != 0;
        selected[position] = secondary ? 2 : 1;
        action = state.action[secondary];
        target = state.target[secondary];
        side = position >= 10;
        ready = view.hp > 0 && (current == NULL || (current->fields[66] < 1 && current->fields[67] < 1));
        ranged = cg_battle_target_ranged(context->targets, number);
        if (ranged < 0) return -1;
        reachable = cg_battle_target_reachable(context->targets, number, target);
        if (reachable < 0) return -1;
        order->actions[i].combination = 0;
        if (candidate >= 0) {
            if (action == 4 && candidate_target == target && ranged != 1 && candidate_side == side &&
                ready && joined[position] != 1 && active && reachable) {
                state.action[secondary] = 11;
                if (cg_battle_actor_write(context->targets->actors, number, &state) != 1) return -1;
                joined[position] = 1;
                order->actions[i].combination = group;
                if (cg_battle_actor_read(context->targets->actors, order->actions[candidate].character, &first) != 1)
                    return -1;
                first.action[selected[candidate_position] == 1 ? 0 : 1] = 11;
                if (cg_battle_actor_write(context->targets->actors, order->actions[candidate].character, &first) != 1)
                    return -1;
                order->actions[candidate].combination = group;
                continue;
            }
            memset(joined, 0, sizeof(joined));
            candidate_side = side;
        }
        if (action == 4 && ready && ranged != 1) {
            draw = context->targets->random(context->targets->random_context, 1, 100);
            if (draw < 1 || draw > 100) return -1;
            if (draw < 51 && reachable && active) {
                ++group;
                joined[position] = 1;
                candidate = (int)i;
                candidate_position = position;
                candidate_target = target;
                candidate_side = side;
                continue;
            }
        }
        candidate = -1;
    }
    return 1;
}

int cg_battle_action_prepare_order(cg_battle_turn_order *order, cg_battle_turn_workspace *workspace,
                                      const cg_battle_action_context *context, cg_battle_enemy_store *enemies,
                                      float *action_factor)
{
    cg_battle_character_view view;
    cg_battle_actor_state state;
    int number;
    int attacks;
    size_t i;

    if (!valid(context) || context->skills == NULL || context->skills->actors != context->targets->actors ||
        context->targets->characters->characters != context->skills->actors->characters ||
        order == NULL || order->count > 42 || workspace == NULL || action_factor == NULL) return -1;
    if (!cg_battle_turn_workspace_initialize(workspace)) return -1;
    cg_battle_turn_sort(order);
    if (order->count != 0 && cg_battle_action_combinations(order, context) < 0) return -1;
    for (i = 0; i < order->count; ++i) {
        number = order->actions[i].character;
        if (order->actions[i].secondary != 0 ||
            cg_battle_character_read(context->targets->characters, number, &view) != 1 ||
            (view.flags & 1u) != 0) continue;
        if ((order->actions[i].side_flags & 1u) != 0) {
            if (cg_battle_actor_read(context->targets->actors, number, &state) != 1) return -1;
            state.action[0] = 0;
            state.pass_count = 0;
            if (cg_battle_actor_write(context->targets->actors, number, &state) != 1) return -1;
        }
        if (!cg_battle_skill_character_modifiers(number, context->skills, &attacks) &&
            !cg_battle_enemy_skill_modifiers(enemies, number, context->skills, &attacks)) return -1;
        if (cg_battle_action_passive_cost(number, context) < 0) return -1;
        *cg_battle_turn_attack_slot(workspace, i) = attacks;
    }
    *action_factor = 1.0f;
    return 1;
}

static int promote_secondary(int character, int clear_target, const cg_battle_action_secondary_context *context,
                                          int *attacks)
{
    const cg_battle_action_context *action;
    const cg_battle_skill_context *skills;
    cg_battle_actor_state state;
    cg_battle_character_view view;
    int position;

    if ((clear_target != 0 && clear_target != 1) ||
        context == NULL || context->action == NULL || context->action_factor == NULL ||
        context->recalculate == NULL || attacks == NULL) return -1;
    action = context->action;
    skills = action->skills;
    if (action->battle == NULL || action->targets == NULL || action->targets->characters == NULL ||
        skills == NULL || skills->actors == NULL || action->targets->actors != skills->actors ||
        action->targets->characters->characters != skills->actors->characters ||
        action->targets->roster != &action->battle->roster) return -1;
    if (cg_battle_character_read(action->targets->characters, character, &view) != 1 ||
        cg_battle_actor_read(skills->actors, character, &state) != 1 || state.action[1] == -1) return 0;
    if (view.kind == 2 && (context->enemy_commands == NULL ||
        context->enemy_commands->actors.battle != action->battle ||
        context->enemy_commands->actors.characters != action->targets->characters ||
        context->enemy_commands->actors.actors != skills->actors ||
        context->enemy_commands->techs != skills->techs || context->enemy_commands->skills != skills->skills)) return -1;
    *context->action_factor = 1.0f;
    if (!cg_battle_actor_promote_secondary_mode(skills->actors, character, clear_target)) return -1;
    if (view.kind == 2) {
        position = cg_battle_roster_position(&action->battle->roster, character, action->targets->characters);
        if (cg_battle_ai_enemy_commands(position, context->enemy_commands) < 0) return -1;
    }
    if (context->recalculate(context->context, character) != 1) return -1;
    if (!cg_battle_skill_character_modifiers(character, skills, attacks) &&
        !cg_battle_enemy_skill_modifiers(context->enemies, character, skills, attacks)) return -1;
    return cg_battle_action_passive_cost(character, action) < 0 ? -1 : 1;
}

int cg_battle_action_promote_secondary(int character, const cg_battle_action_secondary_context *context,
                                          int *attacks)
{
    return promote_secondary(character, 0, context, attacks);
}

int cg_battle_action_promote_order(const cg_battle_turn_order *order, size_t after, int character, int clear_target,
                                      cg_battle_turn_workspace *workspace,
                                      const cg_battle_action_secondary_context *context)
{
    cg_battle_character_view view;
    int attacks;
    int status;
    size_t i;

    if (order == NULL || order->count > 42 || after >= order->count || workspace == NULL) return -1;
    status = promote_secondary(character, clear_target, context, &attacks);
    if (status != 1) return status;
    for (i = after + 1; i < order->count; ++i) {
        if (order->actions[i].character == character &&
            cg_battle_character_read(context->action->targets->characters, character, &view) == 1) {
            *cg_battle_turn_attack_slot(workspace, i) = attacks;
            break;
        }
    }
    return 1;
}

int cg_battle_action_combination_advance(const cg_battle_turn_order *order, size_t index, int finished,
                                            cg_battle_turn_workspace *workspace,
                                            const cg_battle_action_secondary_context *context, size_t *next)
{
    const cg_battle_action_context *action;
    cg_battle_actor_state state;
    cg_battle_character_view view;
    cg_battle_character_view rider;
    size_t i;
    int character;
    int position;
    int group;

    if (order == NULL || order->count > 42 || index >= order->count ||
        (finished != 0 && finished != 1) || workspace == NULL || context == NULL ||
        !valid(context->action) || next == NULL) return -1;
    action = context->action;
    group = order->actions[index].combination;
    *next = index + 1;
    for (i = index + 1; i < order->count && order->actions[i].combination == group; ++i) {
        *next = i + 1;
        character = order->actions[i].character;
        if (cg_battle_character_read(action->targets->characters, character, &view) != 1) continue;
        if (cg_battle_actor_read(action->targets->actors, character, &state) != 1) return -1;
        if (state.state == 0 || state.state == 6) continue;
        position = cg_battle_roster_position(&action->battle->roster, character, action->targets->characters);
        if (position == -1) continue;
        if (view.kind == 3 && cg_battle_character_read(action->targets->characters, view.rider, &rider) != 1 &&
            state.action[0] != 2507) continue;
        if (state.action[1] == -1) continue;
        if (action->output == NULL ||
            cg_battle_output_append(action->output, "ACT|%X|", (unsigned)position) < 0) return -1;
        if (!finished && cg_battle_action_promote_order(order, i, character, 1, workspace, context) < 0) return -1;
    }
    return 1;
}

int cg_battle_action_finish_secondary(const cg_battle_turn_order *order, size_t after, int character, int finished,
                                         cg_battle_turn_workspace *workspace,
                                         const cg_battle_action_secondary_context *context)
{
    const cg_battle_action_context *action;
    cg_battle_actor_state state;
    cg_battle_character_view view;
    cg_battle_character_view rider;
    int position;

    if (order == NULL || order->count > 42 || after >= order->count ||
        (finished != 0 && finished != 1) || workspace == NULL || context == NULL ||
        !valid(context->action)) return -1;
    if (finished) return 0;
    action = context->action;
    if (cg_battle_character_read(action->targets->characters, character, &view) != 1) return 0;
    if (cg_battle_actor_read(action->targets->actors, character, &state) != 1) return -1;
    if (state.action[1] == -1) return 0;
    position = cg_battle_roster_position(&action->battle->roster, character, action->targets->characters);
    if (position == -1) return 0;
    if (view.kind == 3 && cg_battle_character_read(action->targets->characters, view.rider, &rider) != 1 &&
        state.action[0] != 2507) return 0;
    if (action->output == NULL ||
        cg_battle_output_append(action->output, "ACT|%X|", (unsigned)position) < 0) return -1;
    return cg_battle_action_promote_order(order, after, character, 0, workspace, context);
}

int cg_battle_action_fever(int position, int mode, const cg_battle_action_fever_context *context, int32_t *amount)
{
    const cg_battle_action_context *action;
    cg_character_login_state pending = {0};
    cg_battle_character_view view;
    cg_battle_elements elements = {0};
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    int32_t *remaining;
    int32_t *deadline;
    uint32_t *flags;
    int32_t previous;
    int32_t current;
    int32_t cost;
    int number;
    int active;
    int notification_failed;

    if (context == NULL || !valid(context->action) || context->damage == NULL || amount == NULL ||
        mode < 0 || mode >= 20) return -1;
    action = context->action;
    if (action->output == NULL) return -1;
    number = cg_battle_roster_character(&action->battle->roster, position, action->targets->characters);
    if (cg_battle_character_read(action->targets->characters, number, &view) != 1) return 0;
    owner = cg_character_pool_get(action->targets->actors->characters, number);
    pet = cg_character_pool_pet_by_number(action->targets->actors->characters, number);
    enemy = cg_battle_enemy_get(context->enemies, number);
    if (owner != NULL) {
        remaining = &owner->state.integers[257];
        deadline = &owner->fever_deadline;
        flags = &owner->state.data_flags;
        elements.treatment = owner->work_7fc;
    } else if (pet != NULL) {
        remaining = &pet->work_410;
        deadline = &pet->work_8c8;
        flags = &pet->pet.data_flags;
        elements.treatment = pet->work_7fc;
    } else if (enemy != NULL) {
        remaining = &enemy->state.integers[257];
        deadline = &enemy->work_8c8;
        flags = &enemy->state.data_flags;
        elements.treatment = enemy->work_7fc;
    } else return -1;
    elements.type_state = 1;
    if (!cg_battle_damage_treatment(&elements, mode, context->damage, &cost)) return -1;
    pending.integers[0] = 1;
    pending.integers[257] = *remaining;
    pending.data_flags = *flags;
    previous = current = *deadline;
    if (!cg_character_login_fever(&pending, context->current_time, context->maximum_hours, 0, &current, &active))
        return -1;
    *remaining = pending.integers[257];
    *deadline = current;
    *flags = pending.data_flags;
    notification_failed = previous != 0 && current == 0 &&
        (context->expired == NULL || context->expired(context->context, number) != 1);
    if (!cg_character_login_consume_fever(&pending, context->current_time, context->maximum_hours,
                                            cost, &current, &active)) return -1;
    *remaining = pending.integers[257];
    *deadline = current;
    *flags = pending.data_flags;
    *amount = cost;
    if (cg_battle_output_append(action->output, "BST|a%X|t%X|", (unsigned)position, (unsigned)cost) < 0) return -1;
    return notification_failed ? -1 : 1;
}

int cg_battle_action_riding_prepare(const cg_battle_action_fever_context *context,
                                       const cg_character_judge_execution_context *updates, int *duration_count)
{
    const cg_battle_action_context *action;
    const cg_battle_skill_context *skills;
    cg_character_skill_experience_result gained;
    cg_character_runtime *owner;
    cg_battle_entry *entry;
    int32_t previous;
    int32_t amount;
    int32_t duration;
    uint32_t raw;
    size_t skill_slot;
    int active;
    int side;
    int slot;
    int count = 0;

    if (context == NULL || !valid(context->action) || duration_count == NULL) return -1;
    action = context->action;
    *duration_count = 0;
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            entry = &action->battle->roster.entries[side][slot];
            owner = cg_character_pool_get(action->targets->characters->characters, entry->character);
            if (owner == NULL || owner->state.integers[0] != 1 || owner->work_7d8 == -1) continue;
            raw = (uint32_t)owner->work_7dc - 50u;
            duration = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
            owner->work_7dc = duration < 0 ? 0 : duration;
            ++*duration_count;
            if (action->battle->type == 2 || (action->battle->skill_flags & UINT32_C(4)) != 0 ||
                ((uint32_t)entry->fields[3] & UINT32_C(4)) != 0) continue;
            if (owner->skill_count != 0 && owner->skills == NULL) return -1;
            for (skill_slot = 0; skill_slot < owner->skill_count; ++skill_slot) {
                if (owner->skills[skill_slot].id == 1009) break;
            }
            if (skill_slot == owner->skill_count) continue;
            skills = action->skills;
            if (skill_slot >= 30 || skills == NULL || skills->skills == NULL || skills->jobs == NULL) return -1;
            if (owner->skills[skill_slot].level >=
                cg_skill_job_limit(skills->skills, skills->jobs, 1009, owner->state.integers[50])) continue;
            if (updates == NULL || updates->prepare == NULL || updates->prepare->skills != skills->skills ||
                updates->prepare->jobs != skills->jobs || updates->experience == NULL ||
                updates->recalculate == NULL || updates->owner_updated == NULL || updates->parameters_updated == NULL ||
                updates->skill_levels_updated == NULL || updates->skill_updated == NULL) return -1;
            previous = owner->fever_deadline;
            if (!cg_character_login_fever(&owner->state, context->current_time, context->maximum_hours,
                                            0, &owner->fever_deadline, &active)) return -1;
            if (previous != 0 && owner->fever_deadline == 0 &&
                (context->expired == NULL || context->expired(context->context, owner->number) != 1)) return -1;
            amount = active ? 20 : 10;
            if (!cg_character_skill_add_experience(&owner->state, &owner->skills[skill_slot], skills->skills,
                    skills->jobs, updates->experience, amount, &gained)) return -1;
            if (gained.level_changed) {
                updates->recalculate(updates->context, owner);
                updates->owner_updated(updates->context, owner, UINT32_C(0x200000));
                updates->parameters_updated(updates->context, owner);
                updates->skill_levels_updated(updates->context, owner, (int)skill_slot);
            }
            if (gained.changed) updates->skill_updated(updates->context, owner, (int)skill_slot);
            if (gained.level_changed)
                entry->fields[41] = (int32_t)((uint32_t)entry->fields[41] | (UINT32_C(1) << skill_slot));
            raw = (uint32_t)owner->work_898 + (uint32_t)amount;
            owner->work_898 = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
            raw = (uint32_t)entry->fields[11 + skill_slot] + (uint32_t)amount;
            entry->fields[11 + skill_slot] = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
            ++count;
        }
    }
    return count;
}

int cg_battle_action_treatment(int position, int enable, const cg_battle_action_treatment_context *context)
{
    const cg_battle_action_context *action;
    cg_character_runtime *owner;
    int32_t cost;
    int number;

    if (context == NULL || context->fever == NULL || !valid(context->fever->action) ||
        context->appearance == NULL || (enable != 0 && enable != 1)) return -1;
    action = context->fever->action;
    if (action->output == NULL) return -1;
    number = cg_battle_roster_character(&action->battle->roster, position, action->targets->characters);
    owner = cg_character_pool_get(action->targets->actors->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    if (!enable) {
        if (owner->work_7f4 == 0) return 0;
        owner->work_7f4 = owner->work_7f8 = 0;
        if (context->appearance(context->context, number) != 1) return -1;
        return cg_battle_output_append(action->output, "REB|a%X|f%X|g%X|", (unsigned)position,
                                          0u, (unsigned)owner->state.integers[1]) < 0 ? -1 : 1;
    }
    if (owner->work_7f4 != 0 || owner->state.integers[257] < 1) return 0;
    owner->work_7f4 = 2;
    owner->work_7f8 = 1;
    if (context->appearance(context->context, number) != 1 ||
        cg_battle_output_append(action->output, "REB|a%X|f%X|g%X|a%X|", (unsigned)position,
            UINT32_C(0x80000), (unsigned)owner->state.integers[1], (unsigned)owner->work_800) < 0 ||
        cg_battle_action_fever(position, 0, context->fever, &cost) < 0) return -1;
    return 1;
}

static int end_substitute(int position, const cg_battle_action_end_context *context)
{
    const cg_battle_action_context *action = context->treatment->fever->action;
    cg_character_pool *pool = action->targets->characters->characters;
    cg_battle_character_view view;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    int number;
    int image;

    number = cg_battle_roster_character(&action->battle->roster, position, action->targets->characters);
    if (cg_battle_character_read(action->targets->characters, number, &view) != 1) return 0;
    owner = cg_character_pool_get(pool, number);
    if (view.kind == 1) {
        if (owner == NULL) return -1;
        owner->work_5390 = -1;
        owner->work_5398 = 0;
    }
    if (context->riding->recalculate(context->riding->context, number) != 1 ||
        cg_battle_character_read(action->targets->characters, number, &view) != 1) return -1;
    if (view.type_state != 0) return 1;
    pet = cg_character_pool_pet_by_number(pool, number);
    enemy = cg_battle_enemy_get(context->treatment->fever->enemies, number);
    if (owner != NULL) image = owner->state.integers[1];
    else if (pet != NULL) image = pet->pet.fields[1];
    else if (enemy != NULL) image = enemy->state.integers[1];
    else return -1;
    if (cg_battle_output_append(action->output, "SKL|s%X|f%X|i49|l1E|pFFFFFFFF|a%X|d%X|%X|",
        0x66bcu, 0u, (unsigned)position, UINT32_MAX, (unsigned)image) < 0) return -1;
    return cg_battle_output_append_text(action->output, "FF|") < 0 ? -1 : 1;
}

int cg_battle_action_end(const cg_battle_action_end_context *context, cg_battle_action_end_result *result)
{
    const cg_battle_action_fever_context *fever;
    const cg_battle_action_context *action;
    const cg_battle_riding_cleanup_context *riding;
    cg_battle_riding_separation_result separated;
    cg_character_runtime *owner;
    cg_battle_entry *entry;
    int32_t previous;
    int active;
    int position;
    int side;
    int slot;
    int status;

    if (context == NULL || result == NULL || context->treatment == NULL || context->treatment->fever == NULL ||
        context->riding == NULL || context->position_counts == NULL) return -1;
    fever = context->treatment->fever;
    riding = context->riding;
    action = fever->action;
    if (!valid(action) || action->output == NULL || riding->entry == NULL ||
        action->targets->characters->characters != action->targets->actors->characters ||
        riding->entry->battle != action->battle || riding->entry->characters != action->targets->characters ||
        riding->entry->actors != action->targets->actors || riding->output != action->output ||
        riding->dismount == NULL || riding->recalculate == NULL || context->treatment->appearance == NULL) return -1;
    memset(result, 0, sizeof(*result));
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            entry = &action->battle->roster.entries[side][slot];
            owner = cg_character_pool_get(action->targets->characters->characters, entry->character);
            if (owner == NULL || owner->state.integers[0] != 1) continue;
            position = cg_battle_roster_position(&action->battle->roster, owner->number, action->targets->characters);
            if (position < 0 || position >= 20) return -1;
            if (owner->work_7d8 != -1 && owner->work_7dc < 1 &&
                cg_character_pool_pet(action->targets->characters->characters, owner->number, 0,
                                      owner->state.integers[64]) != NULL) {
                if (cg_battle_output_append_text(action->output, "RID|0|") < 0 ||
                    cg_battle_entry_separate_riding(position, riding->entry, riding->dismount,
                        riding->recalculate, riding->context, &separated) != 1 ||
                    cg_battle_entry_riding_snapshot(&separated, riding->entry, action->output) != 1) return -1;
                ++result->riding_separated;
            }
            if (owner->work_5390 != -1) {
                owner->work_5398 = owner->work_5398 == INT32_MIN ? INT32_MAX : owner->work_5398 - 1;
                if (owner->work_5398 < 1) {
                    if (entry->fields[0] < 0 || entry->fields[0] >= 10) return -1;
                    status = end_substitute(entry->fields[0] + side * 10, context);
                    if (status < 0) return -1;
                    result->substitutes_expired += status;
                }
            }
            if (owner->work_7f4 == 0) continue;
            previous = owner->fever_deadline;
            if (!cg_character_login_fever(&owner->state, fever->current_time, fever->maximum_hours,
                                            0, &owner->fever_deadline, &active)) return -1;
            if (previous != 0 && owner->fever_deadline == 0 &&
                (fever->expired == NULL || fever->expired(fever->context, owner->number) != 1)) return -1;
            if (owner->state.integers[257] < 1 && owner->work_7f4 != 2) {
                context->position_counts[position] = 0;
                owner->work_7f4 = 1;
            } else {
                owner->work_7f4 = 1;
                if (context->position_counts[position] != 0) continue;
            }
            status = cg_battle_action_treatment(position, 0, context->treatment);
            if (status < 0) return -1;
            result->treatments_disabled += status;
        }
    }
    return 1;
}

int cg_battle_action_finish(int character, int close_action, const cg_battle_action_finish_context *context,
                               cg_battle_action_finish_result *result)
{
    const cg_battle_action_context *action;
    cg_battle_output *deferred;
    cg_battle_character_view view;
    cg_battle_actor_state state;
    int present;
    int number;
    int position;
    int32_t amount;

    if (context == NULL || !valid(context->action) || result == NULL ||
        (close_action != 0 && close_action != 1) ||
        (context->charge_actor != 0 && context->charge_actor != 1)) return -1;
    action = context->action;
    deferred = context->deferred;
    if (action->output == NULL || deferred == NULL || deferred == action->output || deferred->data == NULL ||
        deferred->data == action->output->data || deferred->capacity == 0 || deferred->used >= deferred->capacity ||
        deferred->data[deferred->used] != '\0' ||
        action->targets->characters->characters != action->targets->actors->characters ||
        context->fever == NULL || context->fever->action != action || context->hit_counts == NULL ||
        context->position_counts == NULL || context->position_counts == context->hit_counts ||
        context->riding == NULL || context->riding->entry == NULL ||
        context->riding->entry->battle != action->battle || context->riding->entry->characters != action->targets->characters ||
        context->riding->entry->actors != action->targets->actors || context->riding->output != action->output) return -1;
    memset(result, 0, sizeof(*result));
    if (cg_battle_character_read(action->targets->characters, character, &view) == 1) {
        if (cg_battle_turn_modifier_record(&action->battle->roster, character, action->targets->characters,
                context->secondary.positions, context->secondary.capacity, context->secondary.count) < 0 ||
            cg_battle_turn_modifier_record(&action->battle->roster, character, action->targets->characters,
                context->modifiers.positions, context->modifiers.capacity, context->modifiers.count) < 0) return -1;
    }
    result->riding_separated = cg_battle_entry_riding_cleanup(context->riding);
    if (result->riding_separated < 0) return -1;
    if (context->charge_actor) {
        position = context->original_position;
        number = cg_battle_roster_character(&action->battle->roster, position, action->targets->characters);
        if (cg_battle_character_read(action->targets->characters, number, &view) == 1 && view.type_state != 0) {
            if (cg_battle_action_fever(position, 8, context->fever, &amount) < 0) return -1;
            ++result->fever_calls;
        }
    }
    for (position = 0; position < 20; ++position) {
        if (context->hit_counts[position] == 0) continue;
        context->position_counts[position] = context->position_counts[position] == INT32_MAX ? INT32_MIN :
                                                context->position_counts[position] + 1;
        number = cg_battle_roster_character(&action->battle->roster, position, action->targets->characters);
        if (cg_battle_character_read(action->targets->characters, number, &view) != 1 || view.type_state != 1) continue;
        if (cg_battle_action_fever(position, 10, context->fever, &amount) < 0) return -1;
        ++result->fever_calls;
    }
    if (deferred->data[0] != '\0' && cg_battle_output_append_text(action->output, deferred->data) < 0) return -1;
    deferred->data[0] = '\0';
    deferred->used = 0;
    result->updates = cg_battle_output_sup(action->output, context->updates.positions,
                                              context->updates.capacity, context->updates.count);
    if (result->updates < 0) return -1;
    present = cg_battle_character_read(action->targets->characters, character, &view) == 1;
    if (present) {
        if (cg_battle_actor_read(action->targets->actors, character, &state) != 1) return -1;
        result->secondary_expired = cg_battle_turn_secondary_queue(&action->battle->roster,
            context->secondary.positions, context->secondary.capacity, context->secondary.count, state.action[0],
            action->targets->characters, action->output, &result->secondary_processed);
        if (result->secondary_expired < 0) return -1;
        result->modifiers_expired = cg_battle_turn_modifier_queue(&action->battle->roster,
            context->modifiers.positions, context->modifiers.capacity, context->modifiers.count,
            action->targets->characters, action->targets->actors, action->output, &result->modifiers_processed);
        if (result->modifiers_expired < 0) return -1;
    }
    if (close_action && cg_battle_output_append_text(action->output, "FF|") < 0) return -1;
    if (present && view.kind == 2) {
        if (context->ai == NULL || context->ai->battle != action->battle ||
            context->ai->characters != action->targets->characters || context->ai->actors != action->targets->actors ||
            context->talk == NULL || context->talk->output != action->output) return -1;
        result->talk = cg_battle_ai_talk_after_action(character, action->battle->side_markers[1],
            context->ai, context->talk, context->flush, context->context);
        if (result->talk < 0) return result->talk;
    } else if (present && view.kind == 70) {
        if (context->guardians == NULL || context->guardians->store != context->fever->enemies ||
            cg_battle_enemy_guardian_leave(character, action->battle, context->guardians, action->output) != 1) return -1;
    }
    return 1;
}

int cg_battle_action_close(const cg_battle_turn_order *order, size_t after, int character, int suppress_secondary,
                              const cg_battle_action_close_context *context, cg_battle_action_close_result *result)
{
    const cg_battle_action_context *action;
    int remaining;
    int flushed;

    if (context == NULL || context->secondary == NULL || !valid(context->secondary->action) ||
        context->workspace == NULL || context->flush == NULL || result == NULL ||
        order == NULL || order->count > 42 || after >= order->count ||
        (suppress_secondary != 0 && suppress_secondary != 1)) return -1;
    action = context->secondary->action;
    if (action->output == NULL) return -1;
    memset(result, 0, sizeof(*result));
    remaining = cg_battle_roster_count(&action->battle->roster, 0, action->targets->characters);
    if (remaining < 0) return -1;
    if (remaining == 0) {
        result->stop = 1;
        if (cg_battle_output_append_text(action->output, "END|") < 0) return -1;
    } else {
        remaining = cg_battle_roster_count(&action->battle->roster, 1, action->targets->characters);
        if (remaining < 0) return -1;
        if (remaining == 0) {
            if (action->battle->next_wave == -1) {
                result->stop = 1;
                if (cg_battle_output_append_text(action->output, "END|") < 0) return -1;
            } else {
                if (context->clear_side == NULL || context->clear_side->exit == NULL ||
                    context->clear_side->exit->death == NULL || context->clear_side->exit->death->skills == NULL ||
                    context->clear_side->exit->death->battle != action->battle ||
                    context->clear_side->exit->death->characters != action->targets->characters ||
                    context->clear_side->exit->death->skills->actors != action->targets->actors ||
                    context->clear_side->output != action->output ||
                    cg_battle_exit_clear_side(10, context->clear_side) < 0) return -1;
                result->stop = 2;
            }
        }
        if (result->stop != 1 && !suppress_secondary) {
            result->promoted = cg_battle_action_finish_secondary(order, after, character, 0,
                                                                   context->workspace, context->secondary);
            if (result->promoted < 0) return -1;
        }
    }
    flushed = context->flush(context->context);
    if (flushed == CG_BATTLE_OUTPUT_TRANSCRIPT_FULL) return flushed;
    return flushed == 1 ? 1 : -1;
}

static int ignores_range(int action)
{
    switch (action) {
    case 18: case 24: case 46: case 47: case 48: case 73: case 77: case 79: case 2509: case 4000:
        return 1;
    default:
        return 0;
    }
}

int cg_battle_action_begin(const cg_battle_turn_action *action, const cg_battle_action_begin_context *context)
{
    cg_battle_actor_state state;
    cg_battle_character_view view;
    cg_battle_magic_weapon weapon = {0};
    const cg_battle_action_context *preparation;

    if (action == NULL || context == NULL || !valid(context->action) || context->weapons == NULL ||
        context->action_factor == NULL || context->secondary_factor == NULL ||
        context->weather == NULL || context->animation == NULL) return -1;
    preparation = context->action;
    if (context->weapons->battle != preparation->battle ||
        context->weapons->characters != preparation->targets->characters ||
        context->weapons->actors != preparation->targets->actors || preparation->status == NULL) return -1;
    if (cg_battle_character_read(preparation->targets->characters, action->character, &view) != 1 ||
        cg_battle_actor_read(preparation->targets->actors, action->character, &state) != 1) return 0;
    if (state.state != 3 || (view.flags & 1u) != 0 || (state.flags & 1u) != 0) return 0;
    *context->action_factor = 1.0f;
    *context->secondary_factor = 1.0f;
    weapon.animation = *context->animation;
    if (cg_battle_magic_weapon_read(action->character, context->weapons, &weapon) != 1) return -1;
    *context->weather = weapon.weapon_class;
    *context->animation = weapon.animation;
    return cg_battle_action_prepare(action, preparation);
}

static int weapon_gate(int number, const cg_battle_action_open_context *context)
{
    const cg_battle_action_context *action = context->begin->action;
    const cg_battle_skill_context *skills = action->skills;
    const cg_battle_ai_context *weapons = context->begin->weapons;
    cg_battle_actor_state state;
    cg_battle_ai_actor weapon;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    uint32_t mask;
    uint32_t flags;
    int type;
    int tech;
    int skill;

    if (cg_battle_actor_read(action->targets->actors, number, &state) != 1) return -1;
    if (state.action[0] != 2500 && state.action[0] != 2506 && state.action[0] != 4002 &&
        state.action[0] != 74) return 1;
    if (skills == NULL || skills->techs == NULL || skills->skills == NULL ||
        (skills->techs->count != 0 && skills->techs->entries == NULL) ||
        (skills->skills->count != 0 && skills->skills->entries == NULL)) return -1;
    tech = cg_tech_find_index(skills->techs, state.tech[0]);
    if (state.action[0] == 74 && (tech < 0 || skills->techs->entries[tech].fields[2] != 1003)) return 1;
    skill = tech < 0 ? -1 : skills->techs->entries[tech].skill_index;
    if (skill < 0 || (size_t)skill >= skills->skills->count) {
        return cg_battle_ai_read_actor(number, weapons, &weapon) == 1 ? 1 : -1;
    }
    mask = (uint32_t)skills->skills->entries[skill].fields[7];
    if (mask == 0) return 1;
    if (cg_battle_ai_read_actor(number, weapons, &weapon) != 1) return -1;
    type = weapon.weapon_type < 0 ? 7 : weapon.weapon_type;
    if ((mask & (UINT32_C(1) << ((uint32_t)type & 31u))) != 0) return 1;
    flags = weapon.weapon_type < 0 ? weapons->type_mask(weapons->context, type) : weapon.weapon_flags;
    if ((mask & flags) != 0) return 1;
    owner = cg_character_pool_get(action->targets->actors->characters, number);
    pet = cg_character_pool_pet_by_number(action->targets->actors->characters, number);
    enemy = cg_battle_enemy_get(context->enemies, number);
    if (owner == NULL && pet == NULL && enemy == NULL) return -1;
    state.action[0] = 4;
    state.tech[0] = -1;
    if (cg_battle_actor_write(action->targets->actors, number, &state) != 1) return -1;
    if (owner != NULL) {
        owner->work_70c = owner->work_710 = owner->work_714 = owner->work_718 = 0;
        owner->work_724 = owner->work_728 = owner->work_72c = owner->work_730 = 0;
    } else if (pet != NULL) {
        pet->work_70c = pet->work_710 = pet->work_714 = pet->work_718 = 0;
        pet->work_724 = pet->work_728 = pet->work_72c = pet->work_730 = 0;
    } else memset(enemy->modifiers, 0, sizeof(enemy->modifiers));
    return 0;
}

static int assassination(int number, const cg_battle_action_open_context *context)
{
    static const int default_jobs[] = {50, 150};
    static const cg_battle_action_assassination_context defaults = {
        .jobs = default_jobs,
        .job_count = sizeof(default_jobs) / sizeof(default_jobs[0]),
        .maximum_grade = 10,
        .other_job_rate = 0.7f
    };
    const cg_battle_action_context *action = context->begin->action;
    const cg_battle_skill_context *skills = action->skills;
    const cg_battle_action_assassination_context *options =
        context->assassination == NULL ? &defaults : context->assassination;
    cg_battle_actor_state state;
    cg_battle_character_view source;
    cg_battle_character_view victim;
    cg_battle_assassination_skill_result selected;
    cg_character_runtime *owner;
    cg_battle_enemy *enemy;
    size_t job;
    int positions[21];
    int32_t rate;
    int target;
    int position;
    int index;
    int ranged;
    int draw;
    int slot;
    int status;

    if (cg_battle_character_read(action->targets->characters, number, &source) != 1) return -1;
    if (source.kind == 1) {
        if (cg_battle_actor_read(action->targets->actors, number, &state) != 1) return -1;
        if (state.action[0] != 4) return 1;
        if (options->job_count != 0 && options->jobs == NULL) return -1;
        owner = cg_character_pool_get(action->targets->actors->characters, number);
        if (owner == NULL) return -1;
        for (job = 0; job < options->job_count; ++job) {
            if (options->jobs[job] == owner->state.integers[52] ||
                options->jobs[job] == owner->state.integers[50]) break;
        }
        if (job == options->job_count) return 1;
    } else if (source.kind != 2) return 1;
    position = cg_battle_roster_position(&action->battle->roster, number, action->targets->characters);
    number = cg_battle_roster_character(&action->battle->roster, position, action->targets->characters);
    if (cg_battle_character_read(action->targets->characters, number, &source) != 1) return 1;
    if ((action->targets->ranged == NULL && action->targets->weapons == NULL) || skills == NULL || skills->techs == NULL ||
        skills->actors != action->targets->actors ||
        (skills->techs->count != 0 && skills->techs->entries == NULL) ||
        cg_battle_actor_read(action->targets->actors, number, &state) != 1) return -1;
    if (cg_battle_target_select(action->targets, position, state.target[0], 1, positions) < 0) return -1;
    target = cg_battle_roster_character(&action->battle->roster, positions[0], action->targets->characters);
    if (cg_battle_character_read(action->targets->characters, target, &victim) != 1) return 1;
    if (source.kind != 2) {
        if (positions[0] == position) return 1;
        if (action->battle->type != 2) {
            if (victim.kind == 1 || victim.kind == 3) return 1;
            enemy = cg_battle_enemy_get(context->enemies, target);
            if (enemy == NULL) return -1;
            if (enemy->state.integers[17] == 9) return 1;
        }
        if ((action->battle->skill_flags & UINT32_C(4)) != 0) return 1;
    }
    ranged = cg_battle_target_ranged(action->targets, number);
    if (ranged < 0) return -1;
    if (ranged == 1) return 1;
    if (source.kind == 2) {
        index = cg_tech_find_index(skills->techs, state.tech[0]);
        if (index < 0 || skills->techs->entries[index].fields[2] != 96) return 1;
        if (!cg_battle_skill_option(number, "SR:", 0, skills, &rate)) return -1;
    } else {
        slot = -1;
        if (source.kind == 3 && (options->pet_skill_slot == NULL ||
            options->pet_skill_slot(options->context, number, &slot) != 1)) return -1;
        status = cg_battle_skill_assassination_select(number, slot, options->maximum_grade, skills, &selected);
        if (status < 0) return -1;
        if (status == 0) return 1;
        if (!cg_battle_skill_assassination_rate(number, &selected, victim.level, action->battle->type,
                                                   options->other_job_rate, skills, &rate)) return -1;
    }
    draw = action->targets->random(action->targets->random_context, 0, 999);
    if (draw < 0 || draw > 999) return -1;
    if (source.kind != 2 && draw >= rate) return 1;
    state.action[0] = draw < rate ? 26 : 4;
    state.target[0] = positions[0];
    if (source.kind != 2) state.tech[0] = selected.tech;
    else if (draw >= rate) state.tech[0] = 0x1c84;
    return cg_battle_actor_write(action->targets->actors, number, &state) == 1 ? 1 : -1;
}

int cg_battle_action_open(cg_battle_turn_order *order, size_t index,
                             const cg_battle_action_open_context *context)
{
    const cg_battle_action_context *preparation;
    const cg_battle_turn_action *action;
    cg_battle_actor_state state;
    cg_battle_character_view view;
    cg_battle_magic_weapon weapon = {0};
    int side;
    int slot;
    int position;
    int status;

    if (context == NULL || context->begin == NULL || !valid(context->begin->action) ||
        context->pets == NULL || context->pets->action != context->begin->action || context->flush == NULL ||
        order == NULL || order->count > 42 || index >= order->count) return -1;
    preparation = context->begin->action;
    action = &order->actions[index];
    if (cg_battle_character_read(preparation->targets->characters, action->character, &view) != 1 ||
        cg_battle_actor_read(preparation->targets->actors, action->character, &state) != 1) return 0;
    if (state.state != 3 || (view.flags & 1u) != 0 || (state.flags & 1u) != 0) return 0;
    status = cg_battle_action_begin(action, context->begin);
    if (status < 0) return status;
    if ((action->side_flags & 1u) != 0) return 0;
    if (status == 0) {
        status = context->flush(context->context);
        if (status == CG_BATTLE_OUTPUT_TRANSCRIPT_FULL) return status;
        return status == 1 ? 0 : -1;
    }
    if (cg_battle_actor_read(preparation->targets->actors, action->character, &state) != 1) return -1;
    if (state.action[0] == 11 && cg_battle_action_combination_ready(order, index, context->pets) < 0) return -1;
    position = cg_battle_roster_position(&preparation->battle->roster, action->character,
                                            preparation->targets->characters);
    if (view.kind == 3) {
        status = cg_battle_action_pet_obedience(position, 0, context->pets);
        if (status == -2) return -1;
        if (status == 2) {
            status = context->flush(context->context);
            if (status == CG_BATTLE_OUTPUT_TRANSCRIPT_FULL) return status;
            return status == 1 ? 0 : -1;
        }
    } else if (view.kind == 2) {
        status = cg_battle_ai_talk_before_action(action->character, preparation->battle->side_markers[1],
                                              context->begin->weapons, context->talk,
                                              context->flush, context->context);
        if (status < 0) return status;
    }
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) preparation->battle->roster.entries[side][slot].fields[42] = 0;
    }
    weapon.animation = *context->begin->animation;
    if (cg_battle_magic_weapon_read(action->character, context->begin->weapons, &weapon) != 1) return -1;
    *context->begin->weather = weapon.weapon_class;
    *context->begin->animation = weapon.animation;
    if (weapon_gate(action->character, context) < 0) return -1;
    return assassination(action->character, context);
}

int cg_battle_action_prepare(const cg_battle_turn_action *action, const cg_battle_action_context *context)
{
    cg_battle_actor_state state;
    cg_battle_actor_state target_state;
    cg_battle_character_view view;
    cg_battle_entry *current;
    cg_battle_entry *target_entry;
    int number;
    int position;
    int target;
    int destination;
    int draw;
    int unchanged;
    int reachable;
    int first;

    if (!valid(context) || action == NULL || context->status == NULL) return -1;
    number = action->character;
    if (cg_battle_character_read(context->targets->characters, number, &view) != 1 ||
        cg_battle_actor_read(context->targets->actors, number, &state) != 1) return 0;
    if (state.state != 3 || (view.flags & 1u) != 0 || (state.flags & 1u) != 0) return 0;
    if ((action->side_flags & 1u) != 0) {
        state.action[0] = 0;
        return cg_battle_actor_write(context->targets->actors, number, &state) == 1 ? 0 : -1;
    }
    unchanged = cg_battle_action_confusion(number, 1, context);
    if (unchanged < 0 || cg_battle_actor_read(context->targets->actors, number, &state) != 1) return -1;
    current = entry(context, number, state.side);
    if (current == NULL) return -1;
    if (unchanged && current->fields[50] > 0) {
        current->fields[53] = 0;
        --current->fields[50];
        draw = context->targets->random(context->targets->random_context, 0, 9999);
        if (draw < 0 || draw > 9999) return -1;
        if (draw < current->fields[51]) {
            destination = current->fields[49];
            target = cg_battle_roster_position(&context->battle->roster, destination, context->targets->characters);
            if (!cg_battle_roster_alive(&context->battle->roster, target, context->targets->characters)) {
                memset(current->fields + 49, 0, sizeof(current->fields[0]) * 4);
            }
            else {
                reachable = cg_battle_target_reachable(context->targets, number, target);
                if (reachable < 0) return -1;
                if (reachable || ignores_range(state.action[0])) {
                    if (state.target[0] < 0 && state.side != -1) state.target[0] = target;
                    else if (state.target[0] >= 0 && state.target[0] < 20 &&
                             state.side != (state.target[0] >= 10)) state.target[0] = target;
                    else if (state.target[0] >= 20 && state.target[0] < 40 &&
                             state.side != (state.target[0] >= 30)) state.target[0] = target + 20;
                    current->fields[53] = 1;
                }
            }
        }
    }
    target_entry = cached_action_entry(context, number, &state);
    if (target_entry != NULL && target_entry->fields[58] != 0) {
        position = cg_battle_roster_position(&context->battle->roster, number, context->targets->characters);
        first = state.side == 0 ? 0 : 10;
        do {
            target = context->targets->random(context->targets->random_context, first, first + 9);
            if (target < first || target > first + 9) return -1;
        } while (target == position);
        state.action[0] = 4;
        state.target[0] = target;
        state.tech[0] = 0;
        if (cg_battle_actor_write(context->targets->actors, number, &state) != 1) return -1;
        target = cg_battle_target_retarget(context->targets, position, target);
        if (target == -2) return -1;
        state.target[0] = target;
        target_entry->fields[58] = 0;
        draw = context->targets->random(context->targets->random_context, 0, 99);
        if (draw < 0 || draw > 99) return -1;
        if (draw < 50) {
            destination = cg_battle_roster_character(&context->battle->roster, target, context->targets->characters);
            if (cg_battle_actor_read(context->targets->actors, destination, &target_state) == 1) {
                target_entry = cached_action_entry(context, destination, &target_state);
                if (target_entry != NULL) target_entry->fields[58] = 1;
            }
        }
    }
    if (cg_battle_actor_write(context->targets->actors, number, &state) != 1) return -1;
    position = cg_battle_roster_position(&context->battle->roster, number, context->targets->characters);
    return reflect_status(number, position, current, context);
}
