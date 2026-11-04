#include "battle_turn.h"
#include "battle_enemy.h"

#include <limits.h>

int cg_battle_turn_workspace_initialize(cg_battle_turn_workspace *workspace)
{
    int i;

    if (workspace == NULL) return 0;
    for (i = 0; i < 40; ++i) workspace->attack_counts[i] = 1;
    for (i = 0; i < 80; ++i) workspace->targets[i] = -1;
    return 1;
}

int *cg_battle_turn_attack_slot(cg_battle_turn_workspace *workspace, size_t index)
{
    if (workspace == NULL || index >= 42) return NULL;
    return index < 40 ? &workspace->attack_counts[index] : &workspace->targets[index - 40];
}

int *cg_battle_turn_target_slot(cg_battle_turn_workspace *workspace, int index)
{
    if (workspace == NULL || index < -1 || index >= 80) return NULL;
    if (index == -1) return &workspace->attack_counts[39];
    return &workspace->targets[index];
}

int cg_battle_turn_secondary_factor(const cg_battle_roster *roster, int position,
                                    const cg_battle_character_access *characters, float *factor)
{
    cg_battle_character_view view;
    const cg_battle_entry *entry;
    int number;
    int slot;
    int side;

    if (roster == NULL || characters == NULL || factor == NULL) return -1;
    number = cg_battle_roster_character(roster, position, characters);
    if (cg_battle_character_read(characters, number, &view) != 1) return 0;
    side = position == 50 ? 0 : position == 51 ? 1 : position >= 10;
    slot = cg_battle_roster_slot(roster, number, characters);
    if (slot == 50 + side) slot = 10;
    if (slot < 0 || slot > 10) return -1;
    entry = &roster->entries[side][slot];
    *factor = entry->fields[44] > 0 ? ((float)entry->fields[45] + 100.0f) / 100.0f : 1.0f;
    if (*factor <= 0.0f) *factor = 1.0f;
    return 1;
}

int cg_battle_turn_secondary_queue(cg_battle_roster *roster, const int *positions, size_t capacity,
                                      int *count, int current_action,
                                      const cg_battle_character_access *characters, cg_battle_output *output,
                                      size_t *processed)
{
    cg_battle_character_view view;
    cg_battle_character_view rider;
    cg_battle_character_view occupant;
    cg_battle_entry *entry;
    int number;
    int position;
    int expired = 0;
    int side;
    int slot;
    int ended;

    if (roster == NULL || characters == NULL || output == NULL || count == NULL || processed == NULL ||
        *count < 0 || (size_t)*count > capacity || (*count != 0 && positions == NULL)) return -1;
    *processed = 0;
    while (*processed < (size_t)*count) {
        position = positions[*processed];
        if (position == -1) break;
        number = cg_battle_roster_character(roster, position, characters);
        if (cg_battle_character_read(characters, number, &view) != 1) break;
        if (view.kind == 3 && cg_battle_character_read(characters, view.rider, &rider) == 1) number = view.rider;
        ended = 0;
        for (side = 0; side < 2 && !ended; ++side) {
            for (slot = 0; slot < 10; ++slot) {
                entry = &roster->entries[side][slot];
                if (cg_battle_character_read(characters, entry->character, &occupant) != 1 ||
                    entry->character != number || current_action == 66 || entry->fields[44] < 1) continue;
                --entry->fields[44];
                if (entry->fields[44] != 0) continue;
                if (cg_battle_output_append(output, "PDN|%X|", (unsigned)position) < 0) return -1;
                ++expired;
                ended = 1;
                break;
            }
        }
        ++*processed;
    }
    *count = 0;
    return expired;
}

