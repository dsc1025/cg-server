#include "battle_exit.h"
#include "battle_guild.h"
#include "battle_settlement.h"

#include <limits.h>
#include <string.h>

static int finish_player(const cg_battle_exit_context *context, const cg_battle_exit_result *result,
                            size_t index, cg_battle_exit_progress *progress);

static int return_pending_effect(cg_character_runtime *owner, const cg_battle_return_context *context)
{
    cg_character_pet_slot *pet;

    if (owner->work_7e8 != 0) {
        if (context->effect(context->context, owner->number, 47, 1) != 1) return -1;
        owner->work_7e8 = 0;
    } else {
        pet = cg_character_pool_pet(context->characters, owner->number, 0, owner->work_7d8);
        if (pet != NULL && pet->work_7e8 != 0) {
            if (context->effect(context->context, owner->number, 47, 1) != 1) return -1;
            pet->work_7e8 = 0;
        }
    }
    return 1;
}

int cg_battle_exit_return(int number, const cg_battle_return_context *context)
{
    cg_character_runtime *owner;
    cg_character_runtime *leader;
    cg_character_runtime *member;
    cg_character_pet_slot *pet;
    int members[5];
    int count;
    int event;
    int status;
    int i;

    if (context == NULL || context->characters == NULL || context->titles == NULL || context->map == NULL ||
        context->effect == NULL || context->injury == NULL || context->display_injury == NULL ||
        context->party == NULL || context->fever == NULL) return -1;
    owner = cg_character_pool_get(context->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    if (cg_battle_actor_return_reset(context->characters, number) != 1 ||
        context->titles(context->context, number) != 1 ||
        cg_battle_actor_return_pet_states(context->characters, number) != 1 ||
        context->map(context->context, number) != 1) return -1;
    if (owner->work_848 == 1) {
        owner->work_848 = 0;
        event = 42;
    } else if (owner->work_894 == 1) {
        owner->work_894 = 0;
        event = 44;
    } else {
        owner->work_848 = 0;
        event = 40;
    }
    if (context->effect(context->context, number, event, -1) != 1) return -1;
    if (owner->work_82c == 2) {
        leader = cg_character_pool_get(context->characters, owner->party_members[0]);
        if (leader != NULL && leader->work_698 > 0 && leader->work_698 != 6 &&
            (owner->state.data_flags & UINT32_C(1)) == 0) {
            if (context->join == NULL || context->text == NULL) return -1;
            status = context->join(context->context, number, leader->number);
            if (status < 0) return -1;
            if (status != 0 && context->text(context->context, number,
                context->join_failed_message == NULL ? "" : context->join_failed_message) < 0) return -1;
        }
    }
    if (context->injury(context->context, number) != 1) return -1;
    if (owner->work_82c == 0) {
        if (return_pending_effect(owner, context) != 1) return -1;
        pet = cg_character_pool_pet(context->characters, number, 0, owner->display_pet);
        if (pet != NULL) {
            if (context->display_injury(context->context, number, owner->display_pet) != 1) return -1;
            if (pet->work_7e8 != 0) {
                if (context->effect(context->context, number, 49, 1) != 1) return -1;
                pet->work_7e8 = 0;
            }
        }
    } else if (owner->work_82c == 1 || cg_character_pool_get(context->characters, owner->party_members[0]) != NULL) {
        count = cg_character_pool_party_members(context->characters, number, members);
        if (count < 0) return -1;
        for (i = 0; i < count; ++i) {
            member = cg_character_pool_get(context->characters, members[i]);
            if (member != NULL && member->work_698 != 0) break;
        }
        if (i == count) {
            if (context->party(context->context, number) != 1) return -1;
            for (i = 0; i < count; ++i) {
                member = cg_character_pool_get(context->characters, members[i]);
                if (member != NULL && return_pending_effect(member, context) != 1) return -1;
            }
        }
    }
    return context->fever(context->context, number) == 1 ? 1 : -1;
}

static int exit_character(int number, int complete, const cg_battle_exit_context *context, cg_battle_exit_result *result)
{
    const cg_battle_death_context *death;
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_character_runtime *rider;
    cg_character_pet_slot *pet = NULL;
    cg_battle_entry *entry;
    cg_battle_exit_progress *progress;
    size_t index;
    int side;
    int slot;

    if (context == NULL || context->death == NULL || result == NULL || context->items == NULL ||
        context->equipment_updated == NULL) return -1;
    death = context->death;
    if (death->battle == NULL || death->characters == NULL || death->skills == NULL || death->skills->actors == NULL ||
        death->characters->characters == NULL ||
        death->characters->characters != death->skills->actors->characters) return -1;
    characters = death->characters->characters;
    memset(result, 0, sizeof(*result));
    result->character = number;
    owner = cg_character_pool_get(characters, number);
    if (owner != NULL && owner->state.integers[0] == 1) {
        if (owner->work_4148 != 0) owner->work_414c = 1;
    }
    else {
        owner = NULL;
        pet = cg_character_pool_pet_by_number(characters, number);
        if (pet == NULL || pet->pet.fields[0] != 3) return -1;
    }
    result->equipment_updates = cg_battle_equipment_exit_updates(characters, number,
                                                                    context->equipment_updated, context->context);
    if (result->equipment_updates < 0) return -1;
    if (pet != NULL && pet->work_858 != 0) {
        rider = cg_character_pool_get(characters, pet->work_85c);
        if (rider != NULL && rider->state.integers[0] == 1) {
            owner = rider;
            pet = NULL;
            number = rider->number;
        }
    }
    result->character = number;
    if (!death->battle->active) return 0;
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            entry = &death->battle->roster.entries[side][slot];
            progress = &death->battle->exits[side][slot];
            if (progress->stage != 0) {
                if (progress->character != number) continue;
                if (owner == NULL || progress->complete != complete ||
                    (entry->character != -1 && entry->character != number)) return -1;
            } else if (entry->character != number) continue;
            index = result->count++;
            result->sides[index] = side;
            result->slots[index] = slot;
            if (progress->stage == 0) {
                int paired = death->battle->roster.entries[side][(slot + 5) % 10].character;
                const cg_character_pet_slot *companion = cg_character_pool_pet_by_number(characters, paired);

                result->companions[index] = owner != NULL && companion != NULL &&
                    companion->owner_number == number ? paired : -1;
                if (cg_battle_entry_leave(entry, context->items) != 1) return -1;
                if (owner != NULL) {
                    if (owner->work_820 == entry) owner->work_820 = NULL;
                    progress->character = number;
                    progress->companion = result->companions[index];
                    progress->complete = complete;
                    progress->stage = 1;
                }
            } else result->companions[index] = progress->companion;
            if (owner != NULL) {
                owner->work_698 = 6;
                owner->state.data_flags &= ~UINT32_C(1);
                if (progress->stage == 1) {
                    if (cg_battle_death_exit_experience(number, death) != 1) return -1;
                    progress->stage = 2;
                }
                if (progress->stage == 2) {
                    if (cg_battle_guild_leave(death->battle, side, slot) != 1) return -1;
                    progress->stage = 3;
                }
                if (progress->stage == 3) {
                    if (cg_battle_actor_exit_resources(characters, number, death->battle->type,
                        &progress->resources) != 1) return -1;
                    progress->stage = 4;
                }
                result->resources[index] = progress->resources;
                if (complete && finish_player(context, result, index, progress) != 1) return -1;
                progress->stage = 0;
            }
            else {
                if (pet->work_820 == entry) pet->work_820 = NULL;
                pet->work_698 = 6;
                pet->pet.data_flags &= ~UINT32_C(1);
            }
            break;
        }
    }
    return result->count == 0 ? 0 : 1;
}

