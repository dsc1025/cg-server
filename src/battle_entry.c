#include "battle_entry.h"
#include "battle_death.h"
#include "battle_enemy.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

int cg_battle_entry_encounter_start(int number, const cg_battle_encounter_start_context *context)
{
    cg_character_runtime *owner;
    uint32_t flags;

    if (context == NULL || context->characters == NULL || context->recalculate == NULL ||
        context->map_updated == NULL || context->busy == NULL) return -1;
    owner = cg_character_pool_get(context->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return 6;
    flags = (uint32_t)owner->state.integers[77];
    if (owner->work_8a8 > 0 && (flags & UINT32_C(2)) != 0) {
        owner->work_8a8 = 0;
        flags &= ~UINT32_C(2);
        owner->state.integers[77] = flags <= INT32_MAX ? (int32_t)flags : -1 - (int32_t)(UINT32_MAX - flags);
        owner->state.integers[2] = owner->state.integers[262];
        if (context->recalculate(context->context, number) != 1 ||
            context->map_updated(context->context, number) != 1) return -1;
    }
    if (owner->work_698 != 0)
        return context->busy(context->context, number) == 1 ? 9 : -1;
    owner->state.data_flags &= ~UINT32_C(1);
    return 0;
}

int cg_battle_entry_watch(int number, const cg_battle_entry_context *context, int *slot)
{
    cg_character_runtime *owner;
    cg_battle_character_view view;
    cg_battle_entry *entry;
    int i;

    if (context == NULL || context->battle == NULL || context->characters == NULL ||
        context->characters->characters == NULL || slot == NULL) return -1;
    *slot = -1;
    if (cg_battle_character_read(context->characters, number, &view) != 1) return 6;
    if (!context->battle->active) return 2;
    if (view.kind != 1 || context->battle->side_kind[0] != 0) return 5;
    owner = cg_character_pool_get(context->characters->characters, number);
    if (owner == NULL) return 6;
    for (i = 0; i < 5; ++i) {
        entry = &context->battle->roster.entries[0][i];
        if (context->battle->exits[0][i].stage != 0) continue;
        if (cg_battle_character_read(context->characters, entry->character, &view) == 1) continue;
        cg_battle_entry_reset(entry);
        entry->character = number;
        entry->fields[0] = i;
        entry->fields[1] = 0;
        entry->fields[4] = 1;
        owner->work_820 = entry;
        owner->work_6a0 = 0;
        owner->work_6a4 = -1;
        owner->work_6a8 = -1;
        owner->work_6ac = -1;
        owner->work_6b0 = -1;
        owner->work_6b4 = -1;
        owner->work_6b8 = -1;
        owner->work_6bc = 0;
        owner->work_69c = context->battle->number;
        owner->work_698 = 1;
        owner->work_818 = -1;
        owner->work_848 = 1;
        *slot = i;
        return 0;
    }
    return 4;
}

int cg_battle_entry_encounter_prepare(int number, const cg_map_registry *maps,
                                          const cg_battle_entry_context *context)
{
    cg_character_runtime *owner;
    cg_character_runtime *member;
    const cg_map_file *map;
    int slot;

    if (maps == NULL || context == NULL || context->battle == NULL || !context->battle->active ||
        context->characters == NULL || context->characters->characters == NULL) return -1;
    owner = cg_character_pool_get(context->characters->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1 || owner->work_698 != 0) return -1;
    context->battle->magic_flags = 0;
    context->battle->barriers[0].tech = context->battle->barriers[0].duration = 0;
    context->battle->barriers[1].tech = context->battle->barriers[1].duration = 0;
    context->battle->side_kind[0] = 0;
    context->battle->side_kind[1] = 1;
    context->battle->type = 1;
    context->battle->initiator = number;
    context->battle->side_markers[0] = -1;
    map = cg_map_registry_find(maps, (unsigned)owner->state.integers[3], owner->state.integers[4]);
    if (map == NULL) return 1;
    if (!map->extended) {
        if (owner->work_82c == 0) {
            if (owner->trial <= 6) return 1;
        } else {
            for (slot = 0; slot < 5; ++slot) {
                member = cg_character_pool_party_member(context->characters->characters, number, slot);
                if (member != NULL && member->trial <= 6) return 1;
            }
        }
    }
    context->battle->skill_flags |= UINT32_C(0x10);
    return 1;
}

static cg_character_runtime *duel_party_leader(cg_character_pool *characters, cg_character_runtime *owner)
{
    if (owner->work_82c == 1) return owner;
    if (owner->work_82c == 2) return cg_character_pool_get(characters, owner->party_members[0]);
    return NULL;
}

int cg_battle_entry_duel_menu_scan(const cg_battle_duel_menu_context *context, cg_battle_duel_menu *result)
{
    static const int regions[5][6] = {
        {1401, 33, 31, 37, 39, 1366},
        {1401, 25, 19, 31, 25, 1367},
        {1401, 37, 19, 43, 25, 1368},
        {1401, 25, 46, 31, 52, 1369},
        {1401, 37, 46, 43, 52, 1370}
    };
    const cg_map_object *object;
    cg_character_runtime *owner;
    cg_character_runtime *leader;
    cg_character_runtime *previous;
    cg_battle_duel_menu_entry *entry;
    const char *region;
    size_t index;
    int area;
    int x;
    int y;
    int battle;
    int length;
    int members[5];
    int member_count;

    if (context == NULL || context->characters == NULL || context->objects == NULL || result == NULL ||
        context->localized == NULL || (context->battle_count != 0 && context->battles == NULL)) return -1;
    memset(result, 0, sizeof(*result));
    for (index = 0; index < 7; ++index) result->entries[index].leader = -1;
    for (area = 0; area < 5; ++area) {
        for (y = regions[area][2]; y <= regions[area][4]; ++y) {
            for (x = regions[area][1]; x <= regions[area][3]; ++x) {
                object = cg_map_objects_first(context->objects, 0, regions[area][0], x, y);
                while (object != NULL) {
                    owner = object->fields[0] == 1 ?
                        cg_character_pool_get(context->characters, object->fields[1]) : NULL;
                    if (owner != NULL && owner->state.integers[0] == 1) {
                        result->found_player = 1;
                        battle = owner->work_69c;
                        leader = NULL;
                        if (owner->work_698 != 0 && battle >= 0 && (size_t)battle < context->battle_count &&
                            context->battles[battle].type == 2) {
                            member_count = cg_character_pool_party_members(context->characters, owner->number, members);
                            if (member_count < 0) return -1;
                            if (member_count > 0) leader = cg_character_pool_get(context->characters, members[0]);
                        }
                        if (leader != NULL) {
                            for (index = 0; index < result->count; ++index)
                                if (result->entries[index].battle == battle) break;
                            if (index == result->count) {
                                if (index == 7 || memchr(owner->state.name, '\0', sizeof(owner->state.name)) == NULL)
                                    return -1;
                                entry = result->entries + result->count++;
                                entry->battle = battle;
                                entry->side = owner->work_6a0;
                                entry->leader = leader->number;
                                length = snprintf(entry->label, sizeof(entry->label), "%s", owner->state.name);
                                if (length < 0) return -1;
                            } else {
                                entry = result->entries + index;
                                if (!entry->paired && entry->side != owner->work_6a0) {
                                    previous = cg_character_pool_get(context->characters, entry->leader);
                                    if (previous == NULL || memchr(previous->state.name, '\0', sizeof(previous->state.name)) == NULL ||
                                        memchr(leader->state.name, '\0', sizeof(leader->state.name)) == NULL) return -1;
                                    region = context->localized(context->context, regions[area][5]);
                                    length = snprintf(entry->label, 79, "%s: %s VS %s", region == NULL ? "" : region,
                                        leader->state.name, previous->state.name);
                                    if (length < 0) return -1;
                                    entry->paired = 1;
                                }
                            }
                        }
                    }
                    object = object->next == SIZE_MAX ? NULL :
                        cg_map_objects_get(context->objects, (int)object->next);
                }
            }
        }
    }
    return 1;
}

int cg_battle_entry_watch_candidates(int number, const cg_battle_duel_menu_context *context,
                                         cg_battle_duel_menu *result)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    cg_character_runtime *owner;
    cg_character_runtime *target;
    const cg_map_object *object;
    cg_battle_duel_menu_entry *entry;
    unsigned facing;
    uint32_t raw;
    int32_t x;
    int32_t y;

    if (context == NULL || context->characters == NULL || context->objects == NULL || result == NULL) return -1;
    owner = cg_character_pool_get(context->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    memset(result, 0, sizeof(*result));
    facing = (uint32_t)owner->state.integers[7] & 7u;
    raw = (uint32_t)owner->state.integers[5] + (uint32_t)offsets[facing][0];
    x = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
    raw = (uint32_t)owner->state.integers[6] + (uint32_t)offsets[facing][1];
    y = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
    object = cg_map_objects_first(context->objects, (unsigned)owner->state.integers[3],
        owner->state.integers[4], x, y);
    while (object != NULL) {
        target = object->fields[0] == 1 ? cg_character_pool_get(context->characters, object->fields[1]) : NULL;
        if (target != NULL && target->state.integers[0] == 1) {
            result->found_player = 1;
            if (target->work_698 != 0) {
                if (memchr(target->state.name, '\0', sizeof(target->state.name)) == NULL) return -1;
                entry = result->entries + result->count++;
                entry->battle = target->work_69c;
                entry->side = target->work_6a0;
                entry->leader = target->number;
                if (snprintf(entry->label, sizeof(entry->label), "%s", target->state.name) < 0) return -1;
                if (result->count == 7) break;
            }
        }
        object = object->next == SIZE_MAX ? NULL : cg_map_objects_get(context->objects, (int)object->next);
    }
    return 1;
}

int cg_battle_entry_duel_check(cg_character_pool *characters, int number, int opponent)
{
    cg_character_runtime *owner = cg_character_pool_get(characters, number);
    cg_character_runtime *target = cg_character_pool_get(characters, opponent);
    cg_character_runtime *leader;

    if (owner == NULL || target == NULL || owner->state.integers[0] != 1 ||
        target->state.integers[0] != 1) return -1;
    if (owner->work_698 != 0 || target->work_698 != 0) return 9;
    leader = duel_party_leader(characters, owner);
    return leader != NULL && leader == duel_party_leader(characters, target) ? 10 : 0;
}

static int duel_party_trial(cg_character_pool *characters, cg_character_runtime *owner,
                                cg_character_runtime *leader)
{
    cg_character_runtime *member;
    int slot;

    if (leader == NULL) return owner->trial >= 7;
    if (leader->trial < 7) return 0;
    for (slot = 0; slot < 5; ++slot) {
        member = cg_character_pool_party_member(characters, leader->number, slot);
        if (member != NULL && member->trial < 7) return 0;
    }
    return 1;
}

int cg_battle_entry_duel_prepare(int number, int opponent, uint32_t resource,
                                    const cg_map_registry *maps,
                                    const cg_battle_equipment_floor_context *floors,
                                    const cg_battle_entry_context *context)
{
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_character_runtime *target;
    cg_character_runtime *leaders[2];
    cg_battle_runtime *battle;
    const cg_map_file *map;
    int exempt;

    if (maps == NULL || floors == NULL || context == NULL || context->battle == NULL ||
        !context->battle->active || context->characters == NULL ||
        context->characters->characters == NULL) return -1;
    characters = context->characters->characters;
    owner = cg_character_pool_get(characters, number);
    target = cg_character_pool_get(characters, opponent);
    if (owner == NULL || target == NULL || owner->state.integers[0] != 1 ||
        target->state.integers[0] != 1) return -1;
    if (owner->work_698 != 0 || target->work_698 != 0) return 9;
    leaders[0] = duel_party_leader(characters, owner);
    leaders[1] = duel_party_leader(characters, target);
    if (leaders[0] != NULL && leaders[0] == leaders[1]) return 10;
    battle = context->battle;
    battle->type = 2;
    battle->accounting_mode = 1;
    battle->phase = 1;
    battle->side_kind[0] = 0;
    battle->side_kind[1] = 0;
    battle->initiator = number;
    battle->completion_context = target;
    battle->resource = resource;
    battle->magic_flags = 0;
    map = cg_map_registry_find(maps, (unsigned)owner->state.integers[3], owner->state.integers[4]);
    if (map == NULL) return 0;
    if (!map->extended) {
        exempt = cg_battle_equipment_floor_exempt(owner->state.integers[4], floors);
        if (exempt < 0) return -1;
        if (exempt != 0 || !duel_party_trial(characters, owner, leaders[0]) ||
            !duel_party_trial(characters, target, leaders[1])) return 0;
    }
    battle->skill_flags |= UINT32_C(0x10);
    return 0;
}

int cg_battle_entry_encounter_minimum_level(cg_character_pool *characters, int number, int32_t *level)
{
    cg_character_runtime *owner = cg_character_pool_get(characters, number);
    cg_character_runtime *member;
    int32_t minimum;
    int slot;

    if (owner == NULL || owner->state.integers[0] != 1 || level == NULL) return -1;
    minimum = owner->state.integers[8];
    if (owner->work_82c == 1) {
        for (slot = 1; slot < 5; ++slot) {
            member = cg_character_pool_get(characters, owner->party_members[slot]);
            if (member != NULL && member->state.integers[8] < minimum)
                minimum = member->state.integers[8];
        }
    }
    *level = minimum;
    return 1;
}

int cg_battle_entry_encounter_avoidance(cg_character_pool *characters, int number, int encounter_type,
                                           int option, int32_t maximum_enemy_level, int32_t minimum_level,
                                           cg_map_resource_random random, void *random_context)
{
    cg_character_runtime *owner = cg_character_pool_get(characters, number);
    int32_t minimum = minimum_level;
    int32_t limit;
    uint32_t raw;
    volatile double scaled;
    int draw;
    int value;

    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    if (encounter_type != 0 || owner->area.override_8a4 <= 0) return 0;
    if (option != 0 && option != 2) {
        raw = (uint32_t)minimum - 5u;
        minimum = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
        if (minimum < 1) minimum = 1;
        raw = (uint32_t)minimum + 1u;
        limit = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
        limit = limit / 2 - (limit < 0 && limit % 2 != 0);
        if (limit < maximum_enemy_level) return 0;
    }
    if (random == NULL) return -1;
    draw = random(random_context, 1, 100);
    if (draw < 1 || draw > 100) return -1;
    value = draw;
    if (option == 2) {
        scaled = (double)draw * (double)maximum_enemy_level;
        scaled = scaled / (double)minimum;
        value = 100;
        if (scaled < 100.0)
            value = scaled >= -2147483648.0 ? (int32_t)scaled : INT32_MIN;
    }
    return value <= owner->area.override_89c;
}

static int consume_encounter_item(cg_character_runtime *owner, const cg_battle_entry_context *context)
{
    cg_character_pool *characters = context->characters->characters;
    cg_item_pool *items = cg_character_pool_items(characters);
    cg_character_inventory_entry *item;
    cg_character_inventory_entry detached;
    size_t slot;

    for (slot = 8; slot < owner->inventory_count; ++slot) {
        item = cg_character_pool_inventory_item(characters, owner->number, 0, (int)slot);
        if (item == NULL || item->item.fields[45] != 14) continue;
        if (item->item.fields[63] == 0) {
            if (context->encounter_item_inactive != NULL)
                context->encounter_item_inactive(context->encounter_item_context, owner->number);
            continue;
        }
        if (item->item.fields[65] <= 1) {
            if (cg_character_pool_detach_inventory(characters, owner->number, (int)slot, &detached) != 1)
                return -1;
            if (items != NULL && cg_item_pool_owner(items, detached.number) == -1 &&
                !cg_character_pool_release_item(characters, detached.number)) return -1;
        } else {
            --item->item.fields[65];
        }
        if (context->encounter_item_updated != NULL)
            context->encounter_item_updated(context->encounter_item_context, owner->number, (int)slot);
        return 1;
    }
    return 0;
}

static int encounter_items(int enemy, const cg_battle_entry_context *context)
{
    cg_character_pool *characters = context->characters->characters;
    cg_character_runtime *initiator = cg_character_pool_get(characters, context->battle->initiator);
    cg_character_runtime *member;
    int party;
    int used = 0;
    int status;
    int slot;

    if (initiator == NULL || initiator->state.integers[0] != 1) return 0;
    party = initiator->work_82c == 1;
    if (!party && initiator->work_82c != 0) return 0;
    for (slot = 0; slot < (party ? 5 : 1); ++slot) {
        member = party ? cg_character_pool_get(characters, initiator->party_members[slot]) : initiator;
        if (member == NULL || member->state.integers[0] != 1) continue;
        status = consume_encounter_item(member, context);
        if (status < 0) return -1;
        used += status;
    }
    if (used != 0 && context->encounter_item_used != NULL)
        context->encounter_item_used(context->encounter_item_context, initiator->number, enemy, party);
    return 0;
}

int cg_battle_entry_begin(int number, int side, int preferred_slot,
                            const cg_battle_entry_context *context, int *slot)
{
    cg_battle_character_view view;
    cg_battle_guild_context guild = {0};
    cg_character_runtime *owner;
    int status;
    int pending_side;
    int pending_slot;

    if (context == NULL || context->battle == NULL || context->characters == NULL || context->actors == NULL ||
        context->characters->characters != context->actors->characters || slot == NULL ||
        side < 0 || side > 1 || !context->battle->active ||
        cg_battle_character_read(context->characters, number, &view) != 1) return 6;
    for (pending_side = 0; pending_side < 2; ++pending_side) {
        for (pending_slot = 0; pending_slot < 10; ++pending_slot) {
            if (context->battle->exits[pending_side][pending_slot].stage != 0) return -1;
        }
    }
    if (context->battle->type == 2 && view.kind == 1 &&
        (context->duel == NULL || context->duel->battle_type != 2)) return 6;
    if (view.kind == 1 && (context->battle->skill_flags & UINT32_C(0x10)) != 0 && context->guild == NULL)
        return 6;
    if (context->guild != NULL && (context->guild->battle != context->battle ||
                                    context->guild->characters != context->characters)) return 6;
    if (view.kind == 1) {
        owner = cg_character_pool_get(context->actors->characters, number);
        if (owner == NULL) return -1;
        if (owner->work_7f4 != 0) {
            owner->work_7f4 = 0;
            owner->work_7f8 = 0;
        }
    }
    if (view.kind == 2 && view.level == 1 && encounter_items(number, context) < 0) return -1;
    if (view.kind == 1 || view.kind == 3)
        cg_battle_equipment_snapshot_durability(context->characters->characters, number, view.kind == 1 ? 8 : 5);
    status = cg_battle_roster_insert(&context->battle->roster, side, context->battle->side_kind[side],
                                    number, preferred_slot, context->characters, slot);
    if (status != 0) return status;
    if (view.kind == 1) {
        owner = cg_character_pool_get(context->actors->characters, number);
        if (owner == NULL) return -1;
        owner->work_820 = &context->battle->roster.entries[side][*slot];
    } else if (view.kind == 3) {
        cg_character_pet_slot *pet = cg_character_pool_pet_by_number(context->actors->characters, number);

        if (pet == NULL) return -1;
        pet->work_820 = &context->battle->roster.entries[side][*slot];
    } else if (view.kind == 2 && context->characters->other == cg_battle_enemy_character_read) {
        cg_battle_enemy *enemy = cg_battle_enemy_get(context->characters->context, number);

        if (enemy == NULL) return -1;
        enemy->work_820 = &context->battle->roster.entries[side][*slot];
        enemy->other_flags &= ~UINT32_C(0x100);
        enemy->state.data_flags &= ~UINT32_C(1);
    }
    if (context->battle->type == 2 && view.kind == 1 &&
        cg_battle_actor_duel_backup(context->actors->characters, number, context->duel) != 1) return -1;
    if (cg_battle_actor_enter(context->actors, number, context->battle->number, side) != 1) return -1;
    if (view.kind == 1) {
        owner = cg_character_pool_get(context->actors->characters, number);
        if (owner == NULL) return -1;
        owner->work_848 = 0;
        if (context->guild != NULL) guild = *context->guild;
        else {
            guild.battle = context->battle;
            guild.characters = context->characters;
        }
        if (cg_battle_guild_enter(number, side, *slot, &guild) != 1 ||
            cg_battle_entry_player_cleanup(number, context) != 1) return -1;
    }
    return 0;
}

int cg_battle_entry_player_cleanup(int number, const cg_battle_entry_context *context)
{
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    int slot;

    if (context == NULL || context->characters == NULL || context->characters->characters == NULL) return -1;
    characters = context->characters->characters;
    owner = cg_character_pool_get(characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    owner->work_5390 = -1;
    owner->work_5398 = 0;
    owner->work_7e8 = 0;
    for (slot = 0; slot < 5; ++slot) {
        pet = cg_character_pool_pet(characters, number, 0, slot);
        if (pet != NULL) pet->work_7e8 = 0;
    }
    return 1;
}

int cg_battle_entry_selected_pet(int number, int side, const cg_battle_entry_context *context,
                                int (*recalculate)(void *context, int character), void *recalculate_context,
                                cg_battle_pet_entry_result *result)
{
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_entry *entry;
    uint32_t position;
    int owner_position;

    if (context == NULL || context->battle == NULL || context->characters == NULL || result == NULL ||
        side < 0 || side > 1) return -1;
    result->pet = result->slot = -1;
    result->placement = 6;
    result->mounted = 0;
    owner = cg_character_pool_get(context->characters->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    if (owner->state.integers[64] == -1) return 0;
    pet = cg_character_pool_pet(context->characters->characters, number, 0, owner->state.integers[64]);
    if (pet == NULL || (pet->pet.data_flags & 1u) != 0 || pet->pet.fields[9] < 1) {
        owner->state.integers[64] = -1;
        return 0;
    }
    entry = NULL;
    if (owner->work_7d8 != -1) {
        if (recalculate == NULL || owner->work_6a0 < 0 || owner->work_6a0 > 1) return -1;
        owner_position = cg_battle_roster_position(&context->battle->roster, number, context->characters);
        if (owner_position < 0 || owner_position >= 20) return -1;
        entry = &context->battle->roster.entries[owner->work_6a0][owner_position % 5 + 5];
    }
    pet->owner_number = number;
    result->pet = pet->number;
    result->placement = cg_battle_entry_begin(pet->number, side, -1, context, &result->slot);
    if (result->placement < 0) return -1;
    if (result->placement != 0 || entry == NULL) return 1;
    position = (uint32_t)entry->fields[0] + 100u;
    entry->fields[0] = position <= INT32_MAX ? (int32_t)position : -1 - (int32_t)(UINT32_MAX - position);
    entry->character = -1;
    entry->fields[2] = 0;
    pet->work_858 = 1;
    pet->work_85c = number;
    pet->work_860 = pet->pet.fields[9];
    pet->work_864 = 0;
    pet->work_868 = pet->pet.fields[10];
    pet->work_86c = 0;
    result->mounted = 1;
    return recalculate(recalculate_context, pet->number) == 1 ? 1 : -1;
}

static int party_character_enter(int number, int side, const cg_battle_party_entry_context *context)
{
    cg_character_pool *characters = context->entry->characters->characters;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_pet_entry_result result;
    int slot;
    int status;

    status = cg_battle_entry_begin(number, side, -1, context->entry, &slot);
    if (status != 0) return status;
    owner = cg_character_pool_get(characters, number);
    if (owner == NULL) return -1;
    owner->work_894 = context->entry->battle->type == 2;
    if (context->flush(context->context, number) != 1 ||
        cg_battle_entry_selected_pet(number, side, context->entry, context->recalculate,
                                    context->context, &result) < 0) return -1;
    owner->work_778 = 0;
    owner->work_734 = 0;
    for (slot = 0; slot < 5; ++slot) {
        pet = cg_character_pool_pet(characters, number, 0, slot);
        if (pet == NULL) continue;
        pet->work_778 = 0;
        pet->work_734 = 0;
        pet->work_848 = 0;
    }
    return 0;
}

int cg_battle_entry_party(int number, int side, const cg_battle_party_entry_context *context)
{
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_character_runtime *member;
    int status;
    int slot;

    if (context == NULL || context->entry == NULL || context->entry->battle == NULL ||
        context->entry->characters == NULL || context->flush == NULL || context->recalculate == NULL)
        return 6;
    characters = context->entry->characters->characters;
    owner = cg_character_pool_get(characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return 6;
    status = party_character_enter(number, side, context);
    if (status != 0) return status;
    for (slot = 1; slot < 5; ++slot) {
        member = cg_character_pool_get(characters, owner->party_members[slot]);
        if (member == NULL || member->work_698 != 0) continue;
        status = party_character_enter(member->number, side, context);
        if (status != 0) return status;
    }
    return 0;
}

int cg_battle_entry_duel_parties(int number, int opponent,
                                    const cg_battle_party_entry_context *context)
{
    cg_battle_runtime *battle;
    int participants[2];
    int side;
    int status;

    if (context == NULL || context->entry == NULL || context->entry->battle == NULL ||
        context->entry->characters == NULL || context->entry->characters->characters == NULL ||
        context->flush == NULL || context->recalculate == NULL) return -1;
    battle = context->entry->battle;
    if (!battle->active || battle->type != 2 || battle->initiator != number ||
        battle->side_kind[0] != 0 || battle->side_kind[1] != 0) return -1;
    participants[0] = number;
    participants[1] = opponent;
    for (side = 0; side < 2; ++side) {
        status = cg_battle_entry_party(participants[side], side, context);
        if (status != 0) {
            battle->next_wave = -1;
            battle->winner = -1;
            return status;
        }
        battle->side_flags[side] &= ~UINT32_C(2);
        battle->barriers[side].tech = 0;
        battle->barriers[side].duration = 0;
    }
    battle->next_wave = -1;
    battle->winner = -1;
    return 0;
}

int cg_battle_entry_join(int number, int target, const cg_battle_join_context *context)
{
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_character_runtime *other;
    cg_character_pet_slot *pet;
    cg_battle_pet_entry_result selected;
    int notified;
    int slot;
    int status;

    if (context == NULL || context->entry == NULL || context->entry->battle == NULL ||
        context->entry->characters == NULL || context->entry->characters->characters == NULL ||
        context->recalculate == NULL || context->notify == NULL) return -1;
    characters = context->entry->characters->characters;
    owner = cg_character_pool_get(characters, number);
    other = cg_character_pool_get(characters, target);
    if (other == NULL) return -1;
    if (other->work_69c < 0 || other->work_69c != context->entry->battle->number) return 7;
    if (owner == NULL || owner->state.integers[0] != 1) return 6;
    status = 3;
    if (other->work_6a0 >= 0 && other->work_6a0 < 2) {
        cg_battle_runtime *battle = context->entry->battle;
        int side = other->work_6a0;
        cg_character_runtime saved_owner = *owner;
        cg_character_pet_slot saved_pet;
        cg_battle_entry saved_entries[11];
        cg_battle_guild_entry saved_guild[5];

        pet = cg_character_pool_pet(characters, number, 0, owner->state.integers[64]);
        if (pet != NULL) saved_pet = *pet;
        memcpy(saved_entries, battle->roster.entries[side], sizeof(saved_entries));
        memcpy(saved_guild, battle->guild_entries[side], sizeof(saved_guild));
        status = cg_battle_entry_begin(number, side, -1, context->entry, &slot);
        if (status == 0) {
            owner->work_698 = 5;
            if (cg_battle_entry_selected_pet(number, side, context->entry,
                context->recalculate, context->context, &selected) < 0) status = -1;
            else if (owner->state.integers[64] >= 0) {
                cg_character_pet_slot *joined = cg_character_pool_pet(characters, number, 0, owner->state.integers[64]);

                if (joined != NULL) joined->work_698 = 5;
            }
        }
        if (status < 0) {
            memcpy(battle->roster.entries[side], saved_entries, sizeof(saved_entries));
            memcpy(battle->guild_entries[side], saved_guild, sizeof(saved_guild));
            *owner = saved_owner;
            if (pet != NULL) *pet = saved_pet;
            return -1;
        }
    }
    notified = context->notify(context->context, number, status);
    owner->work_778 = 0;
    owner->work_734 = 0;
    for (slot = 0; slot < 5; ++slot) {
        pet = cg_character_pool_pet(characters, number, 0, slot);
        if (pet == NULL) continue;
        pet->work_778 = 0;
        pet->work_734 = 0;
        pet->work_848 = 0;
    }
    return notified == 1 ? status : -1;
}

static int encounter_resource(int category, cg_battle_encounter_presentation_context *context,
                                uint32_t *resource)
{
    cg_character_runtime *owner;

    if (context == NULL || context->battle == NULL || !context->battle->active ||
        context->characters == NULL) return 0;
    owner = cg_character_pool_get(context->characters, context->battle->initiator);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    return cg_map_battle_resource_select(context->maps, (unsigned)owner->state.integers[3],
        owner->state.integers[4], category, owner->trial, context->policy,
        context->random, context->random_context, resource);
}

int cg_battle_entry_encounter_presentation(int category, cg_battle_encounter_presentation_context *context)
{
    uint32_t resource;

    if (!encounter_resource(category, context, &resource)) return -1;
    context->category = category;
    context->resource = resource;
    context->battle->resource = resource;
    return 1;
}

int cg_battle_entry_encounter_enemy(void *context, int number)
{
    cg_battle_encounter_presentation_context *presentation = context;
    cg_battle_enemy *enemy;
    cg_character_runtime *owner;
    int32_t image;
    int special;

    if (presentation == NULL || presentation->battle == NULL || !presentation->battle->active ||
        presentation->characters == NULL) return -1;
    owner = cg_character_pool_get(presentation->characters, presentation->battle->initiator);
    enemy = cg_battle_enemy_get(presentation->enemies, number);
    if (owner == NULL || owner->state.integers[0] != 1 || enemy == NULL) return -1;
    image = enemy->state.integers[1];
    special = (uint32_t)image - UINT32_C(0x18e16) < 4u ||
        (image == 0x18db2 && owner->state.integers[4] == 0x2b18) ||
        (image == 0x1a589 && owner->state.integers[4] == 0xc79c);
    if (special) {
        presentation->category = 6;
        presentation->battle->resource = presentation->resource;
        if (!encounter_resource(6, presentation, &presentation->resource)) return -1;
    }
    if (image == 0x2766) enemy->actor.flags |= UINT32_C(0x40);
    return 1;
}

int cg_battle_entry_encounter_presentation_finish(cg_battle_encounter_presentation_context *context)
{
    if (context == NULL || context->battle == NULL || !context->battle->active) return -1;
    if ((uint32_t)context->category - 4u < 3u) context->battle->skill_flags |= UINT32_C(4);
    context->battle->work_1e60 = context->category;
    return 1;
}

int cg_battle_entry_watch_party(int number, const cg_battle_party_entry_context *context)
{
    cg_character_pool *characters;
    cg_character_runtime *owner;
    cg_character_runtime *member;
    int status;
    int placed;
    int slot;

    if (context == NULL || context->entry == NULL || context->entry->characters == NULL ||
        context->entry->characters->characters == NULL || context->flush == NULL) return -1;
    characters = context->entry->characters->characters;
    owner = cg_character_pool_get(characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return 6;
    status = cg_battle_entry_watch(number, context->entry, &placed);
    if (status != 0) return status;
    if (context->flush(context->context, number) != 1) return -1;
    for (slot = 1; slot < 5; ++slot) {
        member = cg_character_pool_get(characters, owner->party_members[slot]);
        if (member == NULL || member->work_698 != 0) continue;
        status = cg_battle_entry_watch(member->number, context->entry, &placed);
        if (status != 0) return status;
        if (context->flush(context->context, member->number) != 1) return -1;
    }
    return 0;
}

int cg_battle_entry_encounter_has_item(void *context, int item_id)
{
    const cg_battle_encounter_item_context *access = context;
    cg_character_runtime *owner;
    cg_character_inventory_entry *item;
    int slot;

    if (access == NULL || access->characters == NULL || access->maximum_items < 0) return 0;
    owner = cg_character_pool_get(access->characters, access->character);
    if (owner == NULL || owner->state.integers[0] != 1 ||
        (size_t)access->maximum_items > owner->inventory_count) return 0;
    for (slot = 0; slot < access->maximum_items; ++slot) {
        item = cg_character_pool_inventory_item(access->characters, access->character, 0, slot);
        if (item != NULL && item->present && item->item.fields[0] == item_id) return 1;
    }
    return 0;
}

int cg_battle_entry_bind_encounter_presentation(cg_battle_encounter_enemies_context *enemies,
                                                   cg_battle_encounter_presentation_context *presentation)
{
    if (enemies == NULL || enemies->entry == NULL || enemies->entry->characters == NULL ||
        enemies->generation == NULL || presentation == NULL ||
        enemies->entry->battle != presentation->battle ||
        enemies->entry->characters->characters != presentation->characters ||
        enemies->generation->store != presentation->enemies ||
        (enemies->entered != NULL && enemies->entered != cg_battle_entry_encounter_enemy) ||
        (enemies->context != NULL && enemies->context != presentation)) return 0;
    enemies->entered = cg_battle_entry_encounter_enemy;
    enemies->context = presentation;
    return 1;
}

static int encounter_enemies(const int enemy_indexes[10], const int positions[10],
                                         int32_t level, int32_t level_range,
                                         const cg_battle_encounter_enemies_context *context,
                                         cg_battle_encounter_enemies_result *result, int next_wave)
{
    cg_battle_enemy *enemy;
    int number;
    int slot;
    int status;
    int i;

    if (enemy_indexes == NULL || positions == NULL || context == NULL || context->entry == NULL ||
        context->entry->battle == NULL || !context->entry->battle->active ||
        context->entry->characters == NULL || context->entry->actors == NULL ||
        context->entry->characters->characters != context->entry->actors->characters ||
        context->generation == NULL || context->entered == NULL || result == NULL) return -1;
    result->count = 0;
    result->maximum_level = 0;
    for (i = 0; i < 10; ++i) {
        status = cg_battle_enemy_create(context->generation, context->entry->battle->number,
                                        enemy_indexes[i], level, level_range, &number);
        if (status < 0) return -1;
        if (status == 0) continue;
        slot = -1;
        status = cg_battle_entry_begin(number, 1, positions[i], context->entry, &slot);
        if (status != 0) {
            if (slot >= 0 && slot < 10 &&
                context->entry->battle->roster.entries[1][slot].character == number)
                cg_battle_entry_reset(&context->entry->battle->roster.entries[1][slot]);
            if (context->generation->release(context->generation->context, number) != 1) return -1;
            return next_wave ? 0 : status;
        }
        enemy = cg_battle_enemy_get(context->generation->store, number);
        if (enemy == NULL) return -1;
        if (enemy->state.integers[48] > 0) context->entry->battle->accounting_mode = 1;
        if (context->entered(context->context, number) != 1) return -1;
        if (enemy->state.integers[8] > result->maximum_level)
            result->maximum_level = enemy->state.integers[8];
        ++result->count;
    }
    return 0;
}

int cg_battle_entry_encounter_enemies(const int enemy_indexes[10], const int positions[10],
                                         int32_t level, int32_t level_range,
                                         const cg_battle_encounter_enemies_context *context,
                                         cg_battle_encounter_enemies_result *result)
{
    return encounter_enemies(enemy_indexes, positions, level, level_range, context, result, 0);
}

int cg_battle_entry_encounter_formation(int encounter_type, const cg_enemy_encounter_formation *formation,
                                           const cg_enemy_table *enemies, cg_battle_runtime *battle)
{
    int category;
    int index;
    int i;

    if (formation == NULL || enemies == NULL || battle == NULL || !battle->active ||
        (enemies->count != 0 && enemies->entries == NULL)) return -1;
    battle->next_wave = formation->next_encounter;
    battle->enemy_level = formation->level;
    battle->enemy_level_range = formation->level_range;
    category = encounter_type >= 1 && encounter_type <= 4 ? 4 : 1;
    for (i = 0; i < 10; ++i) {
        index = formation->enemy_indexes[i];
        if (index >= 0 && (size_t)index < enemies->count && enemies->entries[index].fields[41] != 0)
            category = 5;
    }
    return category;
}

int cg_battle_entry_encounter_spawn(const cg_enemy_encounter_formation *formation, int positions[10],
                                       const cg_battle_encounter_enemies_context *context,
                                       cg_battle_encounter_enemies_result *result)
{
    const cg_character_pet_source_context *source;

    if (formation == NULL || positions == NULL || context == NULL || context->entry == NULL ||
        context->entry->battle == NULL || !context->entry->battle->active || context->generation == NULL ||
        context->generation->generation == NULL || context->generation->generation->source == NULL ||
        result == NULL) return -1;
    source = context->generation->generation->source;
    result->count = 0;
    result->maximum_level = 0;
    if (cg_enemy_formation_positions(positions, source->random, source->random_context) != CG_MAP_OK) return -1;
    return cg_battle_entry_encounter_enemies(formation->enemy_indexes, positions,
        formation->level, formation->level_range, context, result);
}

static int next_wave_entered(void *context, int number)
{
    (void)context;
    (void)number;
    return 1;
}

int cg_battle_entry_next_wave(const cg_battle_next_wave_context *context)
{
    cg_battle_runtime *battle;
    cg_character_runtime *initiator;
    const cg_character_pet_source_context *source;
    cg_battle_encounter_item_context inventory;
    cg_enemy_group_has_item has_item;
    void *item_context;
    cg_enemy_encounter_formation formation = {0};
    cg_battle_encounter_enemies_context enemies = {0};
    cg_battle_encounter_enemies_result generated;
    int positions[10];
    int index;
    int status;
    int i;

    if (context == NULL || context->entry == NULL || context->entry->battle == NULL ||
        context->entry->characters == NULL ||
        !context->entry->battle->active || context->generation == NULL || context->generation->generation == NULL ||
        context->generation->generation->source == NULL || context->encounters == NULL ||
        (context->encounters->count != 0 && context->encounters->entries == NULL) ||
        context->groups == NULL) return -1;
    battle = context->entry->battle;
    source = context->generation->generation->source;
    index = battle->next_wave;
    if (index < 0) return -1;
    if ((size_t)index >= context->encounters->count ||
        (context->encounters->active != NULL && !context->encounters->active[index]) ||
        context->encounters->entries[index].fields[10] == -1) {
        battle->next_wave = 0;
        return 0;
    }
    has_item = context->has_item;
    item_context = context->item_context;
    if (has_item == NULL) {
        inventory.characters = context->entry->characters->characters;
        inventory.character = battle->initiator;
        initiator = cg_character_pool_get(inventory.characters, inventory.character);
        inventory.maximum_items = initiator == NULL ? 0 :
            (int)(initiator->inventory_count > INT_MAX ? INT_MAX : initiator->inventory_count);
        has_item = cg_battle_entry_encounter_has_item;
        item_context = &inventory;
    }
    for (i = 0; i < 10; ++i) positions[i] = -1;
    if (cg_enemy_formation_encounter(context->groups, context->encounters, (size_t)index,
        source->enemies, source->bases, has_item, item_context,
        source->random, source->random_context, positions, &formation) != CG_MAP_OK) return -1;
    battle->next_wave = formation.next_encounter;
    if (!formation.formation.available) return 0;
    formation.level = battle->enemy_level;
    formation.level_range = battle->enemy_level_range;
    enemies.entry = context->entry;
    enemies.generation = context->generation;
    enemies.entered = next_wave_entered;
    if (cg_enemy_formation_positions(positions, source->random, source->random_context) != CG_MAP_OK) return -1;
    status = encounter_enemies(formation.enemy_indexes, positions, formation.level, formation.level_range,
                               &enemies, &generated, 1);
    return status < 0 ? -1 : 1;
}

int cg_battle_entry_encounter_result(int encounter_type, int avoidance_option, int entry_status, int32_t minimum_level,
                                        const cg_battle_encounter_enemies_result *enemies,
                                        cg_battle_encounter_presentation_context *presentation)
{
    int avoided;

    if (enemies == NULL || enemies->count < 0 || enemies->count > 10 || presentation == NULL ||
        presentation->battle == NULL || !presentation->battle->active || entry_status < 0) return -1;
    avoided = cg_battle_entry_encounter_avoidance(presentation->characters, presentation->battle->initiator,
        encounter_type, avoidance_option, enemies->maximum_level, minimum_level, presentation->random,
        presentation->random_context);
    if (avoided < 0 || cg_battle_entry_encounter_presentation_finish(presentation) != 1) return -1;
    if (enemies->count == 0) return 8;
    return avoided ? 11 : entry_status;
}

static int encounter_character_success(cg_character_runtime *owner,
                                         const cg_battle_encounter_success_context *context,
                                         const cg_character_runtime *leader)
{
    if (owner->work_7f8 != 0) {
        owner->work_7f4 = 0;
        owner->work_7f8 = 0;
    }
    if (owner->state.integers[0] == 1) {
        owner->work_5390 = -1;
        owner->work_5398 = 0;
    }
    if (context->refresh_image(context->context, owner->number) != 1) return -1;
    /* The native member loop still checks the initiator's effect field. */
    if (leader->work_77c != -1) {
        if (context->clear_effect(context->context, owner->number) != 1) return -1;
        owner->work_77c = -1;
    }
    return context->entered(context->context, owner->number, owner->work_69c) == 1 ? 1 : -1;
}

int cg_battle_entry_encounter_success(const cg_battle_encounter_success_context *context)
{
    cg_battle_encounter_presentation_context *presentation;
    cg_character_runtime *owner;
    cg_character_runtime *member;
    uint32_t resource;
    int status;
    int slot;

    if (context == NULL || context->presentation == NULL || context->connected == NULL ||
        context->notify == NULL || context->refresh_image == NULL || context->clear_effect == NULL ||
        context->entered == NULL) return -1;
    presentation = context->presentation;
    if (presentation->battle == NULL || !presentation->battle->active || presentation->characters == NULL)
        return -1;
    owner = cg_character_pool_get(presentation->characters, presentation->battle->initiator);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    if (context->notify(context->context, owner->number,
        presentation->battle->accounting_mode == 0 ? presentation->category : 7,
        presentation->resource) != 1) return -1;
    for (slot = 1; slot < 5; ++slot) {
        member = cg_character_pool_get(presentation->characters, owner->party_members[slot]);
        if (member == NULL || member->work_698 == 6) continue;
        status = context->connected(context->context, member->number);
        if (status < 0) return -1;
        if (status == 0) continue;
        if (!cg_map_battle_resource_select(presentation->maps, (unsigned)member->state.integers[3],
            member->state.integers[4], presentation->category, member->trial, presentation->policy,
            presentation->random, presentation->random_context, &resource) ||
            context->notify(context->context, member->number, presentation->category, resource) != 1) return -1;
    }
    if (encounter_character_success(owner, context, owner) != 1) return -1;
    for (slot = 1; slot < 5; ++slot) {
        member = cg_character_pool_get(presentation->characters, owner->party_members[slot]);
        if (member != NULL && encounter_character_success(member, context, owner) != 1) return -1;
    }
    return 1;
}

int cg_battle_entry_watch_success(const cg_battle_encounter_success_context *context)
{
    cg_battle_encounter_presentation_context *presentation;
    cg_character_runtime *owner;
    cg_character_runtime *member;
    uint32_t resource;
    int connected;
    int slot;

    if (context == NULL || context->presentation == NULL || context->connected == NULL ||
        context->notify == NULL || context->clear_effect == NULL || context->entered == NULL) return -1;
    presentation = context->presentation;
    if (presentation->battle == NULL || !presentation->battle->active || presentation->battle->type != 3 ||
        presentation->characters == NULL) return -1;
    owner = cg_character_pool_get(presentation->characters, presentation->battle->initiator);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    for (slot = 0; slot < 5; ++slot) {
        member = slot == 0 ? owner : cg_character_pool_get(presentation->characters, owner->party_members[slot]);
        if (member == NULL || (slot != 0 && member->work_698 == 6)) continue;
        connected = slot == 0 ? 1 : context->connected(context->context, member->number);
        if (connected < 0) return -1;
        if (connected) {
            if (!cg_map_battle_resource_select(presentation->maps, (unsigned)member->state.integers[3],
                member->state.integers[4], 3, member->trial, presentation->policy,
                presentation->random, presentation->random_context, &resource)) return -1;
            if (slot == 0) {
                presentation->category = 3;
                presentation->resource = resource;
            }
            if (context->notify(context->context, member->number, 3, resource) != 1) return -1;
        }
        if (member->work_77c != -1) {
            if (context->clear_effect(context->context, member->number) != 1) return -1;
            member->work_77c = -1;
        }
        if (context->entered(context->context, member->number, member->work_69c) != 1) return -1;
    }
    return 1;
}

int cg_battle_entry_duel_success(int opponent, const cg_battle_encounter_success_context *context)
{
    cg_battle_encounter_presentation_context *presentation;
    cg_character_runtime *leaders[2];
    cg_character_runtime *member;
    cg_battle_runtime *battle;
    uint32_t resource;
    int connected;
    int side;
    int slot;

    if (context == NULL || context->presentation == NULL || context->connected == NULL ||
        context->notify == NULL || context->clear_effect == NULL || context->entered == NULL) return -1;
    presentation = context->presentation;
    battle = presentation->battle;
    if (battle == NULL || !battle->active || battle->type != 2 || presentation->characters == NULL) return -1;
    leaders[0] = cg_character_pool_get(presentation->characters, battle->initiator);
    leaders[1] = cg_character_pool_get(presentation->characters, opponent);
    if (leaders[0] == NULL || leaders[1] == NULL || leaders[0]->state.integers[0] != 1 ||
        leaders[1]->state.integers[0] != 1) return -1;
    if (!encounter_resource(2, presentation, &resource)) return -1;
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 5; ++slot) {
            member = slot == 0 ? leaders[side] : cg_character_pool_get(presentation->characters,
                leaders[side]->party_members[slot]);
            if (member == NULL || (slot != 0 && member->work_698 == 6)) continue;
            connected = context->connected(context->context, member->number);
            if (connected < 0) return -1;
            if (slot != 0 || connected) {
                if (!cg_map_battle_resource_select(presentation->maps, (unsigned)member->state.integers[3],
                    member->state.integers[4], 2, member->trial, presentation->policy,
                    presentation->random, presentation->random_context, &resource)) return -1;
                if (connected && context->notify(context->context, member->number, 2, resource) != 1)
                    return -1;
            }
            if (member->work_77c != -1) {
                if (context->clear_effect(context->context, member->number) != 1) return -1;
                /* Both native leader passes clear the initiator's field. */
                if (slot == 0) leaders[0]->work_77c = -1;
                else member->work_77c = -1;
            }
            if (context->entered(context->context, member->number, member->work_69c) != 1) return -1;
        }
    }
    return 1;
}

int cg_battle_entry_separate_riding(int position, const cg_battle_entry_context *context,
                                      const cg_character_pet_dismount_context *dismount,
                                      int (*recalculate)(void *context, int character), void *recalculate_context,
                                      cg_battle_riding_separation_result *result)
{
    cg_character_runtime *rider;
    cg_character_pet_slot *pet;
    cg_battle_character_view view;
    cg_character_pool *characters;
    int number;

    if (context == NULL || context->battle == NULL || context->characters == NULL || context->actors == NULL ||
        context->characters->characters != context->actors->characters || dismount == NULL ||
        result == NULL || position < 0 || position >= 20) return -1;
    characters = context->actors->characters;
    number = cg_battle_roster_character(&context->battle->roster, position, context->characters);
    if (cg_battle_character_read(context->characters, number, &view) != 1) return 0;
    if (view.kind == 1) {
        rider = cg_character_pool_get(characters, number);
        pet = rider == NULL ? NULL : cg_character_pool_pet(characters, number, 0, rider->state.integers[64]);
    } else if (view.kind == 3) {
        pet = cg_character_pool_pet_by_number(characters, number);
        rider = cg_character_pool_get(characters, view.rider);
    } else return 0;
    if (rider == NULL || pet == NULL) return -1;
    return cg_battle_entry_separate_pair(rider->number, pet->number, context, dismount,
        recalculate, recalculate_context, result);
}

int cg_battle_entry_separate_pair(int rider_number, int pet_number, const cg_battle_entry_context *context,
                                     const cg_character_pet_dismount_context *dismount,
                                     int (*recalculate)(void *context, int character), void *recalculate_context,
                                     cg_battle_riding_separation_result *result)
{
    cg_character_runtime *rider;
    cg_character_pet_slot *pet;
    cg_battle_actor_state saved;
    cg_battle_entry *saved_entry;
    cg_battle_skill_context skills = {0};
    cg_battle_death_context death = {0};
    cg_character_pool *characters;
    int32_t modifiers[6];
    int32_t hp;
    uint32_t raw;
    int status;

    if (context == NULL || context->battle == NULL || context->characters == NULL || context->actors == NULL ||
        context->characters->characters != context->actors->characters || dismount == NULL || result == NULL)
        return -1;
    characters = context->actors->characters;
    rider = cg_character_pool_get(characters, rider_number);
    pet = cg_character_pool_pet_by_number(characters, pet_number);
    if (rider == NULL || rider->state.integers[0] != 1 || pet == NULL || pet->pet.fields[0] != 3 ||
        rider->work_6a0 < 0 || rider->work_6a0 > 1) return -1;
    result->rider = rider->number;
    result->pet = pet->number;
    result->position = cg_battle_roster_position(&context->battle->roster, rider->number, context->characters);
    if (result->position < 0 || result->position >= 20) return -1;
    result->companion_position = (result->position + 5) % 10 + rider->work_6a0 * 10;
    result->dead = 0;
    raw = (uint32_t)pet->pet.fields[9] - (uint32_t)pet->work_860;
    hp = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
    rider->state.integers[9] = hp > 0 ? hp : 0;
    rider->state.integers[10] = pet->pet.fields[10] > 0 ? pet->pet.fields[10] : 0;
    if (cg_character_pool_dismount(characters, rider->number, dismount) != 1) return -1;
    hp = pet->pet.fields[9];
    pet->pet.fields[9] = 1;
    pet->pet.data_flags &= ~UINT32_C(1);
    if (cg_battle_actor_read(context->actors, pet->number, &saved) != 1) return -1;
    saved_entry = pet->work_820;
    modifiers[0] = pet->work_70c;
    modifiers[1] = pet->work_710;
    modifiers[2] = pet->work_714;
    modifiers[3] = pet->work_718;
    modifiers[4] = pet->work_71c;
    modifiers[5] = pet->work_720;
    status = cg_battle_entry_selected_pet(rider->number, rider->work_6a0, context,
                                            recalculate, recalculate_context, &result->entry);
    pet->work_70c = modifiers[0];
    pet->work_710 = modifiers[1];
    pet->work_714 = modifiers[2];
    pet->work_718 = modifiers[3];
    pet->work_71c = modifiers[4];
    pet->work_720 = modifiers[5];
    pet->work_820 = saved_entry;
    pet->pet.fields[9] = hp;
    if (cg_battle_actor_write(context->actors, pet->number, &saved) != 1 || status < 0) return -1;
    rider->work_698 = pet->work_698 = 3;
    if (cg_battle_roster_separate_riding(&context->battle->roster, rider->number, pet->number,
                                            &rider->work_6bc, pet->work_6bc, context->characters) != 1) return -1;
    if (rider->state.integers[9] < 1) result->dead |= 1u;
    if (pet->pet.fields[9] < 1) result->dead |= 2u;
    skills.actors = context->actors;
    death.battle = context->battle;
    death.characters = context->characters;
    death.skills = &skills;
    if ((result->dead & 1u) != 0) {
        rider->state.data_flags |= UINT32_C(1);
        if (!cg_battle_death_clear_effects(rider->number, &death)) return -1;
    }
    if ((result->dead & 2u) != 0) {
        pet->pet.data_flags |= UINT32_C(1);
        if (!cg_battle_death_clear_effects(pet->number, &death)) return -1;
    }
    return 1;
}

int cg_battle_entry_riding_snapshot(const cg_battle_riding_separation_result *separated,
                                       const cg_battle_entry_context *context, cg_battle_output *output)
{
    return cg_battle_entry_riding_snapshot_flags(separated, context, output, UINT32_C(0x80000));
}

int cg_battle_entry_riding_snapshot_flags(const cg_battle_riding_separation_result *separated,
                                             const cg_battle_entry_context *context, cg_battle_output *output,
                                             uint32_t flags)
{
    cg_battle_riding_snapshot rider_snapshot = {0};
    cg_battle_riding_snapshot pet_snapshot = {0};
    cg_battle_effects rider_effects;
    cg_battle_effects pet_effects;
    cg_character_runtime *rider;
    cg_character_pet_slot *pet;
    const char *name;
    char rider_name[sizeof(rider->state.name) + 1];
    char escaped[65];
    size_t input = 0;
    size_t used = 0;
    unsigned char value;
    int rider_slot;
    int pet_slot;
    int side;

    if (separated == NULL || context == NULL || context->battle == NULL || context->characters == NULL ||
        output == NULL) return -1;
    rider = cg_character_pool_get(context->characters->characters, separated->rider);
    pet = cg_character_pool_pet_by_number(context->characters->characters, separated->pet);
    if (rider == NULL || rider->state.integers[0] != 1 || !rider->status_valid ||
        pet == NULL || pet->pet.fields[0] != 3 || !pet->status_valid) return -1;
    side = rider->work_6a0;
    rider_slot = cg_battle_roster_slot(&context->battle->roster, rider->number, context->characters);
    pet_slot = cg_battle_roster_slot(&context->battle->roster, pet->number, context->characters);
    if (side < 0 || side > 1 || pet->work_6a0 != side ||
        rider_slot < 0 || rider_slot >= 10 || pet_slot < 0 || pet_slot >= 10) return -1;
    cg_battle_entry_effects(&context->battle->roster.entries[side][rider_slot], &rider_effects);
    cg_battle_entry_effects(&context->battle->roster.entries[side][pet_slot], &pet_effects);
    memcpy(rider_name, rider->state.name, sizeof(rider->state.name));
    rider_name[sizeof(rider->state.name)] = '\0';
    rider_snapshot.name = rider_name;
    rider_snapshot.image = rider->state.integers[1];
    rider_snapshot.work_8e4 = rider->work_8e4;
    rider_snapshot.level = rider->state.integers[8];
    rider_snapshot.hp = rider->state.integers[9];
    rider_snapshot.maximum_hp = rider->status.values[0];
    rider_snapshot.fp = rider->state.integers[10];
    rider_snapshot.maximum_fp = rider->status.values[1];
    rider_snapshot.flags = cg_battle_effects_status_flags(&rider_effects, 1, 0, rider->state.data_flags,
        context->battle->roster.entries[side][rider_slot].fields[44], rider->status.elements, rider->work_8a8);
    name = pet->pet.strings[1][0] != '\0' ? pet->pet.strings[1] : pet->pet.strings[0];
    while (input < sizeof(pet->pet.strings[0]) && name[input] != '\0') {
        value = (unsigned char)name[input++];
        if (value >= 0x80) {
            if (input == sizeof(pet->pet.strings[0]) || name[input] == '\0') break;
            escaped[used++] = (char)value;
            escaped[used++] = name[input++];
        } else if (value == '\n' || value == ',' || value == '|' || value == '\\') {
            escaped[used++] = '\\';
            escaped[used++] = value == '\n' ? 'n' : value == ',' ? 'c' : value == '|' ? 'z' : 'y';
        } else escaped[used++] = (char)value;
    }
    escaped[used] = '\0';
    pet_snapshot.name = escaped;
    pet_snapshot.image = pet->pet.fields[1];
    pet_snapshot.level = pet->pet.fields[8];
    pet_snapshot.hp = pet->pet.fields[9];
    pet_snapshot.maximum_hp = pet->status.values[0];
    pet_snapshot.fp = pet->pet.fields[10];
    pet_snapshot.maximum_fp = pet->status.values[1];
    pet_snapshot.flags = cg_battle_effects_status_flags(&pet_effects, 3, 0, pet->pet.data_flags,
        context->battle->roster.entries[side][pet_slot].fields[44], pet->status.elements, 0);
    return cg_battle_output_riding_separation(output, separated->position, separated->companion_position,
                                                flags, &rider_snapshot, &pet_snapshot);
}

int cg_battle_entry_mount(int position, const cg_battle_riding_mount_context *context)
{
    const cg_battle_entry_context *entry;
    cg_character_runtime *owner;
    cg_character_pet_slot *pet;
    cg_battle_entry *front;
    cg_battle_entry *rear;
    cg_battle_effects effects;
    const cg_tech_record *tech;
    const cg_skill_record *skill;
    char name[sizeof(owner->state.name) + 1];
    uint32_t flags;
    uint32_t raw;
    int32_t cost;
    int32_t value;
    int number;
    int companion;
    int index;
    int capable;
    int mounted = 0;

    if (context == NULL || context->entry == NULL || context->skills == NULL || context->mount == NULL ||
        context->output == NULL || position < 0 || position >= 20) return -1;
    entry = context->entry;
    if (entry->battle == NULL || entry->characters == NULL || entry->actors == NULL ||
        entry->characters->characters != entry->actors->characters || context->skills->actors != entry->actors ||
        context->skills->techs == NULL || context->skills->skills == NULL ||
        (context->skills->techs->count != 0 && context->skills->techs->entries == NULL) ||
        (context->skills->skills->count != 0 && context->skills->skills->entries == NULL)) return -1;
    number = cg_battle_roster_character(&entry->battle->roster, position, entry->characters);
    owner = cg_character_pool_get(entry->actors->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return 0;
    pet = cg_character_pool_pet(entry->actors->characters, number, 0, owner->state.integers[64]);
    if (pet == NULL || pet->pet.fields[0] != 3 || pet->work_858 != 0) return 0;
    if (owner->work_6a0 < 0 || owner->work_6a0 > 1 ||
        !cg_battle_skill_fp_cost(number, context->skills, &cost)) return -1;
    if (owner->state.integers[10] < cost) return 0;
    if (owner->work_820 == NULL || pet->work_820 == NULL) return -1;
    cg_battle_entry_effects(pet->work_820, &effects);
    capable = cg_battle_effects_can_act(&effects);
    flags = (pet->pet.data_flags & UINT32_C(1)) != 0 ? 0x62u : 0x60u;
    if (capable) flags &= UINT32_C(2);
    companion = (position + 5) % 10 + owner->work_6a0 * 10;
    front = &entry->battle->roster.entries[owner->work_6a0][position % 5];
    rear = &entry->battle->roster.entries[owner->work_6a0][position % 5 + 5];
    index = cg_tech_find_index(context->skills->techs, pet->work_6ac);
    tech = index < 0 ? NULL : &context->skills->techs->entries[index];
    skill = tech == NULL || tech->skill_index < 0 ||
        (size_t)tech->skill_index >= context->skills->skills->count ? NULL :
        &context->skills->skills->entries[tech->skill_index];
    if (skill != NULL && skill->fields[0] == 260 && cg_character_pet_riding_tech(&pet->pet) >= 0 &&
        capable && (pet->pet.data_flags & UINT32_C(1)) == 0) {
        raw = (uint32_t)rear->fields[0] + 100u;
        rear->fields[0] = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
        rear->character = -1;
        rear->fields[2] = 0;
        mounted = cg_character_pool_mount(entry->actors->characters, number, owner->state.integers[64],
            owner->work_6ac, context->mount);
        raw = (uint32_t)pet->work_860 + (uint32_t)owner->state.integers[9];
        pet->pet.fields[9] = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
        pet->pet.fields[10] = owner->state.integers[10];
        if (mounted) {
            raw = (uint32_t)owner->state.integers[10] - (uint32_t)cost;
            value = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
            owner->state.integers[10] = value < 0 ? 0 : value;
            owner->work_698 = 9;
            raw = (uint32_t)pet->pet.fields[10] - (uint32_t)cost;
            value = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
            pet->pet.fields[10] = value < 0 ? 0 : value;
            if (cg_battle_roster_mount_effects(owner->work_820, pet->work_820, front, rear,
                owner->work_6bc, &pet->work_6bc) != 1) return -1;
            flags = UINT32_C(0x80000);
        }
    }
    if (cg_battle_output_append(context->output, "RID|1|a%X|d%X|f%X|", (unsigned)position,
        (unsigned)companion, (unsigned)flags) < 0) return -1;
    if (!mounted) return 1;
    if (!pet->status_valid) return -1;
    memcpy(name, owner->state.name, sizeof(owner->state.name));
    name[sizeof(owner->state.name)] = '\0';
    cg_battle_entry_effects(pet->work_820, &effects);
    flags = cg_battle_effects_status_flags(&effects, 3, 1, pet->pet.data_flags,
        front->fields[44], pet->status.elements, 0);
    raw = (uint32_t)pet->pet.fields[8] + (uint32_t)owner->state.integers[8] + 1u;
    value = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
    return cg_battle_output_append(context->output, "%s|%X|%X|%X|%X|%X|%X|%X|%X|", name,
        (unsigned)owner->state.integers[1], (unsigned)owner->work_8e4, (unsigned)(value / 2),
        (unsigned)pet->pet.fields[9], (unsigned)pet->status.values[0], (unsigned)pet->pet.fields[10],
        (unsigned)pet->status.values[1], (unsigned)flags) < 0 ? -1 : 1;
}

int cg_battle_entry_riding_cleanup(const cg_battle_riding_cleanup_context *context)
{
    const cg_battle_entry_context *entry;
    cg_character_runtime *rider;
    cg_character_pet_slot *pet;
    cg_battle_riding_separation_result separated;
    int side;
    int slot;
    int position;
    int level;
    int count = 0;

    if (context == NULL || context->entry == NULL || context->entry->battle == NULL ||
        context->entry->characters == NULL || context->calculation == NULL ||
        context->dismount == NULL || context->output == NULL) return -1;
    entry = context->entry;
    for (side = 0; side < 2; ++side) {
        if (entry->battle->side_kind[side] != 0) continue;
        for (slot = 0; slot < 10; ++slot) {
            rider = cg_character_pool_get(entry->characters->characters, entry->battle->roster.entries[side][slot].character);
            if (rider == NULL || rider->state.integers[0] != 1 || rider->work_7d8 == -1) continue;
            pet = cg_character_pool_pet(entry->characters->characters, rider->number, 0, rider->work_7d8);
            if (pet == NULL) continue;
            position = cg_battle_roster_position(&entry->battle->roster, rider->number, entry->characters);
            if (!cg_character_pool_riding_level(entry->characters->characters, rider->number,
                                                   context->calculation, &level)) return -1;
            if (level > 0 && pet->pet.fields[9] > 0 && pet->work_860 > 0) continue;
            if (cg_character_pool_pet(entry->characters->characters, rider->number, 0,
                                      rider->state.integers[64]) == NULL) continue;
            if (cg_battle_output_append_text(context->output, "RID|0|") < 0 ||
                cg_battle_entry_separate_riding(position, entry, context->dismount,
                    context->recalculate, context->context, &separated) != 1 ||
                cg_battle_entry_riding_snapshot(&separated, entry, context->output) != 1) return -1;
            ++count;
        }
    }
    return count;
}