int cg_battle_turn_modifier_tick(cg_battle_roster *roster, int character, int position,
                                const cg_battle_character_access *characters,
                                const cg_battle_actor_access *actors, cg_battle_output *output)
{
    cg_battle_character_view source;
    cg_battle_character_view occupant;
    cg_battle_actor_state state;
    cg_battle_entry *entry;
    int side;
    int slot;
    int field;

    if (roster == NULL || characters == NULL || actors == NULL || output == NULL ||
        characters->characters != actors->characters ||
        cg_battle_character_read(characters, character, &source) != 1 ||
        cg_battle_actor_read(actors, character, &state) != 1) return -1;
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            entry = &roster->entries[side][slot];
            if (cg_battle_character_read(characters, entry->character, &occupant) != 1 ||
                (entry->character != character && (source.kind != 3 || entry->character != source.rider)) ||
                entry->fields[47] < 1) continue;
            --entry->fields[47];
            if (entry->fields[47] != 0) continue;
            state.flags &= ~UINT32_C(0x40000);
            if (cg_battle_actor_write(actors, character, &state) != 1) return -1;
            entry->fields[46] = entry->fields[47] = -1;
            for (field = 54; field < 58; ++field) entry->fields[field] = 0;
            if (cg_battle_output_append(output, "PUE|%X|", (unsigned)position) < 0) return -1;
            return 1;
        }
    }
    return 0;
}

int cg_battle_turn_modifier_record(const cg_battle_roster *roster, int character,
                                    const cg_battle_character_access *characters,
                                    int *positions, size_t capacity, int *count)
{
    cg_battle_character_view view;
    cg_battle_character_view mount;
    int number;
    int recorded = 0;
    int side;
    int slot;

    if (roster == NULL || characters == NULL || count == NULL || *count < 0 ||
        (size_t)*count > capacity || (capacity != 0 && positions == NULL) ||
        cg_battle_character_read(characters, character, &view) != 1) return -1;
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            number = roster->entries[side][slot].character;
            if (cg_battle_character_read(characters, number, &view) != 1) continue;
            if (view.kind == 1 && view.mounted &&
                cg_battle_character_read(characters, view.mount, &mount) == 1) number = view.mount;
            if (number != character) continue;
            if ((size_t)*count == capacity) return -1;
            positions[*count] = cg_battle_roster_position(roster, character, characters);
            ++*count;
            ++recorded;
        }
    }
    return recorded;
}

int cg_battle_turn_modifier_queue(cg_battle_roster *roster, const int *positions, size_t capacity,
                                    int *count, const cg_battle_character_access *characters,
                                    const cg_battle_actor_access *actors, cg_battle_output *output,
                                    size_t *processed)
{
    cg_battle_character_view view;
    int character;
    int expired = 0;
    int status;

    if (roster == NULL || count == NULL || characters == NULL || actors == NULL || output == NULL ||
        processed == NULL || characters->characters != actors->characters || *count < 0 ||
        (size_t)*count > capacity || (*count != 0 && positions == NULL)) return -1;
    *processed = 0;
    while (*processed < (size_t)*count) {
        if (positions[*processed] == -1) break;
        character = cg_battle_roster_character(roster, positions[*processed], characters);
        if (cg_battle_character_read(characters, character, &view) != 1) break;
        status = cg_battle_turn_modifier_tick(roster, character, positions[*processed], characters, actors, output);
        if (status < 0) return -1;
        expired += status;
        ++*processed;
    }
    *count = 0;
    return expired;
}