int cg_battle_exit_detach(int number, const cg_battle_exit_context *context, cg_battle_exit_result *result)
{
    return exit_character(number, 0, context, result);
}

int cg_battle_exit_complete(int number, const cg_battle_exit_context *context, cg_battle_exit_result *result)
{
    return exit_character(number, 1, context, result);
}

int cg_battle_exit_logout(int number, const cg_battle_exit_context *context, cg_battle_exit_result *result)
{
    const cg_battle_death_context *death;
    cg_character_runtime *owner;
    cg_battle_duel_escape_result duel;
    int position;
    int accepted;

    if (context == NULL || context->death == NULL || result == NULL ||
        context->items == NULL || context->equipment_updated == NULL) return -1;
    death = context->death;
    if (death->battle == NULL || death->characters == NULL || death->characters->characters == NULL ||
        death->skills == NULL || death->skills->actors == NULL ||
        death->characters->characters != death->skills->actors->characters) return -1;
    owner = cg_character_pool_get(death->characters->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    if (owner->work_698 == 0 || owner->work_69c < 0) return 0;
    if (owner->work_69c != death->battle->number) return -1;
    position = cg_battle_roster_position(&death->battle->roster, number, death->characters);
    if (position < 0) return cg_battle_exit_complete(number, context, result);
    if (death->battle->active) {
        if (cg_battle_settlement_duel_escape(number, death, &duel) < 0) return -1;
        if (death->battle->type == 2) {
            uint32_t experience = (uint32_t)owner->state.integers[245] + (uint32_t)owner->work_778;

            owner->state.integers[245] = experience <= INT32_MAX ? (int32_t)experience :
                                            -1 - (int32_t)(UINT32_MAX - experience);
        }
    }
    (void)cg_battle_skill_escape_fame(death->battle, position, death->characters,
                                        death->skills->jobs, death->fame, &accepted);
    return cg_battle_exit_complete(number, context, result);
}

int cg_battle_exit_withdraw(int number, const cg_battle_withdraw_context *context)
{
    cg_character_runtime *owner;
    cg_character_pool *characters;
    cg_battle_exit_result result;

    if (context == NULL || context->exit == NULL || context->exit->death == NULL ||
        context->exit->death->characters == NULL || context->exit->death->battle == NULL ||
        (context->party == NULL && context->leave_party == NULL) || context->text == NULL) return -1;
    characters = context->exit->death->characters->characters;
    owner = cg_character_pool_get(characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    if (owner->work_69c < 0) return 0;
    if (owner->work_69c != context->exit->death->battle->number) return -1;
    if (cg_battle_exit_complete(number, context->exit, &result) < 0 ||
        (context->leave_party != NULL ? context->leave_party(context->context, number) :
            cg_character_pool_leave_party(characters, number, 0, context->party)) < 0 ||
        context->text(context->context, number, context->message == NULL ? "" : context->message) < 0) return -1;
    return 1;
}

int cg_battle_exit_clear_all(const cg_battle_exit_context *context,
                                 cg_battle_enemy_store *enemies, int maximum_items)
{
    cg_character_pool *characters;
    cg_battle_runtime *battle;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    cg_battle_exit_result result;
    int32_t *state;
    int number;
    int side;
    int slot;
    int status;

    if (context == NULL || context->death == NULL || context->death->battle == NULL ||
        context->death->characters == NULL || context->death->characters->characters == NULL ||
        context->items == NULL || enemies == NULL || maximum_items < 0 || maximum_items > 28) return -1;
    characters = context->death->characters->characters;
    battle = context->death->battle;
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            number = battle->roster.entries[side][slot].character;
            if (number < 0 && battle->exits[side][slot].stage != 0)
                number = battle->exits[side][slot].character;
            owner = cg_character_pool_get(characters, number);
            pet = cg_character_pool_pet_by_number(characters, number);
            enemy = cg_battle_enemy_get(enemies, number);
            if (owner != NULL && owner->state.integers[0] == 1) {
                state = &owner->work_698;
                status = cg_battle_exit_complete(number, context, &result);
            } else if (pet != NULL && pet->pet.fields[0] == 3) {
                state = &pet->work_698;
                status = cg_battle_exit_complete(number, context, &result);
            } else if (enemy != NULL && enemy->state.integers[0] == 2) {
                state = &enemy->actor.state;
                status = cg_battle_enemy_leave(number, battle, enemies, context->items, maximum_items);
            } else {
                if (owner != NULL || pet != NULL || enemy != NULL) return -1;
                continue;
            }
            if (status < 0) return -1;
            *state = 0;
        }
    }
    return 1;
}

int cg_battle_exit_finished_actors(const cg_battle_exit_context *context,
                                       cg_battle_enemy_store *enemies, int maximum_items,
                                       int (*settle)(void *context, int side, int slot), void *settlement_context)
{
    cg_character_pool *characters;
    cg_battle_runtime *battle;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    cg_battle_exit_result result;
    int32_t *state;
    int number;
    int side;
    int slot;
    int status;

    if (context == NULL || context->death == NULL || context->death->battle == NULL ||
        context->death->characters == NULL || context->death->characters->characters == NULL ||
        context->items == NULL || enemies == NULL || maximum_items < 0 || maximum_items > 28 ||
        settle == NULL) return -1;
    characters = context->death->characters->characters;
    battle = context->death->battle;
    for (side = 0; side < 2; ++side) {
        for (slot = 9; slot >= 0; --slot) {
            uint32_t position_bit = UINT32_C(1) << (side * 10 + slot);

            number = battle->roster.entries[side][slot].character;
            if (number < 0 && battle->exits[side][slot].stage != 0)
                number = battle->exits[side][slot].character;
            owner = cg_character_pool_get(characters, number);
            pet = cg_character_pool_pet_by_number(characters, number);
            enemy = cg_battle_enemy_get(enemies, number);
            if (owner != NULL && owner->state.integers[0] == 1) state = &owner->work_698;
            else if (pet != NULL && pet->pet.fields[0] == 3) state = &pet->work_698;
            else if (enemy != NULL && enemy->state.integers[0] == 2) state = &enemy->actor.state;
            else {
                if (owner != NULL || pet != NULL || enemy != NULL) return -1;
                continue;
            }
            if ((battle->settled_positions & position_bit) == 0) {
                if (battle->exits[side][slot].stage == 0 && settle(settlement_context, side, slot) != 1) return -1;
                battle->settled_positions |= position_bit;
            }
            if (enemy != NULL && enemy->state.integers[0] == 2)
                status = cg_battle_enemy_leave(number, battle, enemies, context->items, maximum_items);
            else status = cg_battle_exit_complete(number, context, &result);
            if (status < 0) return -1;
            *state = 6;
        }
    }
    return 1;
}

