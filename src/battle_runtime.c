#include "battle_runtime.h"
#include "battle_ai.h"
#include "battle_dispatch.h"
#include "battle_equipment.h"
#include "battle_position.h"
#include "battle_entry.h"
#include "battle_settlement.h"

#include <limits.h>
#include <string.h>

int cg_battle_runtime_initialize_pool(cg_battle_runtime *battles, size_t count,
                                        int (*pooled_items)[CG_BATTLE_POOLED_ITEM_SLOTS])
{
    size_t number;
    int item;

    if (battles == NULL || count == 0 || count > INT_MAX) return 0;
    for (number = 0; number < count; ++number) {
        battles[number] = (cg_battle_runtime){0};
        battles[number].number = (int)number;
        if (pooled_items == NULL) continue;
        battles[number].pooled_items = pooled_items[number];
        for (item = 0; item < CG_BATTLE_POOLED_ITEM_SLOTS; ++item) pooled_items[number][item] = -1;
    }
    return 1;
}

int cg_battle_runtime_reserve(cg_battle_runtime *battles, size_t count, size_t *cursor,
                                  int pooled_items, int32_t now, int32_t microseconds)
{
    cg_battle_runtime *battle;
    size_t index;
    size_t searched;
    int side;
    int slot;

    if (battles == NULL || count == 0 || count > INT_MAX || cursor == NULL) return -1;
    index = *cursor;
    for (searched = 0; searched < count; ++searched) {
        if (index >= count) index = 0;
        battle = &battles[index];
        if (!battle->active) {
            *cursor = index + 1;
            battle->active = 1;
            battle->abort_pending = 0;
            battle->number = (int)index;
            battle->phase = 1;
            battle->round = 1;
            battle->winner = -1;
            battle->accounting_mode = 0;
            battle->action_death_talk = NULL;
            battle->settlement_prepared = 0;
            battle->settled_positions = 0;
            battle->settlement_fame_positions = 0;
            battle->settlement_reward_fame_positions = 0;
            battle->work_18 = 0;
            battle->skill_flags = 0;
            battle->work_60 = 0;
            battle->experience_total = 0;
            battle->wave_event = 0;
            battle->before_turn_round = -1;
            battle->loot_count = 0;
            battle->work_1e70 = 0;
            battle->completion = NULL;
            battle->completion_context = NULL;
            memset(battle->event_win_destination, 0, sizeof(battle->event_win_destination));
            battle->event_npc_number = -1;
            battle->event_npc_object = -1;
            battle->event_npc_image = 0;
            battle->event_respawn_minutes = 0;
            battle->event_encounter_mode = 0;
            battle->event_mine = 0;
            battle->event_dungeon_sequence = -1;
            battle->event_mine_mark_floor = 0;
            battle->event_win_notification = 0;
            memset(battle->event_owner_name, 0, sizeof(battle->event_owner_name));
            if (pooled_items == 1 && battle->pooled_items != NULL) {
                for (slot = 0; slot < CG_BATTLE_POOLED_ITEM_SLOTS; ++slot) battle->pooled_items[slot] = -1;
            }
            for (side = 0; side < 2; ++side) {
                for (slot = 0; slot < 10; ++slot) {
                    battle->settlement_passive_skills[side][slot] = 0;
                    battle->settlement_reward_progress[side][slot] = 0;
                    battle->settlement_rewards[side][slot] = (cg_battle_reward_grant_result){0};
                    battle->exits[side][slot] = (cg_battle_exit_progress){0};
                }
                for (slot = 0; slot < 11; ++slot) cg_battle_entry_reset(&battle->roster.entries[side][slot]);
                for (slot = 0; slot < 5; ++slot) {
                    battle->guild_entries[side][slot].guild = NULL;
                    battle->guild_entries[side][slot].values[0] = 0;
                    battle->guild_entries[side][slot].values[1] = 0;
                    battle->guild_entries[side][slot].values[2] = 0;
                    battle->guild_entries[side][slot].values[3] = 0;
                }
            }
            battle->watcher = -1;
            battle->watcher_previous = -1;
            battle->created_time = now;
            battle->created_microseconds = microseconds;
            battle->work_1e58 = 0;
            battle->work_1e38 = 0;
            return (int)index;
        }
        ++index;
    }
    return -1;
}