static int collect_actor(cg_battle_entry side_entries[11], int slot, int side,
                            uint32_t side_flags, int type, int round,
                            const cg_battle_turn_context *context, cg_battle_turn_order *order)
{
    cg_battle_entry *entry = &side_entries[slot];
    const cg_battle_entry *speed_entry = entry;
    const cg_character_runtime *player;
    const cg_character_pet_slot *pet;
    const cg_battle_enemy *enemy;
    cg_battle_character_view view;
    cg_battle_character_view owner;
    cg_battle_actor_state state;
    cg_battle_turn_action action = {0};
    cg_battle_effects effects;
    const cg_battle_effects *speed_effects = NULL;
    int number = entry->character;
    size_t first;
    int draw;
    int i;
    uint32_t speed;

    entry->fields[3] = (int32_t)((uint32_t)entry->fields[3] & ~UINT32_C(1));
    if (cg_battle_character_read(context->characters, number, &view) != 1) return 1;
    if (cg_battle_actor_read(context->actors, number, &state) != 1) return 0;
    state.last_target = -1;
    if (state.pending_status >= 1 && state.pending_status <= 6) {
        draw = context->random(context->random_context, 0, 100);
        if (draw < 0 || draw > 100) return 0;
        if (draw < state.pending_status_rate) {
            entry->fields[64 + state.pending_status] = 1;
            state.pending_status = 0;
        }
    }
    if (!cg_battle_actor_write(context->actors, number, &state)) return 0;
    if (view.kind == 1) {
        if (order->player_count >= 20) return 0;
        order->players[order->player_count++] = number;
        if (view.mounted) {
            number = view.mount;
            if (cg_battle_character_read(context->characters, number, &view) != 1) return 1;
            if (cg_battle_actor_read(context->actors, number, &state) != 1) return 0;
        }
    }
    if (view.kind == 3 && (cg_battle_character_read(context->characters, view.owner, &owner) != 1 ||
        (owner.flags & 1u) != 0)) return 1;
    if (order->count >= 42) return 0;
    first = order->count;
    if (view.kind == 1) {
        player = cg_character_pool_get(context->characters->characters, number);
        speed_entry = player == NULL ? NULL : player->work_820;
    } else if (view.kind == 3) {
        pet = cg_character_pool_get_pet(context->characters->characters, number);
        speed_entry = pet == NULL ? NULL : pet->work_820;
    } else if (context->characters->other == cg_battle_enemy_character_read) {
        enemy = cg_battle_enemy_get(context->characters->context, number);
        speed_entry = enemy == NULL ? NULL : enemy->work_820;
    }
    if (state.battle >= 0 && state.side == side) {
        for (i = 0; i < 11; ++i) {
            if (speed_entry != &side_entries[i]) continue;
            cg_battle_entry_effects(speed_entry, &effects);
            speed_effects = &effects;
            break;
        }
    }
    action.character = number;
    action.side = side;
    action.position = entry->fields[0];
    action.side_flags = side_flags;
    if (!cg_battle_actor_action_speed(context->actors, number, 0, order->mode,
                                        speed_effects, context->speed, &action.speed)) return 0;
    if ((side_flags & 1u) != 0) {
        state.flags |= UINT32_C(0x80);
        action.speed = -1000;
    }
    if (state.action[0] == 3000 && state.target[0] == 1 && view.type_state == 0) action.speed = 100000;
    order->actions[order->count++] = action;
    if (state.action[1] != -1) {
        if (order->count >= 42) return 0;
        action.secondary = 1;
        if (!cg_battle_actor_action_speed(context->actors, number, 1, order->mode + 1,
                                            speed_effects, context->speed, &action.speed)) return 0;
        if ((side_flags & 1u) != 0) {
            state.flags |= UINT32_C(0x80);
            action.speed = -1000;
        }
        if (order->actions[first].speed < action.speed) {
            draw = context->random(context->random_context, 0, 10);
            if (draw < 0 || draw > 10) return 0;
            speed = (uint32_t)order->actions[first].speed - 50u - (uint32_t)draw;
            action.speed = speed <= INT32_MAX ? (int32_t)speed : -1 - (int32_t)(UINT32_MAX - speed);
        }
        order->actions[order->count++] = action;
    }
    if (type == 2 && round == 0 && (state.action[0] == 6 || state.action[1] == 6)) {
        state.action[0] = 6;
        order->actions[first].speed = 100000;
    }
    return cg_battle_actor_write(context->actors, number, &state);
}