int cg_battle_exit_finished_watchers(const cg_battle_exit_context *context,
                                         cg_battle_runtime *battles, size_t count,
                                         cg_battle_enemy_store *enemies, int maximum_items, int pooled)
{
    cg_battle_exit_context exit;
    cg_battle_death_context death;
    cg_battle_exit_result result;
    cg_battle_runtime *battle;
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_enemy *enemy;
    int32_t *state;
    size_t visited = 0;
    int next;
    int previous;
    int number;
    int slot;
    int status;

    if (context == NULL || context->death == NULL || context->death->battle == NULL ||
        context->death->characters == NULL || context->death->characters->characters == NULL ||
        context->items == NULL || battles == NULL || enemies == NULL ||
        maximum_items < 0 || maximum_items > 28) return -1;
    battle = context->death->battle;
    if (battle->number < 0 || (size_t)battle->number >= count || battle != &battles[battle->number]) return -1;
    characters = context->death->characters->characters;
    exit = *context;
    death = *context->death;
    exit.death = &death;
    if (battle->type == 3) return 1;
    previous = battle->number;
    next = battle->watcher;
    while (next >= 0) {
        if ((size_t)next >= count || ++visited > count ||
            !battles[next].active || battles[next].number != next || battles[next].type != 3 ||
            battles[next].watcher_previous != previous) return -1;
        previous = next;
        next = battles[next].watcher;
    }
    visited = 0;
    next = battle->watcher;
    while (next >= 0) {
        if ((size_t)next >= count || &battles[next] == battle || ++visited > count) return -1;
        death.battle = &battles[next];
        for (slot = 9; slot >= 0; --slot) {
            number = death.battle->roster.entries[0][slot].character;
            if (number < 0 && death.battle->exits[0][slot].stage != 0)
                number = death.battle->exits[0][slot].character;
            owner = cg_character_pool_get(characters, number);
            pet = cg_character_pool_pet_by_number(characters, number);
            enemy = cg_battle_enemy_get(enemies, number);
            if (owner != NULL && owner->state.integers[0] == 1) state = &owner->work_698;
            else if (pet != NULL && pet->pet.fields[0] == 3) state = &pet->work_698;
            else if (enemy != NULL && enemy->state.integers[0] == 2) state = &enemy->actor.state;
            else {
                if (owner != NULL || pet != NULL || enemy != NULL) return -1;
                continue;
            }
            if (enemy != NULL && enemy->state.integers[0] == 2)
                status = cg_battle_enemy_leave(number, death.battle, enemies, context->items, maximum_items);
            else status = cg_battle_exit_complete(number, &exit, &result);
            if (status < 0) return -1;
            *state = 6;
        }
        next = death.battle->watcher;
    }
    visited = 0;
    while (battle->watcher >= 0 && (size_t)battle->watcher < count) {
        next = battle->watcher;
        if (&battles[next] == battle || ++visited > count ||
            cg_battle_runtime_release(next, battles, count, context->items, pooled) != 1) return -1;
    }
    return 1;
}

int cg_battle_exit_finished(const cg_battle_exit_context *context,
                                cg_battle_runtime *battles, size_t count,
                                cg_battle_enemy_store *enemies, int maximum_items, int pooled,
                                int (*settle)(void *context, int side, int slot), void *settlement_context)
{
    cg_battle_runtime *battle;
    int number;

    if (context == NULL || context->death == NULL || context->death->battle == NULL || battles == NULL ||
        settle == NULL) return -1;
    battle = context->death->battle;
    number = battle->number;
    if (number < 0 || (size_t)number >= count || battle != &battles[number] || !battle->active) return -1;
    if (cg_battle_exit_finished_actors(context, enemies, maximum_items, settle, settlement_context) != 1 ||
        cg_battle_exit_finished_watchers(context, battles, count, enemies, maximum_items, pooled) < 0)
        return -1;
    return cg_battle_runtime_release(number, battles, count, context->items, pooled);
}

static int encounter_failure_ready(const cg_battle_encounter_presentation_context *presentation,
                                       const cg_battle_encounter_failure_context *context)
{
    const cg_battle_runtime *battle;

    if (presentation == NULL || presentation->battle == NULL || context == NULL || context->exit == NULL ||
        context->exit->death == NULL || context->exit->death->characters == NULL ||
        presentation->characters == NULL || context->exit->items == NULL || context->enemies == NULL ||
        context->maximum_items < 0 || context->maximum_items > 28 ||
        context->battles == NULL || context->notify == NULL) return 0;
    battle = presentation->battle;
    return battle->number >= 0 && (size_t)battle->number < context->battle_count &&
        battle == &context->battles[battle->number] && context->exit->death->battle == battle &&
        context->exit->death->characters->characters == presentation->characters;
}

int cg_battle_exit_encounter_failed(const cg_battle_encounter_presentation_context *presentation,
                                       const cg_battle_encounter_failure_context *context)
{
    cg_battle_runtime *battle;
    int character;

    if (!encounter_failure_ready(presentation, context)) return -1;
    battle = presentation->battle;
    character = battle->initiator;
    if (cg_battle_exit_clear_all(context->exit, context->enemies, context->maximum_items) != 1 ||
        cg_battle_runtime_release(battle->number, context->battles, context->battle_count,
                                 context->exit->items, context->pooled_items) != 1) return -1;
    context->notify(context->context, character, 0, presentation->resource);
    return 1;
}

int cg_battle_duel_enter(int opponent, const cg_battle_party_entry_context *party,
                             const cg_battle_encounter_success_context *success,
                             const cg_battle_encounter_failure_context *failure)
{
    cg_battle_encounter_presentation_context presentation;
    cg_battle_runtime *battle;
    cg_character_runtime *owner;
    int status;

    if (party == NULL || party->entry == NULL || party->entry->characters == NULL ||
        success == NULL || !encounter_failure_ready(success->presentation, failure)) return -1;
    presentation = *success->presentation;
    battle = presentation.battle;
    if (!battle->active || battle->type != 2 || battle != party->entry->battle ||
        presentation.characters != party->entry->characters->characters) return -1;
    owner = cg_character_pool_get(presentation.characters, battle->initiator);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    status = cg_battle_entry_duel_parties(owner->number, opponent, party);
    if (status == 0) {
        if (cg_battle_entry_duel_success(opponent, success) == 1) return 0;
        presentation.resource = success->presentation->resource;
        status = -1;
    } else if (status > 0 && !cg_map_battle_resource_select(presentation.maps, (unsigned)owner->state.integers[3],
        owner->state.integers[4], 2, owner->trial, presentation.policy, presentation.random,
        presentation.random_context, &presentation.resource)) status = -1;
    return cg_battle_exit_encounter_failed(&presentation, failure) == 1 ? status : -1;
}

static int cancel_reservation(cg_battle_runtime *battle, int *battle_number)
{
    battle->active = 0;
    battle->phase = 0;
    *battle_number = -1;
    return -1;
}