int cg_battle_runtime_watch_link(cg_battle_runtime *battles, size_t count,
                                    int watcher, int observed, int initiator)
{
    cg_battle_runtime *node;
    cg_battle_runtime *target;
    int following;

    if (battles == NULL || watcher < 0 || observed < 0 || watcher == observed ||
        (size_t)watcher >= count || (size_t)observed >= count || initiator < 0) return -1;
    node = &battles[watcher];
    target = &battles[observed];
    if (!node->active || !target->active || node->number != watcher || target->number != observed) return -1;
    following = target->watcher;
    if (following >= 0 && ((size_t)following >= count || following == watcher || following == observed)) return -1;
    node->phase = 6;
    node->type = 3;
    node->side_kind[0] = 0;
    node->side_kind[1] = 0;
    node->round = target->round;
    node->initiator = initiator;
    node->resource = target->resource;
    node->observed_battle = observed;
    target->watcher = watcher;
    node->watcher_previous = observed;
    node->watcher = following;
    if (following >= 0) battles[following].watcher_previous = watcher;
    return 1;
}

int cg_battle_runtime_release(int number, cg_battle_runtime *battles, size_t count,
                                  cg_item_pool *items, int pooled_items)
{
    cg_battle_runtime *battle;
    cg_battle_entry *entry;
    int previous;
    int following;
    int side;
    int slot;
    int field;

    if (battles == NULL || number < 0 || (size_t)number >= count || items == NULL) return -1;
    battle = &battles[number];
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            if (battle->exits[side][slot].stage != 0) return -1;
        }
    }
    if (pooled_items == 1 && battle->pooled_items != NULL &&
        (battle->loot_count < 0 || battle->loot_count > 15)) return -1;
    if (pooled_items == 1 && battle->pooled_items != NULL) {
        for (slot = 0; slot < battle->loot_count; ++slot) {
            int item = battle->pooled_items[slot];

            if (cg_item_pool_get(items, item) != NULL && !cg_item_pool_release(items, item)) return -1;
            battle->pooled_items[slot] = -1;
        }
    }
    battle->loot_count = 0;
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            entry = &battle->roster.entries[side][slot];
            for (field = 73; field < 76; ++field) {
                int item = entry->fields[field];

                if (cg_item_pool_get(items, item) != NULL && !cg_item_pool_release(items, item)) return -1;
                entry->fields[field] = -1;
            }
        }
    }
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) cg_battle_entry_reset(&battle->roster.entries[side][slot]);
    }
    previous = battle->watcher_previous;
    following = battle->watcher;
    if (previous >= 0 && (size_t)previous < count) battles[previous].watcher = following;
    if (following >= 0 && (size_t)following < count) battles[following].watcher_previous = previous;
    battle->watcher = -1;
    battle->watcher_previous = -1;
    battle->active = 0;
    battle->phase = 0;
    return 1;
}

int cg_battle_runtime_player_effects(void *context, int character, cg_battle_effects *effects)
{
    cg_battle_player_effects_context *access = context;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_actor_state actor;
    cg_battle_entry **cached;
    cg_battle_roster *roster;
    int slot;

    if (access == NULL || access->battles == NULL || access->actors == NULL ||
        access->actors->characters == NULL || effects == NULL ||
        cg_battle_actor_read(access->actors, character, &actor) != 1) return -1;
    owner = cg_character_pool_get(access->actors->characters, character);
    if (owner != NULL && owner->state.integers[0] == 1) cached = &owner->work_820;
    else {
        pet = cg_character_pool_pet_by_number(access->actors->characters, character);
        if (pet == NULL || pet->pet.fields[0] != 3) return -1;
        cached = &pet->work_820;
    }
    if (*cached == NULL || actor.battle < 0 || (size_t)actor.battle >= access->count) return 0;
    roster = &access->battles[actor.battle].roster;
    if (actor.side >= 0 && actor.side < 2) {
        for (slot = 0; slot < 11; ++slot) {
            if (*cached != &roster->entries[actor.side][slot]) continue;
            cg_battle_entry_effects(*cached, effects);
            return 1;
        }
    }
    *cached = NULL;
    return 0;
}

int cg_battle_runtime_bind_command_effects(const cg_battle_runtime_context *runtime,
                                             cg_battle_command_cycle_context *cycle,
                                             cg_battle_player_effects_context *storage)
{
    const cg_battle_ai_context *weapons;

    if (runtime == NULL || cycle == NULL || storage == NULL || runtime->battles == NULL ||
        runtime->actors == NULL || runtime->characters == NULL || runtime->characters->characters == NULL ||
        runtime->actors->characters != runtime->characters->characters || cycle->battles != runtime->battles ||
        cycle->battle_count != runtime->count || cycle->scene == NULL || cycle->scene->weapons == NULL ||
        (cycle->effects != NULL && cycle->effects != cg_battle_runtime_player_effects) ||
        (cycle->effects_context != NULL && cycle->effects_context != storage)) return 0;
    weapons = cycle->scene->weapons;
    if (weapons->characters != runtime->characters || weapons->actors != runtime->actors) return 0;
    storage->battles = runtime->battles;
    storage->count = runtime->count;
    storage->actors = runtime->actors;
    cycle->effects = cg_battle_runtime_player_effects;
    cycle->effects_context = storage;
    return 1;
}

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