int cg_battle_turn_collect(cg_battle_roster *roster, int type, int round, const uint32_t side_flags[2],
                            int override_mode, int mode_chance, const cg_battle_turn_context *context,
                            cg_battle_turn_order *out)
{
    cg_battle_turn_order pending = {0};
    int chance;
    int draw;
    int side;
    int slot;

    if (roster == NULL || side_flags == NULL || context == NULL || context->actors == NULL ||
        context->characters == NULL || context->speed == NULL || context->random == NULL || out == NULL) return 0;
    draw = context->random(context->random_context, 0, 99);
    if (draw < 0 || draw > 99) return 0;
    chance = type == 2 ? context->duel_mode_chance : context->normal_mode_chance;
    if (override_mode) {
        unsigned int raw_chance = (uint8_t)mode_chance;

        chance = raw_chance <= INT8_MAX ? (int)raw_chance : (int)raw_chance - 256;
    }
    pending.mode = draw < chance ? (type == 2 ? 4 : 2) : 0;
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            if (!collect_actor(roster->entries[side], slot, side, side_flags[side], type, round,
                                context, &pending)) return 0;
        }
    }
    *out = pending;
    return 1;
}

int cg_battle_turn_command_prepare_player(cg_battle_roster *roster, int side, int slot,
                                             const cg_battle_character_access *characters, int *force)
{
    cg_character_runtime *owner;
    cg_battle_entry *entry;

    if (roster == NULL || characters == NULL || characters->characters == NULL || force == NULL ||
        side < 0 || side > 1 || slot < 0 || slot >= 10) return -1;
    entry = &roster->entries[side][slot];
    owner = cg_character_pool_get(characters->characters, entry->character);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    owner->work_a94 = owner->work_a98 = owner->work_a9c = owner->work_aa0 = -1;
    *force = entry->fields[43];
    if (entry->fields[43] > 0) --entry->fields[43];
    return 1;
}

int cg_battle_turn_command_prepare(cg_battle_roster *roster, const cg_battle_character_access *characters)
{
    int side;
    int slot;
    int force;
    int status;
    int count = 0;

    if (roster == NULL || characters == NULL || characters->characters == NULL) return -1;
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            status = cg_battle_turn_command_prepare_player(roster, side, slot, characters, &force);
            if (status < 0) return -1;
            count += status;
        }
    }
    return count;
}

int cg_battle_turn_scene_flags(cg_battle_entry *entry, int number, uint32_t side_flags,
                                  const cg_battle_actor_access *actors, cg_battle_enemy_store *enemies,
                                  uint32_t *flags)
{
    cg_battle_scene_flags_state state = {0};
    cg_battle_effects effects;
    cg_battle_actor_state actor;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    const int32_t *elements;
    uint32_t pending;
    int status;
    int i;

    if (entry == NULL || actors == NULL || actors->characters == NULL || flags == NULL ||
        cg_battle_actor_read(actors, number, &actor) != 1) return -1;
    if ((actor.flags & UINT32_C(1)) != 0) return 0;
    owner = cg_character_pool_get(actors->characters, number);
    if (owner != NULL && owner->state.integers[0] == 1) {
        state.kind = 1;
        state.selected_pet = owner->state.integers[64];
        state.treatment_present = owner->work_7f8 != 0;
        state.work_8a8 = owner->work_8a8;
        state.data_flags = owner->state.data_flags;
        elements = owner->status.elements;
    } else {
        pet = cg_character_pool_pet_by_number(actors->characters, number);
        if (pet != NULL && pet->pet.fields[0] == 3) {
            state.kind = 3;
            state.data_flags = pet->pet.data_flags;
            elements = pet->status.elements;
        } else {
            enemy = cg_battle_enemy_get(enemies, number);
            if (enemy == NULL) return -1;
            state.kind = enemy->state.integers[0];
            state.data_flags = enemy->state.data_flags;
            elements = enemy->work_6c4;
        }
    }
    state.state = actor.state;
    state.side_flags = side_flags;
    state.entry_marker = entry->fields[44];
    for (i = 0; i < 4; ++i) state.elements[i] = elements[i];
    cg_battle_entry_effects(entry, &effects);
    status = cg_battle_effects_scene_flags(&effects, &state, &actor.flags, &pending);
    if (status != 1 || cg_battle_actor_write(actors, number, &actor) != 1) return -1;
    cg_battle_entry_set_effects(entry, &effects);
    *flags = pending;
    return 1;
}