static int encounter_create(int number, int kind, const cg_battle_configured_encounter *request,
                                const cg_battle_list_encounter *list,
                                const cg_battle_normal_encounter_context *context,
                                cg_battle_runtime *reservation, int *battle_number)
{
    cg_battle_encounter_presentation_context *presentation;
    const cg_battle_entry_context *entry;
    const cg_character_pet_source_context *source;
    const cg_encounter_record *record;
    const cg_map_file *map;
    cg_character_runtime *owner;
    cg_battle_encounter_enemies_context enemies;
    cg_battle_entry_context enemy_entry;
    cg_battle_enemy_generation_access generation_access;
    cg_battle_enemy_generation_context generation;
    cg_battle_encounter_item_context item_access;
    cg_enemy_group_has_item has_item;
    void *item_context;
    cg_enemy_encounter_formation formation = {0};
    cg_battle_encounter_enemies_result generated = {0};
    int positions[10];
    int32_t minimum_level;
    int32_t base_level;
    int32_t initial_level_range;
    double scaled_level;
    size_t special;
    int selected;
    int status;
    int category;
    int i;

    if (kind < 0 || kind > 4 || (kind == 4 && request == NULL) ||
        (kind == 1 && (list == NULL || list->count > 16 || (list->count != 0 && list->encounter_ids == NULL))) ||
        context == NULL || context->party == NULL || context->party->entry == NULL ||
        context->enemies == NULL || context->success == NULL || context->success->presentation == NULL ||
        !encounter_failure_ready(context->success->presentation, context->failure) ||
        context->party->flush == NULL || context->party->recalculate == NULL ||
        context->success->connected == NULL || context->success->notify == NULL ||
        context->success->refresh_image == NULL || context->success->clear_effect == NULL ||
        context->success->entered == NULL ||
        context->enemies->generation == NULL || context->enemies->generation->generation == NULL ||
        context->enemies->generation->generation->source == NULL || context->encounters == NULL ||
        context->groups == NULL) goto before_entry_failed;
    entry = context->party->entry;
    presentation = context->success->presentation;
    source = context->enemies->generation->generation->source;
    if (entry->characters == NULL ||
        entry->battle != presentation->battle || context->enemies->entry != entry ||
        entry->characters->characters != presentation->characters ||
        context->failure->enemies != context->enemies->generation->store ||
        context->failure->exit->items != context->enemies->generation->generation->items ||
        source->random != presentation->random || source->random_context != presentation->random_context)
        goto before_entry_failed;
    enemies = *context->enemies;
    if (context->success->bind_items != NULL && entry->encounter_item_context == NULL &&
        entry->encounter_item_updated == NULL && entry->encounter_item_inactive == NULL &&
        entry->encounter_item_used == NULL) {
        enemy_entry = *entry;
        if (!context->success->bind_items(context->success->context, &enemy_entry)) goto before_entry_failed;
        enemies.entry = &enemy_entry;
    }
    if (!cg_battle_entry_bind_encounter_presentation(&enemies, presentation) ||
        cg_battle_entry_encounter_prepare(number, presentation->maps, entry) != 1) goto before_entry_failed;
    status = cg_battle_entry_party(number, 0, context->party);
    if (status < 0 || cg_battle_entry_encounter_minimum_level(presentation->characters, number, &minimum_level) != 1)
        goto failed;
    owner = cg_character_pool_get(presentation->characters, number);
    if (owner == NULL) goto failed;
    item_access.characters = presentation->characters;
    item_access.character = number;
    item_access.maximum_items = context->failure->maximum_items;
    has_item = context->has_item == NULL ? cg_battle_entry_encounter_has_item : context->has_item;
    item_context = context->has_item == NULL ? &item_access : context->item_context;
    for (i = 0; i < 16; ++i) formation.formation.enemy_indexes[i] = -1;
    for (i = 0; i < 10; ++i) formation.enemy_indexes[i] = positions[i] = -1;
    if (kind == 3) formation.level = -1;
    record = kind == 1 || kind == 4 ? NULL : cg_encounter_file_find_at(context->encounters, presentation->maps,
        (unsigned)owner->state.integers[3], owner->state.integers[4],
        owner->state.integers[5], owner->state.integers[6]);
    if (record != NULL && record->fields[10] != -1) {
        if (cg_enemy_formation_encounter(context->groups, context->encounters,
            (size_t)(record - context->encounters->entries), source->enemies, source->bases,
            has_item, item_context, source->random, source->random_context,
            positions, &formation) != CG_MAP_OK) goto failed;
    }
    if (kind == 1) {
        if (list->count != 0) {
            selected = 0;
            if (list->count != 1) selected = source->random(source->random_context, 0, (int)list->count - 1);
            if (selected < 0 || (size_t)selected >= list->count) goto failed;
            if (cg_encounter_file_find_id(context->encounters, list->encounter_ids[selected], &special) &&
                context->encounters->entries[special].fields[10] != -1) {
                if (cg_enemy_formation_encounter(context->groups, context->encounters, special,
                    source->enemies, source->bases, has_item, item_context,
                    source->random, source->random_context, positions, &formation) != CG_MAP_OK) goto failed;
            }
            if (list->scale_to_map == 1 || list->map_group == 1) {
                map = cg_map_registry_find(presentation->maps, list->map_group, list->floor);
                formation.level = -1;
                formation.level_range = 1;
                if (map != NULL) {
                    scaled_level = (double)map->encounter_level * 1.2;
                    formation.level = scaled_level >= -2147483648.0 && scaled_level < 2147483648.0 ?
                                          (int32_t)scaled_level : INT32_MIN;
                    formation.level_range = (int32_t)((double)formation.level * 0.1);
                    if (formation.level_range < 1) formation.level_range = 1;
                }
            }
        }
        entry->battle->side_markers[0] = list->side_marker;
    }
    if (kind == 4 && (request->selector == 1 || request->selector == 3 || request->selector == 4)) {
        if (request->selector == 4)
            selected = cg_encounter_file_find_id(context->encounters, request->encounter_id, &special);
        else selected = cg_enemy_formation_special_encounter(request->selector == 1, context->encounters,
            source->random, source->random_context, &special);
        if (selected < 0) goto failed;
        if (selected == 1 && context->encounters->entries[special].fields[10] != -1) {
            if (cg_enemy_formation_encounter(context->groups, context->encounters, special,
                source->enemies, source->bases, has_item, item_context,
                source->random, source->random_context, positions, &formation) != CG_MAP_OK) goto failed;
        }
        formation.level = request->level;
        formation.level_range = request->level_range;
    }
    initial_level_range = formation.level_range;
    if (kind == 3 || (kind == 2 && formation.formation.available)) {
        base_level = formation.level;
        if (kind == 3 && record != NULL && record->fields[10] != -1) {
            scaled_level = (double)base_level * 1.2;
            base_level = scaled_level >= -2147483648.0 && scaled_level < 2147483648.0 ?
                            (int32_t)scaled_level : INT32_MIN;
        }
        selected = cg_enemy_formation_special_encounter(kind == 3, context->encounters,
            source->random, source->random_context, &special);
        if (selected < 0) goto failed;
        if (selected == 1 && context->encounters->entries[special].fields[10] != -1) {
            if (cg_enemy_formation_encounter(context->groups, context->encounters, special,
                source->enemies, source->bases, has_item, item_context,
                source->random, source->random_context, positions, &formation) != CG_MAP_OK) goto failed;
        } else {
            formation.formation.count = 0;
            formation.formation.available = 0;
            formation.next_encounter = 0;
            formation.level_range = 0;
            for (i = 0; i < 10; ++i) formation.enemy_indexes[i] = -1;
        }
        formation.level = base_level;
    }
    if (!formation.formation.available) status = 8;
    category = cg_battle_entry_encounter_formation(kind, &formation, source->enemies, entry->battle);
    if (kind != 1) entry->battle->enemy_level = 0;
    formation.level_range = initial_level_range;
    if (category < 0 || cg_battle_entry_encounter_presentation(category, presentation) != 1) goto failed;
    if (status == 0) {
        generation_access = *enemies.generation;
        generation = *generation_access.generation;
        generation.current_time = (uint32_t)entry->battle->created_time;
        generation_access.generation = &generation;
        enemies.generation = &generation_access;
        status = cg_battle_entry_encounter_spawn(&formation, positions, &enemies, &generated);
        if (status < 0) goto failed;
        status = cg_battle_entry_encounter_result(kind, context->avoidance_option, status, minimum_level,
                                                 &generated, presentation);
        if (status < 0) goto failed;
    } else {
        if (cg_battle_entry_encounter_presentation_finish(presentation) != 1) goto failed;
        status = 8;
    }
    if (status == 0) {
        if (cg_battle_entry_encounter_success(context->success) == 1) return 0;
        goto failed;
    }
    return cg_battle_exit_encounter_failed(presentation, context->failure) == 1 ? status : -1;

failed:
    cg_battle_exit_encounter_failed(presentation, context->failure);
    return -1;

before_entry_failed:
    return reservation == NULL ? -1 : cancel_reservation(reservation, battle_number);
}

int cg_battle_encounter_normal(int number, const cg_battle_normal_encounter_context *context)
{
    return encounter_create(number, 0, NULL, NULL, context, NULL, NULL);
}

int cg_battle_encounter_special(int number, int kind, const cg_battle_normal_encounter_context *context)
{
    if (kind != 2 && kind != 3) return -1;
    return encounter_create(number, kind, NULL, NULL, context, NULL, NULL);
}