typedef struct {
    const cg_battle_runtime_context *runtime;
    int number;
    int failed;
} leave_context;

int cg_battle_runtime_command_players(cg_battle_runtime *battle,
                                         const cg_battle_character_access *characters,
                                         const cg_battle_actor_access *actors)
{
    cg_character_runtime *owner;
    cg_battle_actor_state actor;
    int pending[2][5];
    int side;
    int slot;
    int number;
    int count = 0;

    if (battle == NULL || characters == NULL || actors == NULL || characters->characters == NULL ||
        actors->characters != characters->characters) return -1;
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 5; ++slot) {
            number = battle->roster.entries[side][slot].character;
            owner = cg_character_pool_get(characters->characters, number);
            pending[side][slot] = -1;
            if (owner == NULL || owner->state.integers[0] != 1) continue;
            if (cg_battle_actor_read(actors, number, &actor) != 1) return -1;
            if ((actor.flags & UINT32_C(1)) != 0) continue;
            pending[side][slot] = number;
            ++count;
        }
    }
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 5; ++slot) {
            battle->command_players[side][slot] = pending[side][slot];
            battle->initial_command_players[side][slot] = pending[side][slot];
        }
    }
    return count;
}

int cg_battle_runtime_level_averages(cg_battle_runtime *battle, const cg_battle_character_access *characters,
                                        int ignore_level_one,
                                        int (*encounter)(void *context, int character, int position), void *context)
{
    cg_battle_character_view view;
    uint32_t sums[2] = {0, 0};
    int counts[2] = {0, 0};
    int ones = 0;
    int side;
    int slot;
    int number;
    int32_t total;

    if (battle == NULL || characters == NULL || encounter == NULL) return -1;
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            number = battle->roster.entries[side][slot].character;
            if (cg_battle_character_read(characters, number, &view) != 1 ||
                (view.flags & UINT32_C(1)) != 0 || view.hp <= 0) continue;
            sums[side] += (uint32_t)view.level;
            ++counts[side];
            if (side == 1) {
                if (view.level == 1) ++ones;
                encounter(context, number, cg_battle_roster_position(&battle->roster, number, characters));
            }
        }
    }
    total = signed_value(sums[1]);
    if (ignore_level_one == 1 && counts[1] != ones &&
        (counts[1] - ones) * 16 < signed_value(sums[1] - (uint32_t)ones)) {
        counts[1] -= ones;
        total = signed_value(sums[1] - (uint32_t)ones);
    }
    battle->counters[1] = total / (counts[1] < 1 ? 1 : counts[1]);
    battle->counters[0] = signed_value(sums[0]) / (counts[0] < 1 ? 1 : counts[0]);
    return 1;
}

int cg_battle_runtime_initial_experience(cg_battle_runtime *battle,
                                           const cg_battle_character_access *characters, int messages_enabled,
                                           int (*locked)(void *context, int character), void *context)
{
    cg_battle_character_view view;
    cg_character_runtime *owner;
    uint32_t total = 0;
    volatile float average;
    int count = 0;
    int changed = 0;
    int threshold;
    int slot;

    if (battle == NULL || characters == NULL || characters->characters == NULL ||
        (messages_enabled && locked == NULL)) return -1;
    if (battle->type != 2) {
        for (slot = 0; slot < 10; ++slot) {
            if (cg_battle_character_read(characters, battle->roster.entries[1][slot].character, &view) != 1) continue;
            total += (uint32_t)view.level;
            if (slot != 1 || count != 0) ++count;
        }
    }
    if (count == 0) {
        battle->counters[1] = 1;
        battle->enemy_level_total = 1;
        return 0;
    }
    battle->enemy_level_total = signed_value(total);
    average = (float)signed_value(total) / (float)count;
    if (average < 0.0f) average = 1.0f;
    battle->counters[1] = (double)average < 2147483648.0 ? (int32_t)average : INT32_MIN;
    for (slot = 0; slot < 10; ++slot) {
        owner = cg_character_pool_get(characters->characters, battle->roster.entries[0][slot].character);
        if (owner == NULL || owner->state.integers[0] != 1) continue;
        threshold = owner->level_limit / 2 - 3;
        if (threshold < 1) threshold = 1;
        if ((float)threshold <= average) continue;
        battle->roster.entries[0][slot].fields[3] = signed_value(
            (uint32_t)battle->roster.entries[0][slot].fields[3] | UINT32_C(4));
        ++changed;
        if (messages_enabled && (owner->state.data_flags & UINT32_C(2)) != 0 &&
            locked(context, owner->number) != 1) return -1;
    }
    return changed;
}