static int command_cleanup_actor(int number, const cg_battle_actor_access *actors, cg_battle_enemy_store *enemies)
{
    cg_character_runtime *owner = cg_character_pool_get(actors->characters, number);
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    int i;

    if (cg_battle_actor_clear_commands(actors, number) != 1) return 0;
    if (owner != NULL) {
        owner->other_flags &= ~UINT32_C(0x100);
        owner->work_a94 = owner->work_a98 = owner->work_a9c = owner->work_aa0 = -1;
        return 1;
    }
    pet = cg_character_pool_pet_by_number(actors->characters, number);
    if (pet != NULL) {
        pet->other_flags &= ~UINT32_C(0x100);
        for (i = 0; i < 4; ++i) pet->work_a94[i] = -1;
        return 1;
    }
    enemy = cg_battle_enemy_get(enemies, number);
    if (enemy == NULL) return 0;
    enemy->other_flags &= ~UINT32_C(0x100);
    for (i = 0; i < 4; ++i) enemy->work_a94[i] = -1;
    return 1;
}

int cg_battle_turn_command_cleanup(cg_battle_roster *roster, const cg_battle_character_access *characters,
                                      const cg_battle_actor_access *actors, cg_battle_enemy_store *enemies,
                                      int (*recalculate)(void *context, int number), void *context)
{
    cg_battle_character_view view;
    cg_battle_actor_state actor;
    cg_battle_entry *entry;
    int side;
    int slot;
    int count = 0;

    if (roster == NULL || characters == NULL || actors == NULL || characters->characters == NULL ||
        actors->characters != characters->characters || recalculate == NULL) return -1;
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            entry = &roster->entries[side][slot];
            entry->fields[8] = -1;
            if (cg_battle_character_read(characters, entry->character, &view) != 1) continue;
            if (!command_cleanup_actor(entry->character, actors, enemies)) return -1;
            if (view.kind == 1 && view.mount >= 0 && !command_cleanup_actor(view.mount, actors, enemies)) return -1;
            entry->fields[42] = 0;
            if (cg_battle_actor_read(actors, entry->character, &actor) != 1) return -1;
            actor.flags &= ~UINT32_C(8);
            if (cg_battle_actor_write(actors, entry->character, &actor) != 1 ||
                recalculate(context, entry->character) != 1) return -1;
            ++count;
        }
    }
    return count;
}

int cg_battle_turn_command_wait(const cg_battle_roster *roster, const cg_battle_actor_access *actors)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_actor_state actor;
    int side;
    int slot;
    int number;
    int count = 0;

    if (roster == NULL || actors == NULL || actors->characters == NULL) return -1;
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            number = roster->entries[side][slot].character;
            if (cg_battle_actor_read(actors, number, &actor) != 1) continue;
            owner = cg_character_pool_get(actors->characters, number);
            if (owner != NULL && owner->state.integers[0] == 1 && owner->work_7d8 != -1) {
                pet = cg_character_pool_pet(actors->characters, number, 0, owner->work_7d8);
                if (pet != NULL && pet->pet.fields[0] != 0) {
                    actor.state = 9;
                    if (cg_battle_actor_write(actors, number, &actor) != 1) return -1;
                    number = pet->number;
                    if (cg_battle_actor_read(actors, number, &actor) != 1) return -1;
                }
            }
            if (actor.action[0] != 1005 && actor.action[0] != 1009 &&
                actor.action[0] != 1010 && actor.action[0] != 2504) actor.action[0] = 0;
            actor.state = 2;
            actor.fp_cost_cache = -1;
            if (cg_battle_actor_write(actors, number, &actor) != 1) return -1;
            ++count;
        }
    }
    return count;
}