int cg_battle_encounter_configured(int number, const cg_battle_configured_encounter *request,
                                       const cg_battle_normal_encounter_context *context)
{
    return encounter_create(number, 4, request, NULL, context, NULL, NULL);
}

int cg_battle_encounter_list(int number, const cg_battle_list_encounter *request,
                                 const cg_battle_normal_encounter_context *context)
{
    return encounter_create(number, 1, NULL, request, context, NULL, NULL);
}

int cg_battle_encounter_create(int number, const cg_battle_encounter_request *request,
                                   const cg_battle_encounter_create_context *context, int *battle_number)
{
    const cg_battle_normal_encounter_context *encounter;
    int status;
    int reserved;

    if (request == NULL || request->kind < 0 || request->kind > 4 ||
        (request->kind == 1 && (request->list == NULL || request->list->count > 16 ||
            (request->list->count != 0 && request->list->encounter_ids == NULL))) ||
        (request->kind == 4 && request->configured == NULL) || context == NULL || context->start == NULL ||
        context->battles == NULL || context->count == 0 || context->count > INT32_MAX || context->cursor == NULL ||
        context->encounters == NULL || battle_number == NULL) return -1;
    *battle_number = -1;
    status = cg_battle_entry_encounter_start(number, context->start);
    if (status != 0) return status;
    reserved = cg_battle_runtime_reserve(context->battles, context->count, context->cursor,
        context->pooled, context->current_time, context->current_microseconds);
    if (reserved < 0) return 1;
    *battle_number = reserved;
    encounter = &context->encounters[reserved];
    if (encounter->party == NULL || encounter->party->entry == NULL ||
        encounter->party->entry->battle != &context->battles[reserved] ||
        encounter->party->entry->characters == NULL ||
        encounter->party->entry->characters->characters != context->start->characters ||
        encounter->failure == NULL || encounter->failure->battles != context->battles ||
        encounter->failure->battle_count != context->count || encounter->failure->pooled_items != context->pooled)
        return cancel_reservation(&context->battles[reserved], battle_number);
    context->battles[reserved].completion = request->completion;
    context->battles[reserved].completion_context = request->completion_context;
    if (request->event_win_destination != NULL) {
        memcpy(context->battles[reserved].event_win_destination, request->event_win_destination,
               sizeof(context->battles[reserved].event_win_destination));
    }
    status = encounter_create(number, request->kind, request->configured, request->list, encounter,
        &context->battles[reserved], battle_number);
    if (!context->battles[reserved].active) *battle_number = -1;
    return status;
}

int cg_battle_duel_create(int number, int opponent, const cg_battle_duel_create_context *context,
                              int *battle_number)
{
    const cg_battle_encounter_create_context *creation;
    const cg_battle_normal_encounter_context *encounter;
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_character_runtime *target;
    uint32_t resource;
    int reserved;
    int status;

    if (context == NULL || context->creation == NULL || context->maps == NULL || context->tiles == NULL ||
        context->floors == NULL || context->refresh_watchers == NULL || battle_number == NULL) return -1;
    creation = context->creation;
    if (creation->battles == NULL || creation->count == 0 || creation->count > INT32_MAX ||
        creation->cursor == NULL || creation->encounters == NULL || creation->start == NULL ||
        creation->start->characters == NULL || creation->start->busy == NULL) return -1;
    *battle_number = -1;
    characters = creation->start->characters;
    owner = cg_character_pool_get(characters, number);
    target = cg_character_pool_get(characters, opponent);
    if (owner == NULL || target == NULL || owner->state.integers[0] != 1 ||
        target->state.integers[0] != 1) return -1;
    if (owner->work_698 != 0 || target->work_698 != 0) {
        status = creation->start->busy(creation->start->context, number);
        reserved = creation->start->busy(creation->start->context, opponent);
        return status == 1 && reserved == 1 ? 9 : -1;
    }
    if (!cg_map_duel_scene_select(context->maps, context->tiles, (unsigned)owner->state.integers[3],
        owner->state.integers[4], owner->state.integers[5], owner->state.integers[6],
        context->random, context->random_context, &resource)) return -1;
    status = cg_battle_entry_duel_check(characters, number, opponent);
    if (status != 0) return status;
    reserved = cg_battle_runtime_reserve(creation->battles, creation->count, creation->cursor,
        creation->pooled, creation->current_time, creation->current_microseconds);
    if (reserved < 0) return 1;
    *battle_number = reserved;
    encounter = &creation->encounters[reserved];
    if (encounter->party == NULL || encounter->party->entry == NULL ||
        encounter->party->entry->battle != &creation->battles[reserved] ||
        encounter->party->entry->characters == NULL ||
        encounter->party->entry->characters->characters != characters || encounter->success == NULL ||
        !encounter_failure_ready(encounter->success->presentation, encounter->failure) ||
        encounter->success->presentation->battle != &creation->battles[reserved] ||
        encounter->success->presentation->characters != characters ||
        encounter->failure->battles != creation->battles ||
        encounter->failure->battle_count != creation->count ||
        encounter->failure->pooled_items != creation->pooled)
        return cancel_reservation(&creation->battles[reserved], battle_number);
    status = cg_battle_entry_duel_prepare(number, opponent, resource, context->maps, context->floors,
        encounter->party->entry);
    if (status != 0) {
        cancel_reservation(&creation->battles[reserved], battle_number);
        return status;
    }
    status = cg_battle_duel_enter(opponent, encounter->party, encounter->success, encounter->failure);
    if (status != 0) {
        if (!creation->battles[reserved].active) *battle_number = -1;
        return status;
    }
    status = cg_battle_equipment_floor_exempt(owner->state.integers[4], context->floors);
    if (status < 0) return -1;
    if (status == 1 && context->refresh_watchers(context->context) != 1) return -1;
    return 0;
}