int cg_battle_runtime_apply_surprise(cg_battle_runtime *battle, int result,
                                        const cg_battle_position_context *position)
{
    cg_battle_character_view view;
    cg_battle_entry *entry;
    int side;
    int slot;
    int target;

    if (battle == NULL || result < 0 || result > 2) return -1;
    if (result == 0) return 0;
    if (position == NULL || position->roster != &battle->roster || position->characters == NULL) return -1;
    side = result == 1 ? 1 : 0;
    battle->side_flags[side] |= UINT32_C(1);
    for (slot = 0; slot < 5; ++slot) {
        entry = &battle->roster.entries[side][slot];
        if (cg_battle_character_read(position->characters, entry->character, &view) != 1 ||
            view.kind != (side == 1 ? 2 : 1)) continue;
        target = signed_value((uint32_t)(side * 10) + (uint32_t)entry->fields[0]);
        if (cg_battle_position_swap(target, 1, position) != 1) return -1;
    }
    battle->work_1e58 = 1;
    return 1;
}

static int can_leave(const cg_battle_runtime *battle, const cg_battle_runtime_context *context)
{
    const cg_battle_exit_context *exit;

    if (context->leave != NULL) return 1;
    if (context->finishes == NULL || context->battles == NULL || battle->number < 0 ||
        (size_t)battle->number >= context->count || context->battles + battle->number != battle) return 0;
    exit = context->finishes[battle->number].exit;
    return exit != NULL && exit->death != NULL && exit->death->battle == battle &&
        exit->death->characters == context->characters;
}

static void leave(void *context, int character)
{
    leave_context *access = context;

    if (access->failed) return;
    if (access->runtime->leave != NULL) {
        access->runtime->leave(access->runtime->context, access->number, character);
    } else {
        const cg_battle_finish_context *finish = &access->runtime->finishes[access->number];
        cg_battle_character_view view;
        cg_battle_exit_result result;

        if (cg_battle_character_read(access->runtime->characters, character, &view) == 1 && view.kind == 2) {
            if (finish->actors == NULL ||
                cg_battle_enemy_leave(character, &access->runtime->battles[access->number],
                    finish->actors->enemies, finish->exit->items, finish->maximum_items) < 0)
                access->failed = 1;
        } else if (cg_battle_exit_complete(character, finish->exit, &result) < 0) {
            access->failed = 1;
        }
    }
}

int cg_battle_runtime_commands_finish(cg_battle_runtime *battle, int32_t now,
                                         const cg_battle_command_finish_context *context)
{
    uint32_t mask;

    if (battle == NULL || context == NULL || context->ready == NULL || context->recalculate == NULL ||
        context->characters == NULL || context->actors == NULL || context->characters->characters == NULL ||
        context->actors->characters != context->characters->characters) return -1;
    if (cg_battle_runtime_command_players(battle, context->characters, context->actors) < 0) return -1;
    battle->command_time = now;
    if (cg_battle_turn_command_wait(&battle->roster, context->actors) < 0 ||
        !cg_battle_turn_ready_mask(&battle->roster, context->characters, &mask) ||
        context->ready(context->ready_context, battle->number, mask) != 1) return -1;
    return cg_battle_turn_command_cleanup(&battle->roster, context->characters, context->actors,
                context->enemies, context->recalculate, context->recalculate_context) < 0 ? -1 : 1;
}

int cg_battle_runtime_scene_prepare(cg_battle_runtime *battle, uint32_t flags, cg_battle_output *output)
{
    int side;
    int status;

    if (battle == NULL || output == NULL || output->data == NULL || output->capacity == 0 ||
        output->used >= output->capacity || output->data[output->used] != '\0') return -1;
    output->used = 0;
    output->data[0] = '\0';
    if (battle->phase == 3) return cg_battle_output_append(output, "C|%X", 0x20u);
    if (battle->magic_duration > 0 && (flags & UINT32_C(1)) == 0) {
        --battle->magic_duration;
        if (battle->magic_duration == 0) battle->magic_flags = 0;
    }
    status = cg_battle_output_append(output, "C|%X|", (unsigned)battle->magic_flags);
    for (side = 0; side < 2; ++side) {
        if (battle->barriers[side].duration <= 0) continue;
        --battle->barriers[side].duration;
        if (battle->barriers[side].duration == 0) battle->barriers[side].tech = 0;
    }
    return status < 0 ? -1 : 1;
}

static const cg_battle_command_cycle_context *command_cycle(const cg_battle_runtime *battle,
                                                               const cg_battle_runtime_context *context)
{
    const cg_battle_command_cycle_context *cycle;

    if (context->command_cycles == NULL || battle->number < 0 || (size_t)battle->number >= context->count)
        return NULL;
    cycle = &context->command_cycles[battle->number];
    if (cycle->battles != context->battles || cycle->battle_count != context->count || cycle->scene == NULL ||
        cycle->scene->battle != battle || cycle->scene->weapons == NULL ||
        cycle->scene->weapons->characters != context->characters ||
        cycle->scene->weapons->actors != context->actors) return NULL;
    return cycle;
}