int cg_battle_turn_command_player_flags(cg_battle_roster *roster, const uint32_t side_flags[2],
                                          int side, int slot, const cg_battle_character_access *characters,
                                          uint32_t *flags)
{
    cg_character_runtime *owner;
    cg_battle_entry *entry;
    uint32_t pending;

    if (roster == NULL || side_flags == NULL || characters == NULL || characters->characters == NULL ||
        side < 0 || side > 1 || slot < 0 || slot >= 10 || flags == NULL) return -1;
    entry = &roster->entries[side][slot];
    owner = cg_character_pool_get(characters->characters, entry->character);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    pending = (side_flags[side] & UINT32_C(1)) != 0 ? UINT32_C(0x1e) : side_flags[side ^ 1] & UINT32_C(1);
    if ((owner->other_flags & UINT32_C(0x80)) != 0) {
        pending |= UINT32_C(0x2001c);
        owner->other_flags &= ~UINT32_C(0x100);
    }
    if ((owner->state.data_flags & UINT32_C(1)) != 0) pending |= UINT32_C(0x2001c);
    if (entry->fields[48] > 0) {
        owner->work_6a4 = 2504;
        pending |= UINT32_C(4);
    }
    *flags = pending;
    return 1;
}

int cg_battle_turn_command_pet_flags(const cg_battle_roster *roster, int side, int slot,
                                       const cg_battle_character_access *characters,
                                       const cg_battle_effects *pet_effects, uint32_t incoming,
                                       uint32_t *flags, int *pet_number)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    const cg_battle_entry *companion;
    uint32_t pending;

    if (roster == NULL || characters == NULL || characters->characters == NULL ||
        side < 0 || side > 1 || slot < 0 || slot >= 10 || flags == NULL || pet_number == NULL) return -1;
    owner = cg_character_pool_get(characters->characters, roster->entries[side][slot].character);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    *pet_number = -1;
    if (owner->state.integers[64] < 0) {
        *flags = incoming | UINT32_C(8);
        return 1;
    }
    pet = cg_character_pool_pet(characters->characters, owner->number, 0, owner->state.integers[64]);
    if (pet == NULL || pet->pet.fields[0] == 0) {
        *flags = incoming | UINT32_C(0x10);
        return 1;
    }
    *pet_number = pet->number;
    pending = incoming | (owner->work_7d8 != -1 ? UINT32_C(0x10014) : UINT32_C(0x10));
    if ((pet->pet.data_flags & UINT32_C(1)) != 0 || !cg_battle_effects_can_act(pet_effects))
        pending |= UINT32_C(0x20008);
    companion = &roster->entries[side][(slot + 5) % 10];
    if (companion->character == pet->number && companion->fields[48] > 0)
        pending |= companion->fields[48] == 1 ? UINT32_C(8) : UINT32_C(0x20008);
    pending |= (pet->work_6bc & UINT32_C(1)) != 0 ? UINT32_C(0x20008) : UINT32_C(0x30);
    *flags = pending;
    return 1;
}

static int compare(const cg_battle_turn_action *a, const cg_battle_turn_action *b)
{
    uint32_t difference = (uint32_t)b->speed - (uint32_t)a->speed;

    return difference <= INT32_MAX ? (int32_t)difference : -1 - (int32_t)(UINT32_MAX - difference);
}

int cg_battle_turn_command_riding_allowed(cg_character_pool *characters, int number,
                                            const cg_character_login_calculation_context *calculation,
                                            const cg_ride_pet_table *rides, const cg_battle_effects *pet_effects)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    int level;

    if (characters == NULL) return -1;
    owner = cg_character_pool_get(characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    if (owner->work_7d8 != -1) return 1;
    if (calculation == NULL || rides == NULL ||
        !cg_character_pool_riding_level(characters, number, calculation, &level)) return -1;
    if (level <= 0) return 0;
    pet = cg_character_pool_pet(characters, number, 0, owner->state.integers[64]);
    if (pet == NULL || pet->pet.fields[0] == 0 || (pet->pet.data_flags & UINT32_C(1)) != 0 ||
        (pet->work_6bc & UINT32_C(1)) != 0 || !cg_battle_effects_can_act(pet_effects) ||
        cg_character_pet_riding_tech(&pet->pet) == -1) return 0;
    return cg_ride_pet_speed(rides, pet->pet.fields[2], 1) != -1;
}