int cg_battle_watch_create(int number, int target_state, int observed,
                               const cg_battle_watch_create_context *context, int *battle_number)
{
    const cg_battle_encounter_create_context *creation;
    const cg_battle_normal_encounter_context *encounter;
    cg_battle_encounter_presentation_context *presentation;
    cg_character_runtime *owner;
    int reserved;
    int status;

    if (context == NULL || context->creation == NULL || context->failed == NULL || context->ready == NULL ||
        battle_number == NULL) return -1;
    creation = context->creation;
    if (creation->battles == NULL || creation->count == 0 || creation->count > INT32_MAX ||
        creation->cursor == NULL || creation->encounters == NULL || creation->start == NULL ||
        creation->start->characters == NULL) return -1;
    *battle_number = -1;
    owner = cg_character_pool_get(creation->start->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return 6;
    if (target_state == 0 || target_state == 6 || observed == -1) status = 1;
    else if (observed < 0 || (size_t)observed >= creation->count) return -1;
    else if (owner->work_698 != 0) {
        if (creation->start->busy == NULL || creation->start->busy(creation->start->context, number) != 1) return -1;
        status = 9;
    } else {
        reserved = cg_battle_runtime_reserve(creation->battles, creation->count, creation->cursor,
            creation->pooled, creation->current_time, creation->current_microseconds);
        if (reserved < 0) status = 1;
        else {
            *battle_number = reserved;
            encounter = &creation->encounters[reserved];
            if (encounter->party == NULL || encounter->party->entry == NULL ||
                encounter->party->entry->battle != &creation->battles[reserved] ||
                encounter->party->entry->characters == NULL ||
                encounter->party->entry->characters->characters != creation->start->characters || encounter->success == NULL ||
                encounter->success->presentation == NULL || encounter->failure == NULL ||
                encounter->failure->battles != creation->battles || encounter->failure->battle_count != creation->count ||
                encounter->failure->pooled_items != creation->pooled)
                return cancel_reservation(&creation->battles[reserved], battle_number);
            presentation = encounter->success->presentation;
            if (!encounter_failure_ready(presentation, encounter->failure) ||
                presentation->battle != &creation->battles[reserved] ||
                presentation->characters != creation->start->characters)
                return cancel_reservation(&creation->battles[reserved], battle_number);
            if (cg_battle_runtime_watch_link(creation->battles, creation->count, reserved, observed, number) != 1)
                return cancel_reservation(&creation->battles[reserved], battle_number);
            presentation->resource = creation->battles[reserved].resource;
            status = cg_battle_entry_watch_party(number, encounter->party);
            if (status == 0) {
                if (cg_battle_entry_watch_success(encounter->success) == 1 &&
                    context->ready(context->context, number, observed) == 1) return 0;
                status = -1;
            }
            if (cg_battle_exit_encounter_failed(presentation, encounter->failure) != 1) return -1;
            *battle_number = -1;
            if (status < 0) return -1;
        }
    }
    return context->failed(context->context, number) == 1 ? status : -1;
}

int cg_battle_exit_battle_pet(int number, const cg_battle_exit_context *context, cg_battle_exit_result *result)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    int slot;

    if (context == NULL || context->death == NULL || context->death->characters == NULL || result == NULL) return -1;
    memset(result, 0, sizeof(*result));
    result->character = -1;
    owner = cg_character_pool_get(context->death->characters->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    slot = owner->state.integers[64];
    if (slot == -1 || slot == owner->work_7d8) return 0;
    pet = cg_character_pool_pet(context->death->characters->characters, number, 0, slot);
    if (pet == NULL) return 0;
    return cg_battle_exit_complete(pet->number, context, result);
}

int cg_battle_pet_recall(int position, int selection, const cg_battle_exit_context *context,
                            cg_battle_output *output, cg_battle_pet_recall_result *result)
{
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_character_pet_slot *source_pet;
    int number;
    int owner_position;
    int slot;
    int status;

    if (context == NULL || context->death == NULL || context->death->battle == NULL ||
        context->death->characters == NULL || context->pet_changed == NULL || output == NULL || result == NULL)
        return -1;
    characters = context->death->characters->characters;
    number = cg_battle_roster_character(&context->death->battle->roster, position, context->death->characters);
    owner = cg_character_pool_get(characters, number);
    source_pet = cg_character_pool_pet_by_number(characters, number);
    if (source_pet != NULL && source_pet->pet.fields[0] == 3) {
        owner = cg_character_pool_get(characters, source_pet->owner_number);
        if (owner == NULL || owner->state.integers[0] != 1) return 0;
    } else {
        source_pet = NULL;
        if (owner == NULL || owner->state.integers[0] != 1 || selection != 255) return 0;
    }
    memset(result, 0, sizeof(*result));
    result->owner = owner->number;
    result->slot = -1;
    owner_position = source_pet == NULL ? position :
        cg_battle_roster_position(&context->death->battle->roster, owner->number, context->death->characters);
    status = cg_battle_exit_battle_pet(owner->number, context, &result->exit);
    if (status < 0) return -1;
    slot = owner->state.integers[64];
    pet = source_pet == NULL ? cg_character_pool_pet(characters, owner->number, 0, slot) : source_pet;
    if (pet == NULL) return 0;
    if (cg_battle_output_append(output, "MON|m%X|0|p%X|", (unsigned)owner_position,
                                source_pet == NULL ? (unsigned)slot : UINT32_MAX) < 0) return -1;
    pet->pet.fields[70] = (pet->pet.fields[70] & 0x10) | 1;
    owner->state.integers[64] = -1;
    result->slot = slot;
    result->emitted = 1;
    context->pet_changed(context->context, owner->number, slot, UINT32_C(0x3000000));
    return 1;
}

int cg_battle_pet_random_recall(int *position, const cg_battle_exit_context *context,
                                  cg_battle_output *output, cg_battle_pet_recall_result *result)
{
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_character_view view;
    int number;
    int slot;
    int status;

    if (position == NULL || context == NULL || context->death == NULL || context->death->battle == NULL ||
        context->death->characters == NULL || context->pet_changed == NULL || output == NULL || result == NULL)
        return -1;
    characters = context->death->characters->characters;
    memset(result, 0, sizeof(*result));
    result->owner = result->slot = -1;
    number = cg_battle_roster_character(&context->death->battle->roster, *position, context->death->characters);
    if (cg_battle_character_read(context->death->characters, number, &view) != 1 || (view.flags & 1u) != 0) return 0;
    if (view.kind == 1) {
        owner = cg_character_pool_get(characters, number);
        if (owner == NULL || owner->state.integers[64] == -1) return 0;
        pet = cg_character_pool_pet(characters, number, 0, owner->state.integers[64]);
        if (pet == NULL) return 0;
        *position = cg_battle_roster_position(&context->death->battle->roster, pet->number, context->death->characters);
    } else {
        if (view.kind != 3) return 0;
        pet = cg_character_pool_pet_by_number(characters, number);
        if (pet == NULL) return 0;
    }
    if (pet->work_858 != 0 && cg_character_pool_get(characters, pet->work_85c) != NULL) return 0;
    owner = cg_character_pool_get(characters, pet->owner_number);
    if (owner == NULL || (owner->state.data_flags & 1u) != 0) return 0;
    slot = owner->state.integers[64];
    if (slot != -1 && slot != owner->work_7d8 && !context->death->battle->active) return 0;
    result->owner = owner->number;
    status = cg_battle_exit_battle_pet(owner->number, context, &result->exit);
    if (status < 0) return -1;
    slot = owner->state.integers[64];
    pet = cg_character_pool_pet(characters, owner->number, 0, slot);
    if (pet == NULL) return 0;
    if (cg_battle_output_append(output, "%X|", (unsigned)*position) < 0) return -1;
    pet->pet.fields[70] = (pet->pet.fields[70] & 0x10) | 1;
    owner->state.integers[64] = -1;
    result->slot = slot;
    result->emitted = 1;
    context->pet_changed(context->context, owner->number, slot, UINT32_C(0x3000000));
    return 1;
}

int cg_battle_pet_change(int position, int selection, const cg_battle_entry_context *entry,
                            const cg_battle_exit_context *exit, cg_battle_output *output,
                            cg_battle_pet_change_result *result)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_character_pet_slot *previous;
    cg_character_pool *characters;
    char name[33];
    char encoded[65];
    uint32_t flags = 9;
    int number;
    int old_slot;
    int i;
    int status;

    if (entry == NULL || exit == NULL || exit->death == NULL || exit->death->skills == NULL ||
        entry->battle == NULL || entry->characters == NULL ||
        entry->battle != exit->death->battle || entry->characters != exit->death->characters ||
        entry->actors == NULL || entry->actors != exit->death->skills->actors ||
        exit->pet_changed == NULL || output == NULL || result == NULL) return -1;
    characters = entry->characters->characters;
    number = cg_battle_roster_character(&entry->battle->roster, position, entry->characters);
    memset(result, 0, sizeof(*result));
    result->recall.owner = result->recall.slot = result->entry.pet = result->entry.slot = -1;
    owner = cg_character_pool_get(characters, number);
    if (owner == NULL || owner->state.integers[0] != 1 || selection == 255)
        return cg_battle_pet_recall(position, selection, exit, output, &result->recall);
    if (selection < 0 || selection >= 5) return 0;
    pet = cg_character_pool_pet(characters, number, 0, selection);
    if (pet == NULL || (pet->pet.data_flags & 1u) != 0 || pet->pet.fields[9] < 1 || pet->pet.fields[70] != 1)
        return 0;
    old_slot = owner->state.integers[64];
    if (old_slot != -1) {
        status = cg_battle_exit_battle_pet(number, exit, &result->recall.exit);
        if (status < 0) return -1;
        old_slot = owner->state.integers[64];
        previous = cg_character_pool_pet(characters, number, 0, old_slot);
        if (previous == NULL) return 0;
        if (cg_battle_output_append(output, "MON|m%X|0|p%X|", (unsigned)position, (unsigned)old_slot) < 0)
            return -1;
        previous->pet.fields[70] = (previous->pet.fields[70] & 0x10) | 1;
        result->recall.owner = number;
        result->recall.slot = old_slot;
        result->recall.emitted = 1;
        exit->pet_changed(exit->context, number, old_slot, UINT32_C(0x3000078));
    }
    owner->state.integers[64] = selection;
    status = cg_battle_entry_selected_pet(number, owner->work_6a0, entry, exit->recalculate,
                                            exit->context, &result->entry);
    if (status < 0) return -1;
    pet = cg_character_pool_pet(characters, number, 0, selection);
    if (pet == NULL || !pet->status_valid) return -1;
    pet->work_698 = 3;
    pet->pet.fields[70] = (pet->pet.fields[70] & 0x10) | 2;
    exit->pet_changed(exit->context, number, old_slot, UINT32_C(0x3000078));
    memcpy(name, pet->pet.strings[1][0] != '\0' ? pet->pet.strings[1] : pet->pet.strings[0], 32);
    name[32] = '\0';
    if (!cg_battle_output_encode_name(name, encoded)) return -1;
    for (i = 0; i < 4; ++i) {
        if (pet->status.elements[i] != 0) flags |= UINT32_C(1) << (24 + i);
    }
    if (cg_battle_output_append(output, "MON|m%X|1|p%X|", (unsigned)position, (unsigned)selection) < 0 ||
        cg_battle_output_append(output, "%s|%X|%X|%X|%X|%X|%X|%X|", encoded,
            (unsigned)pet->pet.fields[1], (unsigned)pet->pet.fields[8],
            (unsigned)(pet->pet.fields[9] < 0 ? 0 : pet->pet.fields[9]), (unsigned)pet->status.values[0],
            (unsigned)(pet->pet.fields[10] < 0 ? 0 : pet->pet.fields[10]), (unsigned)pet->status.values[1], flags) < 0)
        return -1;
    result->summoned = 1;
    return 1;
}