int cg_battle_runtime_timeout(cg_battle_runtime *battle, int32_t now,
                                const cg_battle_runtime_context *context)
{
    leave_context leaving;
    const cg_battle_command_cycle_context *cycle;
    cg_battle_character_view view;
    cg_battle_character_view mount;
    int character;
    int recipient;
    int side;
    int slot;

    if (battle == NULL || context == NULL || context->characters == NULL || !can_leave(battle, context) ||
        (context->timed_out == NULL && context->command_cycles == NULL)) return -1;
    if (signed_value((uint32_t)battle->command_time + 420u) >= now) return 0;
    leaving = (leave_context){context, battle->number, 0};
    cycle = command_cycle(battle, context);
    if (context->timed_out == NULL && (cycle == NULL || cycle->timed_out == NULL)) return -1;
    if (context->timeout_notice != NULL) context->timeout_notice(context->context, battle->number);
    else if (cycle != NULL && cycle->timeout_notice != NULL)
        cycle->timeout_notice(cycle->context, battle->number);
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            character = battle->roster.entries[side][slot].character;
            if (cg_battle_character_read(context->characters, character, &view) != 1 || view.kind == 2) continue;
            if (view.kind == 1 && cg_battle_character_read(context->characters, view.mount, &mount) == 1) {
                character = view.mount;
                view = mount;
            }
            if (view.state != 2) continue;
            recipient = character;
            if (view.kind == 3) {
                recipient = view.owner;
                if (recipient != character) {
                    if (cg_battle_character_read(context->characters, recipient, &mount) == 1)
                        leave(&leaving, recipient);
                    else recipient = -1;
                }
            }
            leave(&leaving, character);
            if (leaving.failed) return -1;
            if (recipient < 0) continue;
            if (cg_character_pool_get(context->characters->characters, recipient) != NULL &&
                cg_character_pool_leave_party(context->characters->characters, recipient, 0, context->party) < 0) return -1;
            if (context->timed_out != NULL) context->timed_out(context->context, recipient);
            else cycle->timed_out(cycle->context, recipient);
        }
    }
    return 1;
}



static int level_averages(cg_battle_runtime *battle, int32_t now, const cg_battle_runtime_context *context)
{
    cg_battle_level_average_context current;
    cg_battle_ai_context ai;

    if (context->level_average_contexts == NULL)
        return context->level_averages(context->context, battle->number) ? 1 : -1;
    current = context->level_average_contexts[battle->number];
    if (current.battle != battle || current.ai == NULL || current.ai->battle != battle ||
        current.ai->characters != context->characters || current.ai->actors != context->actors) return -1;
    ai = *current.ai;
    ai.timestamp = (uint32_t)now;
    ai.clock = NULL;
    current.ai = &ai;
    return cg_battle_ai_level_averages(&current);
}

static int initialize(cg_battle_runtime *battle, const cg_battle_runtime_context *context)
{
    const cg_battle_initialization_context *initialization;

    if (context->initializations == NULL)
        return context->initialize(context->context, battle->number) ? 1 : -1;
    initialization = &context->initializations[battle->number];
    if (initialization->battle != battle || initialization->characters != context->characters) return -1;
    return cg_battle_equipment_initialize(initialization);
}

static int next_wave(cg_battle_runtime *battle, int32_t now, const cg_battle_runtime_context *context)
{
    cg_battle_next_wave_context wave;
    cg_battle_enemy_generation_access access;
    cg_battle_enemy_generation_context generation;

    if (context->next_waves == NULL) return context->next_wave(context->context, battle->number);
    wave = context->next_waves[battle->number];
    if (wave.entry == NULL || wave.entry->battle != battle || wave.entry->characters != context->characters ||
        wave.entry->actors != context->actors || wave.generation == NULL || wave.generation->generation == NULL)
        return -1;
    access = *wave.generation;
    generation = *access.generation;
    generation.current_time = (uint32_t)now;
    access.generation = &generation;
    wave.generation = &access;
    return cg_battle_entry_next_wave(&wave);
}

static int commands(cg_battle_runtime *battle, int32_t now, const cg_battle_runtime_context *context)
{
    const cg_battle_command_cycle_context *cycle;

    if (context->command_cycles == NULL)
        return context->commands(context->context, battle->number) ? 1 : -1;
    cycle = command_cycle(battle, context);
    return cycle == NULL ? -1 : cg_battle_equipment_command_cycle(now, cycle);
}