static void swap_actions(cg_battle_turn_action *a, cg_battle_turn_action *b)
{
    cg_battle_turn_action saved = *a;

    *a = *b;
    *b = saved;
}

/* Match the Windows CRT's tie ordering before combination selection. */
static void sort_actions(cg_battle_turn_action *actions, int first, int last)
{
    int pivot;
    int lower;
    int upper;
    int maximum;
    int i;

    if (last - first < 8) {
        for (; last > first; --last) {
            maximum = first;
            for (i = first + 1; i <= last; ++i) {
                if (compare(actions + i, actions + maximum) > 0) maximum = i;
            }
            swap_actions(actions + maximum, actions + last);
        }
        return;
    }
    pivot = first + (last - first + 1) / 2;
    if (compare(actions + first, actions + pivot) > 0) swap_actions(actions + first, actions + pivot);
    if (compare(actions + first, actions + last) > 0) swap_actions(actions + first, actions + last);
    if (compare(actions + pivot, actions + last) > 0) swap_actions(actions + pivot, actions + last);

    lower = first;
    upper = last;
    for (;;) {
        do { ++lower; }
        while (lower <= last && (lower == pivot || compare(actions + lower, actions + pivot) <= 0));
        do { --upper; }
        while (upper > pivot && compare(actions + upper, actions + pivot) > 0);
        if (upper < lower) break;
        swap_actions(actions + lower, actions + upper);
        if (pivot == upper) pivot = lower;
    }
    while (upper > first && compare(actions + upper, actions + pivot) == 0) --upper;
    sort_actions(actions, first, upper);
    sort_actions(actions, lower, last);
}

void cg_battle_turn_sort(cg_battle_turn_order *order)
{
    if (order == NULL || order->count > 42) return;
    sort_actions(order->actions, 0, (int)order->count - 1);
}

int cg_battle_turn_ready_mask(const cg_battle_roster *roster,
                                const cg_battle_character_access *characters, uint32_t *mask)
{
    cg_battle_character_view view;
    cg_battle_character_view mount;
    uint32_t pending = 0;
    int side;
    int slot;
    int position;

    if (roster == NULL || characters == NULL || mask == NULL) return 0;
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            const cg_battle_entry *entry = &roster->entries[side][slot];

            if (cg_battle_character_read(characters, entry->character, &view) != 1) continue;
            if (view.kind == 1 && cg_battle_character_read(characters, view.mount, &mount) == 1) view = mount;
            if (view.state != 3 && view.kind != 2) continue;
            position = entry->fields[0] == slot ? slot : slot < 5 ? slot + 5 : slot - 5;
            pending |= UINT32_C(1) << (side * 10 + position);
        }
    }
    *mask = pending;
    return 1;
}

int cg_battle_turn_ready(cg_battle_roster *roster, int side, int side_kind,
                            const cg_battle_character_access *characters,
                            const cg_battle_actor_access *actors,
                            void (*leave)(void *context, int character), void *context)
{
    cg_battle_character_view view;
    cg_battle_character_view mount;
    cg_battle_actor_state state;
    int ready = 1;
    int slot;
    int number;

    if (roster == NULL || side < 0 || side > 1 || characters == NULL || actors == NULL || leave == NULL) return -1;
    if (side_kind == 1) return 1;
    for (slot = 0; slot < 10; ++slot) {
        number = roster->entries[side][slot].character;
        if (cg_battle_character_read(characters, number, &view) != 1) continue;
        if (view.kind == 1 && cg_battle_character_read(characters, view.mount, &mount) == 1) number = view.mount;
        if (cg_battle_actor_read(actors, number, &state) != 1) return -1;
        if (state.state == 1 || state.state == 3 || state.state == 5 || state.state == 8) continue;
        if (state.state == 2) ready = 0;
        else leave(context, roster->entries[side][slot].character);
    }
    return ready;
}