int cg_battle_exit_companion(const cg_battle_exit_context *context,
                                const cg_battle_exit_result *detached, size_t index)
{
    const cg_battle_death_context *death;
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_actor_state actor;
    cg_battle_entry *entry;
    int side;
    int slot;
    int number;
    int field;

    if (context == NULL || context->death == NULL || detached == NULL || detached->count > 2 ||
        index >= detached->count) return -1;
    death = context->death;
    if (death->battle == NULL || death->characters == NULL || death->skills == NULL || death->skills->actors == NULL ||
        death->characters->characters == NULL ||
        death->characters->characters != death->skills->actors->characters) return -1;
    characters = death->characters->characters;
    owner = cg_character_pool_get(characters, detached->character);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    number = detached->companions[index];
    pet = cg_character_pool_pet_by_number(characters, number);
    if (pet == NULL || pet->owner_number != owner->number) return 0;
    side = detached->sides[index];
    slot = detached->slots[index];
    if (side < 0 || side > 1 || slot < 0 || slot >= 10) return -1;
    entry = &death->battle->roster.entries[side][(slot + 5) % 10];
    if (entry->character != number) return 0;
    if (cg_battle_actor_read(death->skills->actors, number, &actor) != 1) return -1;
    actor.state = 0;
    actor.battle = -1;
    if (cg_battle_actor_write(death->skills->actors, number, &actor) != 1) return -1;
    for (field = 65; field < 72; ++field) entry->fields[field] = 0;
    entry->character = -1;
    if (pet->work_820 == entry) pet->work_820 = NULL;
    pet->pet.data_flags &= ~UINT32_C(1);
    return 1;
}