static int execute(cg_battle_runtime *battle, int32_t now, const cg_battle_runtime_context *context)
{
    leave_context leaving = {context, battle->number, 0};
    int side;
    int ready = 1;
    int result;
    int watcher;
    size_t visited = 0;

    if (!can_leave(battle, context)) return -1;
    battle->before_turn_round = signed_value((uint32_t)battle->round + 1u);
    for (side = 0; side < 2; ++side) {
        result = cg_battle_turn_ready(&battle->roster, side, battle->side_kind[side], context->characters,
                                        context->actors, leave, &leaving);
        if (result < 0 || leaving.failed) return -1;
        if (!result) ready = 0;
    }
    watcher = battle->watcher;
    while (watcher >= 0 && (size_t)watcher < context->count) {
        cg_battle_runtime *following = context->battles + watcher;

        if (++visited > context->count) return -1;
        if (following->phase == 6) {
            if (context->command_cycles != NULL) {
                const cg_battle_command_cycle_context *cycle = command_cycle(battle, context);

                if (cycle == NULL || cycle->watcher == NULL || cycle->scene->output == NULL ||
                    cycle->scene->output->data == NULL ||
                    cg_battle_equipment_scene(UINT32_C(1), cycle->scene) != 1) return -1;
                cycle->watcher(cycle->context, watcher, cycle->scene->output->data);
            } else {
                result = context->watcher_commands(context->context, battle->number, watcher);
                if (!result && following->phase != 7) return -1;
            }
            following->phase = 7;
        }
        if (following->phase != 9) ready = 0;
        watcher = following->watcher;
    }
    result = cg_battle_runtime_timeout(battle, now, context);
    if (result < 0) return -1;
    if (!result && !ready) return 0;
    if (battle->type != 2) {
        if (context->enemy_ai != NULL) {
            cg_battle_enemy_command_context commands = *context->enemy_ai;

            commands.actors.battle = battle;
            commands.actors.characters = context->characters;
            commands.actors.actors = context->actors;
            commands.actors.timestamp = (uint32_t)now;
            commands.actors.clock = NULL;
            if (cg_battle_ai_enemy_commands(0, &commands) != 1) return -1;
        }
        else if (!context->enemy_commands(context->context, battle->number)) return -1;
    }
    if (context->executions != NULL) {
        cg_battle_dispatch_execution_context *execution = context->executions + battle->number;

        if (execution->turn == NULL || execution->turn->step == NULL || execution->turn->step->open == NULL ||
            execution->turn->step->open->begin == NULL || execution->turn->step->open->begin->action == NULL ||
            execution->turn->step->open->begin->action->battle != battle ||
            execution->turn->step->open->begin->action->targets == NULL ||
            execution->turn->step->open->begin->action->targets->characters != context->characters ||
            execution->turn->step->open->begin->action->targets->actors != context->actors ||
            execution->turn->finalize == NULL || execution->turn->finalize->runtime != context ||
            !cg_battle_dispatch_set_time(execution, (uint32_t)now) ||
            !cg_battle_dispatch_execute(execution, battle->number)) return -1;
    }
    else if (!context->execute(context->context, battle->number)) return -1;
    ready = 0;
    if (cg_battle_roster_count(&battle->roster, 1, context->characters) == 0) {
        battle->winner = 0;
        ready = 1;
    }
    if (cg_battle_roster_count(&battle->roster, 0, context->characters) == 0) {
        battle->winner = 1;
        ready = 1;
    }
    battle->round = signed_value((uint32_t)battle->round + 1u);
    if (battle->winner == 0 && battle->type != 2 && battle->next_wave != -1) {
        if (battle->next_wave == -2) {
            battle->next_wave = -1;
            battle->wave_event = -1;
        }
        else {
            result = next_wave(battle, now, context);
            if (result < 0) return -1;
            if (result) {
                if (level_averages(battle, now, context) != 1) return -1;
                battle->winner = -1;
                return commands(battle, now, context);
            }
        }
    }
    if (ready) battle->phase = 3;
    return commands(battle, now, context);
}

int cg_battle_runtime_poll_ready(const cg_battle_runtime_context *context)
{
    if (context == NULL || context->count > INT_MAX ||
        (context->count != 0 && context->battles == NULL) ||
        context->characters == NULL || context->actors == NULL ||
        (context->leave == NULL && context->finishes == NULL) ||
        (context->timed_out == NULL && context->command_cycles == NULL) ||
        (context->initialize == NULL && context->initializations == NULL) ||
        (context->enemy_commands == NULL && context->enemy_ai == NULL) ||
        (context->execute == NULL && context->executions == NULL) ||
        (context->next_wave == NULL && context->next_waves == NULL) ||
        (context->level_averages == NULL && context->level_average_contexts == NULL) ||
        (context->commands == NULL && context->command_cycles == NULL) ||
        (context->settle == NULL && context->finishes == NULL) ||
        (context->watcher_commands == NULL && context->command_cycles == NULL)) return 0;
    return 1;
}

int cg_battle_runtime_poll(int number, int32_t now, const cg_battle_runtime_context *context)
{
    cg_battle_runtime *battle;
    cg_battle_actor_state state;
    int side;
    int slot;

    if (!cg_battle_runtime_poll_ready(context) || number < 0 || (size_t)number >= context->count) return -1;
    battle = context->battles + number;
    if (!battle->active) return 0;
    if (battle->abort_pending || battle->number != number) return -1;
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            const cg_battle_exit_progress *pending = &battle->exits[side][slot];
            const cg_battle_exit_context *exit;
            cg_battle_exit_result result;
            int status;

            if (pending->stage == 0) continue;
            if (context->finishes == NULL) return -1;
            exit = context->finishes[number].exit;
            if (exit == NULL || exit->death == NULL || exit->death->battle != battle ||
                exit->death->characters != context->characters) return -1;
            status = pending->complete ? cg_battle_exit_complete(pending->character, exit, &result) :
                cg_battle_exit_detach(pending->character, exit, &result);
            if (status != 1) return -1;
        }
    }
    switch (battle->phase) {
    case 1:
        battle->last_poll = 0;
        battle->phase = 2;
        battle->round = 0;
        if (level_averages(battle, now, context) != 1) {
            return -1;
        }
        if (initialize(battle, context) != 1) {
            return -1;
        }
        return commands(battle, now, context);
    case 2:
        if (battle->last_poll >= now) return 0;
        battle->last_poll = now;
        return execute(battle, now, context);
    case 3:
        if (context->finishes != NULL) {
            const cg_battle_finish_context *finish = &context->finishes[number];

            if (finish->battles != context->battles || finish->count != context->count ||
                finish->actors == NULL || finish->actors->death == NULL ||
                finish->actors->death->battle != battle ||
                finish->actors->death->characters != context->characters) return -1;
            return cg_battle_settlement_finish(finish);
        }
        return context->settle(context->context, number) ? 1 : -1;
    case 7:
        battle->command_time = now;
        for (slot = 0; slot < 10; ++slot) {
            int character = battle->roster.entries[0][slot].character;

            if (cg_battle_actor_read(context->actors, character, &state) != 1 || state.state == 8) continue;
            state.state = 2;
            if (cg_battle_actor_write(context->actors, character, &state) != 1) return -1;
        }
        battle->phase = 8;
        return 1;
    case 8:
        if (cg_battle_runtime_timeout(battle, now, context) < 0) return -1;
        battle->round = signed_value((uint32_t)battle->round + 1u);
        battle->phase = 9;
        return 1;
    case 10:
        battle->phase = 7;
        return 1;
    default:
        return 0;
    }
}

static int skip_aborted_settlement(void *context, int side, int slot)
{
    (void)context;
    (void)side;
    (void)slot;
    return 1;
}

static int entry_in_battle(const cg_battle_runtime *battle, const cg_battle_entry *entry)
{
    if (entry == NULL) return 0;
    for (int side = 0; side < 2; ++side)
        for (int slot = 0; slot < 11; ++slot)
            if (entry == &battle->roster.entries[side][slot]) return 1;
    return 0;
}

static void detach_aborted_pet(cg_character_pet_slot *pet, int number, const cg_battle_runtime *battle)
{
    if (pet == NULL) return;
    if (entry_in_battle(battle, pet->work_820)) pet->work_820 = NULL;
    if (pet->work_69c != number) return;
    pet->work_69c = -1;
    pet->work_698 = 0;
    pet->pet.data_flags &= ~UINT32_C(1);
}

static void unlink_aborted_watchers(int number, const cg_battle_runtime_context *context)
{
    cg_battle_runtime *battle = &context->battles[number];
    int previous = battle->watcher_previous;
    int next = battle->watcher;
    int splice = battle->type == 3 && previous >= 0 && (size_t)previous < context->count &&
        previous != number && context->battles[previous].active && context->battles[previous].watcher == number &&
        (next == -1 || (next >= 0 && (size_t)next < context->count && next != number && next != previous &&
         context->battles[next].active && context->battles[next].watcher_previous == number));

    for (size_t i = 0; i < context->count; ++i) {
        cg_battle_runtime *other = &context->battles[i];
        if (!other->active || other == battle) continue;
        if (other->watcher == number) other->watcher = splice && (int)i == previous ? next : -1;
        if (other->watcher_previous == number) {
            other->watcher_previous = splice && (int)i == next ? previous : -1;
            if (other->type == 3 && other->watcher_previous == -1) other->abort_pending = 1;
        }
        if (other->type == 3 && other->observed_battle == number) {
            other->observed_battle = -1;
            other->abort_pending = 1;
        }
    }
}