int cg_battle_exit_skill_updates(int number, const cg_battle_exit_context *context)
{
    cg_character_runtime *owner;
    size_t slot;
    int count = 0;

    if (context == NULL || context->death == NULL || context->death->battle == NULL ||
        context->death->characters == NULL || context->death->characters->characters == NULL) return -1;
    if (context->death->battle->type == 3) return 0;
    owner = cg_character_pool_get(context->death->characters->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    if ((owner->skill_count != 0 && owner->skills == NULL) || owner->skill_count > INT32_MAX) return -1;
    for (slot = 0; slot < owner->skill_count; ++slot) {
        if (owner->skills[slot].id != 0x3f1) continue;
        if (context->skill_updated == NULL) return -1;
        (void)context->skill_updated(context->context, number, (int)slot);
        ++count;
    }
    return count;
}

int cg_battle_exit_pet_updates(int number, const cg_battle_exit_context *context)
{
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    int count = 0;
    int slot;
    int full;

    if (context == NULL || context->death == NULL || context->death->characters == NULL ||
        context->death->characters->characters == NULL || context->pet_recalculate == NULL ||
        context->pet_changed == NULL || context->pet_status == NULL) return -1;
    characters = context->death->characters->characters;
    owner = cg_character_pool_get(characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    for (slot = 0; slot < 5; ++slot) {
        pet = cg_character_pool_pet(characters, number, 0, slot);
        if (pet == NULL) continue;
        if ((pet->pet.data_flags & 1u) != 0 || pet->pet.fields[9] < 1) {
            pet->pet.data_flags &= ~UINT32_C(1);
            pet->pet.fields[9] = 1;
        }
        if (!context->pet_recalculate(context->context, number, slot)) return -1;
        full = owner->work_7d8 == slot && pet->work_7e8 > 0;
        (void)context->pet_changed(context->context, number, slot, full ? UINT32_MAX : UINT32_C(0x30fbcf8));
        if (full) (void)context->pet_status(context->context, number, slot);
        ++count;
    }
    return count;
}

int cg_battle_exit_clear_side(int position, const cg_battle_clear_side_context *context)
{
    const cg_battle_exit_context *exit;
    const cg_battle_death_context *death;
    cg_battle_entry *entry;
    cg_battle_character_view view;
    cg_battle_character_view companion_view;
    cg_battle_actor_state actor;
    cg_battle_exit_result result;
    int side = position > 9;
    int slot;
    int number;
    int current;
    int raw_index;
    int companion;
    uint32_t raw;

    if (context == NULL || context->exit == NULL || context->output == NULL || context->exit->death == NULL)
        return -1;
    exit = context->exit;
    death = exit->death;
    if (death->battle == NULL || death->characters == NULL || death->skills == NULL ||
        death->skills->actors == NULL ||
        death->characters->characters != death->skills->actors->characters) return -1;
    if (cg_battle_output_append_text(context->output, "CLR|") < 0) return -1;
    for (slot = 0; slot < 10; ++slot) {
        entry = &death->battle->roster.entries[side][slot];
        number = entry->character;
        if (cg_battle_character_read(death->characters, number, &view) != 1) continue;
        if (cg_battle_actor_read(death->skills->actors, number, &actor) != 1) return -1;
        if ((actor.flags & 1u) == 0) {
            raw = (uint32_t)entry->fields[0] + (uint32_t)entry->fields[1] * 10u;
            current = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
            if (view.kind == 1) {
                raw = (uint32_t)current + 5u;
                raw_index = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
                if (raw_index >= 0 && raw_index < 11) companion = death->battle->roster.entries[side][raw_index].character;
                else {
                    companion = -1;
                    if (context->raw_character != NULL &&
                        context->raw_character(context->context, side, raw_index, &companion) != 1) return -1;
                }
                if (cg_battle_character_read(death->characters, companion, &companion_view) == 1) {
                    if (cg_battle_output_append(context->output, "%X|", (unsigned)raw_index) < 0 ||
                        cg_battle_exit_complete(companion, exit, &result) < 0) return -1;
                }
            }
            if (cg_battle_output_append(context->output, "%X|", (unsigned)current) < 0 ||
                cg_battle_exit_complete(number, exit, &result) < 0) return -1;
            if (cg_battle_actor_read(death->skills->actors, number, &actor) != 1) return -1;
            actor.state = 6;
            if (cg_battle_actor_write(death->skills->actors, number, &actor) != 1) return -1;
        } else if (cg_battle_exit_complete(number, exit, &result) < 0) return -1;
    }
    return cg_battle_output_append_text(context->output, "FF|") < 0 ? -1 : 1;
}

int cg_battle_exit_notify(int number, const cg_battle_exit_context *context)
{
    cg_character_pool *characters;
    cg_character_runtime *owner;
    int slots[8];
    size_t count = 0;
    int slot;
    uint8_t flags;

    if (context == NULL || context->death == NULL || context->death->battle == NULL ||
        context->death->characters == NULL || context->death->characters->characters == NULL ||
        context->player_primary == NULL || context->player_secondary == NULL ||
        context->equipment_slots == NULL || context->position == NULL ||
        (context->death->battle->type == 2 && context->client_flags == NULL)) return -1;
    characters = context->death->characters->characters;
    owner = cg_character_pool_get(characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    (void)context->player_primary(context->context, number, UINT32_C(0x7ef23fe));
    (void)context->player_secondary(context->context, number, UINT32_C(0x5800));
    for (slot = 0; slot < 8; ++slot) {
        if (cg_character_pool_inventory_item(characters, number, 0, slot) != NULL) slots[count++] = slot;
    }
    if (count != 0) (void)context->equipment_slots(context->context, number, slots, count);
    if (cg_battle_exit_pet_updates(number, context) < 0) return -1;
    if (context->death->battle->type == 2) {
        owner->state.data_flags &= ~UINT32_C(0x10);
        flags = (owner->state.data_flags & UINT32_C(0x8)) != 0 ? 1u : 0u;
        if ((owner->state.data_flags & UINT32_C(0x10)) != 0) flags |= 4u;
        if ((owner->state.data_flags & UINT32_C(0x20)) != 0) flags |= 8u;
        if ((owner->state.data_flags & UINT32_C(0x40)) != 0) flags |= 0x10u;
        (void)context->client_flags(context->context, number, flags);
    }
    (void)context->position(context->context, number, owner->state.integers[5], owner->state.integers[6],
                            owner->state.integers[7]);
    return 1;
}

int cg_battle_exit_duel_resources(int number, const cg_battle_exit_context *context)
{
    cg_character_runtime *owner;

    if (context == NULL || context->death == NULL || context->death->battle == NULL ||
        context->death->characters == NULL || context->death->characters->characters == NULL) return -1;
    if (context->death->battle->type != 2) return 0;
    owner = cg_character_pool_get(context->death->characters->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    if (context->recalculate == NULL || (owner->work_874 != 0 && context->resume_fever == NULL)) return -1;
    owner->work_894 = 0;
    if (!context->recalculate(context->context, number)) return -1;
    owner->work_894 = 1;
    owner->state.integers[9] = owner->work_864;
    owner->state.integers[10] = owner->work_868 < owner->status.values[1] ? owner->work_868 : owner->status.values[1];
    owner->state.integers[38] = owner->work_86c;
    owner->state.integers[257] = owner->work_870;
    if (owner->work_874 != 0 && !context->resume_fever(context->context, number)) return -1;
    if (cg_battle_exit_duel_pets(number, context) < 0) return -1;
    return cg_battle_exit_duel_mount(number, context);
}

int cg_battle_exit_duel_pets(int number, const cg_battle_exit_context *context)
{
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    uint32_t state;
    int slot;
    int count = 0;

    if (context == NULL || context->death == NULL || context->death->battle == NULL ||
        context->death->characters == NULL || context->death->characters->characters == NULL) return -1;
    if (context->death->battle->type != 2) return 0;
    characters = context->death->characters->characters;
    owner = cg_character_pool_get(characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    if (context->pet_recalculate == NULL || context->pet_changed == NULL) return -1;
    owner->state.integers[64] = -1;
    owner->display_pet = -1;
    for (slot = 0; slot < 5; ++slot) {
        pet = cg_character_pool_pet(characters, number, 0, slot);
        if (pet == NULL) continue;
        pet->pet.data_flags &= ~UINT32_C(1);
        pet->pet.fields[70] = owner->work_878[slot];
        state = (uint32_t)pet->pet.fields[70];
        if ((state & 15u) == 2u) owner->state.integers[64] = slot;
        if ((state & 16u) != 0) owner->display_pet = slot;
        pet->work_844 = 0;
        if (!context->pet_recalculate(context->context, number, slot)) return -1;
        if (((uint32_t)pet->pet.fields[70] & 15u) != 0 || pet->work_838 > 0) {
            pet->pet.fields[9] = pet->work_838;
            pet->pet.fields[10] = pet->work_83c;
            pet->pet.fields[38] = pet->work_840;
            (void)context->pet_changed(context->context, number, slot, UINT32_C(0x1000000));
        }
        ++count;
    }
    return count;
}

int cg_battle_exit_duel_mount(int number, const cg_battle_exit_context *context)
{
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    int32_t hp;
    int32_t mp;
    int level;

    if (context == NULL || context->death == NULL || context->death->battle == NULL ||
        context->death->characters == NULL || context->death->characters->characters == NULL) return -1;
    if (context->death->battle->type != 2) return 0;
    characters = context->death->characters->characters;
    owner = cg_character_pool_get(characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    if (owner->work_7d8 == owner->work_88c) {
        owner->work_7dc = owner->work_890;
        return 1;
    }
    if (owner->work_7d8 != -1) {
        pet = cg_character_pool_pet(characters, number, 0, owner->work_7d8);
        if (pet != NULL) {
            if (context->dismount == NULL) return -1;
            hp = pet->pet.fields[9];
            mp = pet->pet.fields[10];
            if (cg_character_pool_dismount(characters, number, context->dismount) != 1) return -1;
            pet->pet.fields[9] = hp;
            pet->pet.fields[10] = mp;
        }
    }
    if (owner->work_88c != -1) {
        if (context->calculation == NULL ||
            !cg_character_pool_riding_level(characters, number, context->calculation, &level)) return -1;
        if (level > 0) {
            if (context->mount == NULL ||
                cg_character_pool_mount(characters, number, owner->work_88c, 0x6784, context->mount) != 1) return -1;
            owner->work_7dc = owner->work_890;
        }
    }
    return 1;
}

static int finish_player(const cg_battle_exit_context *context, const cg_battle_exit_result *result,
                            size_t index, cg_battle_exit_progress *progress)
{
    int number = result->character;

    if (progress->stage == 4) {
        if (result->resources[index].dismount && (context->dismount == NULL ||
            cg_character_pool_dismount(context->death->characters->characters, number, context->dismount) != 1))
            return -1;
        progress->stage = 5;
    }
    if (progress->stage == 5) {
        if (cg_battle_exit_skill_updates(number, context) < 0) return -1;
        progress->stage = 6;
    }
    if (progress->stage == 6) {
        if (context->death->battle->type == 2) {
            if (cg_battle_exit_duel_resources(number, context) != 1) return -1;
        }
        else if (context->recalculate == NULL || !context->recalculate(context->context, number)) return -1;
        progress->stage = 7;
    }
    if (progress->stage == 7) {
        if (cg_battle_exit_companion(context, result, index) < 0) return -1;
        progress->stage = 8;
    }
    return cg_battle_exit_notify(number, context);
}