static void detach_aborted_actors(int number, const cg_battle_runtime_context *context)
{
    cg_battle_runtime *battle = &context->battles[number];
    cg_character_pool *characters = context->characters->characters;
    const cg_battle_enemy_generation_access *enemy_pool = context->enemy_pool;
    size_t pet_base = cg_character_pool_pet_number_base(characters);
    size_t pet_capacity = cg_character_pool_pet_capacity(characters);
    for (size_t i = 0; i < cg_character_pool_capacity(characters); ++i) {
        cg_character_runtime *owner = cg_character_pool_get(characters, (int)i);
        if (owner == NULL || owner->state.integers[0] != 1) continue;
        if (entry_in_battle(battle, owner->work_820)) owner->work_820 = NULL;
        if (owner->work_69c == number) {
            owner->state.data_flags &= ~UINT32_C(1);
            cg_battle_actor_return_reset(characters, owner->number);
        }
        if (pet_capacity == 0 && owner->pets_loaded)
            for (int slot = 0; slot < 5; ++slot)
                detach_aborted_pet(cg_character_pool_pet(characters, owner->number, 0, slot), number, battle);
    }
    for (size_t i = 0; i < pet_capacity; ++i)
        detach_aborted_pet(cg_character_pool_pet_by_number(characters, (int)(pet_base + i)), number, battle);
    if (enemy_pool != NULL && enemy_pool->store != NULL) {
        cg_battle_enemy_store *store = enemy_pool->store;
        for (size_t i = 0; i < store->count; ++i) {
            cg_battle_enemy *enemy = &store->entries[i];
            if (!enemy->active) continue;
            if (entry_in_battle(battle, enemy->work_820)) enemy->work_820 = NULL;
            if (enemy->actor.battle != number) continue;
            enemy->actor.battle = -1;
            if (enemy_pool->release != NULL) enemy_pool->release(enemy_pool->context, enemy->number);
        }
    }
}

static void reclaim_battle(int number, const cg_battle_runtime_context *context)
{
    cg_battle_runtime *battle = &context->battles[number];
    cg_item_pool *items = cg_character_pool_items(context->characters->characters);
    int *pooled_items = battle->pooled_items;

    unlink_aborted_watchers(number, context);
    detach_aborted_actors(number, context);
    /* A failed exit may already have transferred some rewards to a character. */
    for (int side = 0; side < 2; ++side) {
        for (int slot = 0; slot < 11; ++slot) {
            cg_battle_entry *entry = &battle->roster.entries[side][slot];
            for (int field = 73; field < 76; ++field)
                if (cg_item_pool_owner(items, entry->fields[field]) < 0)
                    cg_item_pool_release(items, entry->fields[field]);
        }
    }
    if (battle->pooled_items != NULL) {
        for (int slot = 0; slot < CG_BATTLE_POOLED_ITEM_SLOTS; ++slot) {
            int item = battle->pooled_items[slot];
            if (cg_item_pool_owner(items, item) < 0) cg_item_pool_release(items, item);
            battle->pooled_items[slot] = -1;
        }
    }
    *battle = (cg_battle_runtime){0};
    battle->pooled_items = pooled_items;
    battle->number = number;
}

static void abort_battle(int number, const cg_battle_runtime_context *context)
{
    cg_battle_runtime *battle = &context->battles[number];
    const cg_battle_finish_context *finish;
    int side;
    int slot;

    if (battle->abort_pending) {
        reclaim_battle(number, context);
        return;
    }
    battle->abort_pending = 1;
    if (battle->number != number || context->finishes == NULL) return;
    finish = &context->finishes[number];
    if (finish->battles != context->battles || finish->count != context->count ||
        finish->exit == NULL || finish->exit->death == NULL ||
        finish->exit->death->battle != battle || finish->exit->death->characters != context->characters ||
        finish->actors == NULL || finish->actors->death != finish->exit->death) return;
    if (battle->type == 3) {
        int previous = battle->watcher_previous;
        int next = battle->watcher;

        if (previous < 0 || (size_t)previous >= context->count || previous == number ||
            !context->battles[previous].active || context->battles[previous].watcher != number ||
            (next >= 0 && ((size_t)next >= context->count || next == number ||
                !context->battles[next].active || context->battles[next].watcher_previous != number))) return;
    } else if (battle->watcher_previous != -1) return;

    /* Skip reward settlement and resume any partial detach as a full exit. */
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            if (battle->exits[side][slot].stage != 0) battle->exits[side][slot].complete = 1;
        }
    }
    cg_battle_exit_finished(finish->exit, context->battles, context->count,
        finish->actors->enemies, finish->maximum_items, finish->pooled, skip_aborted_settlement, NULL);
}

int cg_battle_runtime_poll_all(int32_t now, const cg_battle_runtime_context *context)
{
    size_t number;

    if (!cg_battle_runtime_poll_ready(context)) return -1;
    for (number = 0; number < context->count; ++number) {
        if (!context->battles[number].active) continue;
        if (cg_battle_runtime_poll((int)number, now, context) < 0)
            abort_battle((int)number, context);
    }
    return 1;
}
