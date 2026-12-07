#include "battle_enemy.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

static cg_battle_enemy *numbered_enemy(cg_battle_enemy_store *store, int number)
{
    size_t index;

    if (store == NULL || store->entries == NULL || store->first_number < 0 ||
        number < store->first_number) return NULL;
    index = (size_t)(number - store->first_number);
    if (index >= store->count || store->entries[index].number != number) return NULL;
    return &store->entries[index];
}

static int reserve_enemy_slot(void *context, int *number)
{
    cg_battle_enemy_store *store = context;
    cg_battle_enemy *enemy;
    int selected;
    int status;

    if (store->available_count == 0) return 0;
    if (store->shared_characters != NULL) {
        status = cg_character_pool_reserve_other(store->shared_characters, &selected);
        if (status != 1) return status;
        if (selected < store->first_number || (size_t)(selected - store->first_number) >= store->count) {
            cg_character_pool_release_other(store->shared_characters, selected);
            return -1;
        }
        enemy = &store->entries[selected - store->first_number];
        if (enemy->active || enemy->reserved) {
            cg_character_pool_release_other(store->shared_characters, selected);
            return -1;
        }
    } else {
        enemy = &store->entries[store->available[store->available_head]];
        store->available_head = (store->available_head + 1) % store->count;
    }
    --store->available_count;
    enemy->reserved = 1;
    *number = enemy->number;
    return 1;
}

static int release_enemy_slot(void *context, int number)
{
    cg_battle_enemy_store *store = context;
    cg_battle_enemy *enemy;
    size_t index;

    if (number < store->first_number) return 0;
    index = (size_t)(number - store->first_number);
    if (index >= store->count || store->available_count >= store->count) return 0;
    enemy = &store->entries[index];
    if (!enemy->active && !enemy->reserved) return 0;
    if (enemy->active && !cg_item_pool_clear_inventory(store->items, enemy->items, 28)) return 0;
    if (store->shared_characters != NULL &&
        !cg_character_pool_release_other(store->shared_characters, number)) return 0;
    enemy->work_820 = NULL;
    enemy->active = 0;
    enemy->reserved = 0;
    if (store->shared_characters == NULL)
        store->available[(store->available_head + store->available_count) % store->count] = index;
    ++store->available_count;
    return 1;
}

int cg_battle_enemy_bind_pool(cg_battle_enemy_generation_access *access, cg_character_pool *characters,
                                size_t *available)
{
    cg_battle_enemy_store *store;
    size_t pet_count;
    size_t first_number;
    size_t i;

    if (access == NULL || access->store == NULL || access->generation == NULL ||
        access->generation->items == NULL ||
        access->generation->items != cg_character_pool_items(characters) || available == NULL ||
        access->reserve != NULL || access->release != NULL || access->context != NULL) return 0;
    pet_count = cg_character_pool_pet_capacity(characters);
    if (pet_count == 0) return 0;
    first_number = cg_character_pool_pet_number_base(characters) + pet_count;
    if (first_number < cg_character_pool_capacity(characters)) {
        first_number = cg_character_pool_capacity(characters);
    }
    store = access->store;
    if (cg_character_pool_other_number_base(characters) != 0) {
        if (store->count != cg_character_pool_other_capacity(characters)) return 0;
        first_number = cg_character_pool_other_number_base(characters);
    }
    if (store->entries == NULL || store->count == 0 || first_number > INT_MAX ||
        store->count - 1 > (size_t)INT_MAX - first_number ||
        store->available != NULL || store->shared_characters != NULL) return 0;
    for (i = 0; i < store->count; ++i) {
        store->entries[i] = (cg_battle_enemy){0};
        store->entries[i].number = (int)(first_number + i);
        available[i] = i;
    }
    store->available = available;
    store->available_head = 0;
    store->available_count = store->count;
    store->first_number = (int)first_number;
    store->items = access->generation->items;
    if (cg_character_pool_other_capacity(characters) != 0) store->shared_characters = characters;
    access->reserve = reserve_enemy_slot;
    access->release = release_enemy_slot;
    access->context = store;
    return 1;
}

int cg_battle_enemy_summon_generate(void *context, int battle, int enemy_index, int *number)
{
    return cg_battle_enemy_create(context, battle, enemy_index, 0, 0, number);
}

int cg_battle_enemy_create(const cg_battle_enemy_generation_access *access, int battle, int enemy_index,
                              int32_t level, int32_t level_range, int *number)
{
    cg_battle_enemy *enemy = NULL;
    int reserved = -1;
    int status;
    size_t i;

    if (access == NULL || access->store == NULL || access->generation == NULL ||
        access->generation->source == NULL || access->generation->source->enemies == NULL ||
        access->reserve == NULL || access->release == NULL || number == NULL || battle < 0 ||
        (access->store->count != 0 && access->store->entries == NULL) ||
        (access->store->available != NULL && access->store->items != access->generation->items)) return -1;
    *number = -1;
    if (enemy_index < 0 || (size_t)enemy_index >= access->generation->source->enemies->count) return 0;
    status = access->reserve(access->context, &reserved);
    if (status < 0) return -1;
    if (status == 0) return 0;
    if (access->store->available != NULL) {
        enemy = numbered_enemy(access->store, reserved);
        if (enemy != NULL && enemy->active) enemy = NULL;
    } else {
        for (i = 0; i < access->store->count; ++i) {
            if (access->store->entries[i].number != reserved || access->store->entries[i].active) continue;
            enemy = access->store->entries + i;
            break;
        }
    }
    if (enemy == NULL) {
        access->release(access->context, reserved);
        return -1;
    }
    if (!cg_battle_enemy_generate(enemy, reserved, battle, enemy_index, level, level_range, access->generation))
        return access->release(access->context, reserved) == 1 ? 0 : -1;
    *number = reserved;
    return 1;
}

int cg_battle_enemy_guardian_generate(const cg_battle_enemy_generation_access *access,
                                         const cg_guild_guardian *guardian,
                                         const cg_battle_guild_source_context *source, int *number)
{
    const cg_enemy_base_table *bases;
    cg_battle_guild_source resolved;
    cg_battle_enemy *enemy = NULL;
    int base_index;
    int reserved = -1;
    int status;
    size_t i;

    if (access == NULL || access->store == NULL || access->generation == NULL ||
        access->generation->source == NULL || source == NULL || source->random == NULL ||
        source->enemies != access->generation->source->enemies ||
        access->reserve == NULL || access->release == NULL || number == NULL ||
        (access->store->count != 0 && access->store->entries == NULL) ||
        (access->store->available != NULL && access->store->items != access->generation->items)) return -1;
    *number = -1;
    if (cg_battle_guild_resolve_source(guardian, source, &resolved) != 1) return 0;
    bases = access->generation->source->bases;
    base_index = source->enemies->entries[resolved.enemy_index].base_index;
    if (bases == NULL || bases->entries == NULL || base_index < 0 || (size_t)base_index >= bases->count) return 0;
    status = access->reserve(access->context, &reserved);
    if (status < 0) return -1;
    if (status == 0) return 0;
    if (access->store->available != NULL) {
        enemy = numbered_enemy(access->store, reserved);
        if (enemy != NULL && enemy->active) enemy = NULL;
    } else {
        for (i = 0; i < access->store->count; ++i) {
            if (access->store->entries[i].number != reserved || access->store->entries[i].active) continue;
            enemy = access->store->entries + i;
            break;
        }
    }
    if (enemy == NULL) {
        access->release(access->context, reserved);
        return -1;
    }
    if (!cg_battle_enemy_generate_guardian(enemy, reserved, guardian, &resolved, access->generation,
                                              source->random, source->random_context))
        return access->release(access->context, reserved) == 1 ? 0 : -1;
    *number = reserved;
    return 1;
}

int cg_battle_enemy_guardian_leave(int number, cg_battle_runtime *battle,
                                     const cg_battle_enemy_generation_access *access, cg_battle_output *output)
{
    cg_battle_enemy *enemy;
    cg_battle_entry *entry;
    int side;

    if (battle == NULL || access == NULL || access->release == NULL || output == NULL) return -1;
    enemy = cg_battle_enemy_get(access->store, number);
    if (enemy == NULL || enemy->state.integers[0] != 70) return 0;
    for (side = 0; side < 2; ++side) {
        entry = &battle->roster.entries[side][10];
        if (entry->character != number) continue;
        if (cg_battle_output_append(output, "GMN|m%X|0|", (unsigned)(50 + side)) < 0 ||
            access->release(access->context, number) != 1) return -1;
        enemy->active = 0;
        cg_battle_entry_reset(entry);
        return 1;
    }
    return -1;
}

int cg_battle_enemy_guardian_appearance(int position, const cg_battle_guardian_appearance_context *context)
{
    cg_battle_enemy *enemy;
    cg_battle_entry *entry;
    cg_battle_character_view view;
    cg_character_runtime *owner;
    cg_battle_riding_snapshot snapshot = {0};
    const cg_guild_monster *definition;
    char escaped[65];
    char text[1024];
    int32_t sound = 0;
    int32_t background = 0;
    int side;
    int number;
    int slot;
    int mode = 2;
    int index;
    int skill;
    int length;

    if (context == NULL || context->battle == NULL || context->characters == NULL || context->output == NULL ||
        (position != 50 && position != 51)) return -1;
    side = position - 50;
    entry = &context->battle->roster.entries[side][10];
    enemy = cg_battle_enemy_get(context->store, entry->character);
    if (enemy == NULL || enemy->state.integers[0] != 70 || !enemy->status_valid) return -1;
    number = cg_battle_roster_character(&context->battle->roster, entry->fields[0], context->characters);
    if (cg_battle_character_read(context->characters, number, &view) != 1) {
        for (slot = 0; slot < 10; ++slot) {
            number = context->battle->roster.entries[side][slot].character;
            if (cg_battle_character_read(context->characters, number, &view) != 1 || view.kind != 1) continue;
            entry->fields[0] = cg_battle_roster_position(&context->battle->roster, number, context->characters);
            break;
        }
    }
    if (enemy->guild_guardian != NULL) {
        index = enemy->guild_guardian->fields[0];
        if (context->definitions == NULL || context->definitions->entries == NULL ||
            index < 0 || (size_t)index >= context->definitions->count) return -1;
        definition = &context->definitions->entries[index];
        mode = enemy->guild_guardian->fields[1] == 6 ? 2 : 1;
        sound = definition->fields[10];
        background = definition->fields[9];
    } else if (enemy->work_7e8 < 0 || enemy->work_7e8 >= 6) return -1;
    for (slot = 0; slot < 20; ++slot) {
        number = cg_battle_roster_character(&context->battle->roster, slot, context->characters);
        if (cg_battle_character_read(context->characters, number, &view) != 1 || view.kind != 1) continue;
        owner = cg_character_pool_get(context->characters->characters, number);
        if (owner == NULL || (owner->other_flags & UINT32_C(1)) == 0) break;
    }
    if (slot == 20) {
        if (context->techs == NULL || (context->techs->count != 0 && context->techs->entries == NULL)) return -1;
        index = cg_tech_find_index(context->techs, enemy->actor.tech[0]);
        skill = index < 0 ? -1 : context->techs->entries[index].fields[2];
        length = snprintf(text, sizeof(text), cg_localized_message_get(context->messages, 0x5d9),
                              skill, enemy->actor.target[0], enemy->actor.tech[0]);
        if (length < 0 || (size_t)length >= sizeof(text) ||
            cg_battle_output_append_text(context->output, "CHT|14|4|3|0|") < 0 ||
            cg_battle_output_append_text(context->output, text) < 0 ||
            cg_battle_output_append_text(context->output, "|") < 0) return -1;
    }
    if (memchr(enemy->state.name, '\0', sizeof(enemy->state.name)) == NULL ||
        !cg_battle_output_encode_name(enemy->state.name, escaped)) return -1;
    snapshot.name = escaped;
    snapshot.image = enemy->state.integers[1];
    snapshot.level = enemy->state.integers[8];
    snapshot.hp = enemy->state.integers[9];
    snapshot.maximum_hp = enemy->status.values[0];
    snapshot.fp = enemy->state.integers[10];
    snapshot.maximum_fp = enemy->status.values[1];
    snapshot.flags = 9;
    for (slot = 0; slot < 4; ++slot) {
        if (enemy->work_6c4[slot] != 0) snapshot.flags |= UINT32_C(1) << (24 + slot);
    }
    return cg_battle_output_guardian(context->output, position, mode, entry->fields[0], sound, background, &snapshot);
}

int cg_battle_enemy_summon_finish(cg_battle_enemy *enemy, cg_battle_entry *entry, int position,
                                    uint32_t *flags, const cg_battle_enemy_summon_finish_context *context)
{
    cg_character_inventory_entry detached;
    char name[33];
    char packet[256];
    int length;
    int output_status;
    int slot;
    int i;

    if (enemy == NULL || !enemy->active || enemy->state.integers[0] != 2 || entry == NULL ||
        entry->character != enemy->number || entry->fields[1] != 1 || position < 0 || position >= 10 ||
        flags == NULL || context == NULL || context->output == NULL ||
        context->maximum_items < 8 || context->maximum_items > 28 ||
        (context->maximum_items > 8 && context->items == NULL)) return -1;
    entry->fields[0] = position;
    entry->fields[4] = position < 5;
    enemy->actor.flags |= UINT32_C(0x400);
    enemy->actor.state = 4;
    for (i = 0; i < 4; ++i) {
        if (enemy->work_6c4[i] != 0) *flags |= UINT32_C(0x1000000) << i;
    }
    memcpy(name, enemy->state.name, 32);
    name[32] = '\0';
    length = snprintf(packet, sizeof(packet), "%X|%s|a%X|%X|%X|%X|%X|%X|%X|", (unsigned)(position + 10), name,
                          (unsigned)enemy->state.integers[1], (unsigned)enemy->state.integers[8],
                          (unsigned)enemy->state.integers[9], (unsigned)enemy->status.values[0],
                          (unsigned)enemy->state.integers[10], (unsigned)enemy->status.values[1], *flags);
    enemy->state.integers[41] = 0;
    output_status = length < 0 || (size_t)length >= sizeof(packet) ? -1 :
                        cg_battle_output_append_text(context->output, packet);
    for (slot = 8; slot < context->maximum_items; ++slot) {
        if (enemy->items[slot] == -1) continue;
        if (cg_item_pool_detach_inventory_entry(context->items, enemy->items, 28, slot, NULL, 0, &detached) != 1 ||
            !cg_item_pool_release(context->items, detached.number) ||
            (context->updated != NULL && context->updated(context->context, enemy->number, slot) != 1)) return -1;
    }
    return output_status < 0 ? -1 : 1;
}

int cg_battle_enemy_leave(int number, cg_battle_runtime *battle, cg_battle_enemy_store *store,
                            cg_item_pool *items, int maximum_items)
{
    cg_battle_enemy *enemy = cg_battle_enemy_get(store, number);
    cg_battle_entry *entry;
    int removed = 0;
    int side;
    int slot;

    if (enemy == NULL || enemy->state.integers[0] != 2 || battle == NULL || items == NULL ||
        maximum_items < 0 || maximum_items > 28 || (store->available != NULL && store->items != items)) return -1;
    if (!battle->active) return 0;
    for (side = 0; side < 2; ++side) {
        for (slot = 0; slot < 10; ++slot) {
            entry = &battle->roster.entries[side][slot];
            if (entry->character != number) continue;
            if (cg_battle_entry_leave(entry, items) != 1) return -1;
            enemy->work_820 = NULL;
            enemy->actor.state = 6;
            enemy->state.data_flags &= ~UINT32_C(1);
            if (!removed && store->available == NULL &&
                !cg_item_pool_clear_inventory(items, enemy->items, (size_t)maximum_items)) return -1;
            removed = 1;
            break;
        }
    }
    if (removed) {
        if (store->available != NULL && !release_enemy_slot(store, number)) return -1;
        enemy->active = 0;
    }
    return removed;
}

int cg_battle_enemy_generate(cg_battle_enemy *enemy, int number, int drop_source, int enemy_index,
                                int32_t level, int32_t level_range,
                                const cg_battle_enemy_generation_context *context)
{
    cg_battle_enemy pending;
    const cg_character_pet_source_context *source;
    const cg_enemy *definition;
    const cg_enemy_base *base;
    int32_t steps;
    size_t i;

    if (enemy == NULL || context == NULL || context->source == NULL || number < 0) return 0;
    source = context->source;
    if (source->enemies == NULL || source->enemies->entries == NULL || source->bases == NULL ||
        source->bases->entries == NULL || source->stats == NULL || enemy_index < 0 ||
        (size_t)enemy_index >= source->enemies->count ||
        (drop_source >= 0 && (context->items == NULL || context->factory == NULL))) return 0;
    definition = source->enemies->entries + enemy_index;
    if (definition->base_index < 0 || (size_t)definition->base_index >= source->bases->count ||
        memchr(definition->names[0], '\0', sizeof(definition->names[0])) == NULL ||
        memchr(definition->names[1], '\0', sizeof(definition->names[1])) == NULL) return 0;
    base = source->bases->entries + definition->base_index;
    if (!cg_battle_enemy_initialize(&pending, number, context->default_90, context->default_a8) ||
        !cg_battle_enemy_generate_base(&pending, enemy_index, level, level_range, source, &steps) ||
        !cg_battle_enemy_set_experience(&pending, definition, base, steps,
                                        source->random, source->random_context)) return 0;
    if (drop_source >= 0 &&
        !cg_battle_enemy_populate_drops(&pending, definition, drop_source, context->items, context->factory,
                                        context->current_time, source->random, source->random_context)) goto failed;
    if ((uint32_t)definition->fields[9] - 1u < 7u) pending.work_8b8 = definition->fields[9];
    if (!cg_battle_enemy_recalculate(&pending, source->stats) ||
        !cg_battle_enemy_apply_definition(&pending, definition, base)) goto failed;
    *enemy = pending;
    return 1;

failed:
    for (i = 0; i < 28; ++i) {
        if (pending.items[i] > 0) cg_item_pool_release(context->items, pending.items[i]);
    }
    return 0;
}

int cg_battle_enemy_generate_guardian(cg_battle_enemy *enemy, int number, const cg_guild_guardian *guardian,
                                        const cg_battle_guild_source *source,
                                        const cg_battle_enemy_generation_context *context,
                                        uint32_t (*random)(void *context), void *random_context)
{
    cg_battle_enemy pending;
    const cg_enemy *definition;
    const cg_enemy_base *base;

    if (enemy == NULL || source == NULL || context == NULL || context->source == NULL ||
        context->source->enemies == NULL || context->source->enemies->entries == NULL ||
        source->enemy_index < 0 || (size_t)source->enemy_index >= context->source->enemies->count) return 0;
    definition = &context->source->enemies->entries[source->enemy_index];
    if (memchr(definition->names[1], '\0', sizeof(definition->names[1])) == NULL ||
        !cg_battle_enemy_initialize(&pending, number, context->default_90, context->default_a8) ||
        !cg_battle_enemy_guardian_base(&pending, guardian, source, context->source, random, random_context)) return 0;
    pending.work_784 = 1;
    if (!cg_battle_enemy_recalculate(&pending, context->source->stats)) return 0;
    base = &context->source->bases->entries[definition->base_index];
    pending.state.integers[9] = pending.status.values[0];
    pending.state.integers[10] = pending.status.values[1];
    pending.work_838 = definition->fields[6];
    strcpy(pending.work_854, definition->names[1]);
    pending.work_828 = definition->fields[10];
    pending.work_82c = definition->fields[42];
    pending.work_830 = definition->fields[41];
    pending.work_83c[0] = definition->fields[43];
    pending.work_83c[1] = definition->fields[44];
    pending.actor.command_count = definition->fields[45];
    pending.work_834 = base->fields[10];
    pending.work_7e8 = source->default_index;
    pending.guild_guardian = guardian;
    *enemy = pending;
    return 1;
}

int cg_battle_enemy_initialize(cg_battle_enemy *enemy, int number, int32_t default_90, int32_t default_a8)
{
    cg_battle_enemy pending = {0};
    size_t i;

    if (enemy == NULL || number < 0) return 0;
    pending.active = 1;
    pending.number = number;
    pending.map_object = -1;
    pending.state.integers[0] = 2;
    pending.state.integers[7] = 5;
    pending.state.integers[8] = 1;
    pending.state.integers[9] = 1;
    pending.state.integers[32] = 28;
    pending.state.integers[33] = default_90;
    pending.state.integers[39] = default_a8;
    for (i = 0; i < 28; ++i) pending.items[i] = -1;
    *enemy = pending;
    return 1;
}

static int draw_level(const cg_character_pet_source_context *context, int first, int second)
{
    if (first == second) return first;
    return first < second ? context->random(context->random_context, first, second) :
                            context->random(context->random_context, second, first);
}

int cg_battle_enemy_generate_base(cg_battle_enemy *enemy, int enemy_index, int32_t level, int32_t level_range,
                                    const cg_character_pet_source_context *context, int32_t *steps)
{
    cg_battle_enemy pending;
    const cg_enemy *definition;
    const cg_enemy_base *base;
    cg_enemy_initial_attributes initial;
    int32_t level_steps;
    int32_t lower;
    uint32_t allocation;
    int growth;
    int bonus[10];
    int sequence = 0;
    int i;

    if (enemy == NULL || context == NULL || steps == NULL || context->enemies == NULL ||
        context->bases == NULL || context->enemies->entries == NULL || context->bases->entries == NULL ||
        context->random == NULL || (context->identity == NULL && context->identity_generator == NULL) ||
        enemy_index < 0 || (size_t)enemy_index >= context->enemies->count) return 0;
    definition = context->enemies->entries + enemy_index;
    if (definition->base_index < 0 || (size_t)definition->base_index >= context->bases->count) return 0;
    base = context->bases->entries + definition->base_index;
    if (memchr(base->name, '\0', sizeof(base->name)) == NULL) return 0;
    pending = *enemy;
    if (level < 1) {
        level = draw_level(context, definition->fields[2], definition->fields[3]);
        level_steps = signed_value((uint32_t)level - 1u);
    }
    else if (definition->fields[41] == 0) {
        lower = signed_value((uint32_t)level - (uint32_t)level_range);
        if (lower < 1) lower = 1;
        level = draw_level(context, lower, signed_value((uint32_t)level + (uint32_t)level_range));
        level_steps = signed_value((uint32_t)level - 1u);
    }
    else {
        level_steps = signed_value((uint32_t)level + (uint32_t)level_range);
        level = signed_value((uint32_t)level_steps + 1u);
    }
    growth = context->random(context->random_context, 5, 10);
    if (!cg_enemy_generate_allocation(context->maximum_drop, context->shuffle, context->random,
                                        context->random_context, &allocation)) return 0;
    if (context->identity != NULL) {
        if (!context->identity(context->identity_context, pending.extra)) return 0;
    }
    else if (!cg_character_identity_generate(context->identity_generator, pending.extra)) return 0;
    if (memchr(pending.extra, '\0', sizeof(pending.extra)) == NULL) return 0;
    for (i = 0; i < 10; ++i) bonus[i] = context->random(context->random_context, 0, 4);
    if (!cg_enemy_calculate_initial_attributes(base, level_steps, growth, allocation, bonus,
                                                context->maximum_allocation, &initial)) return 0;
    pending.state.integers[0] = 2;
    pending.state.integers[1] = pending.state.integers[2] = base->fields[29];
    pending.state.integers[8] = level;
    for (i = 0; i < 5; ++i) pending.state.integers[11 + i] = initial.attributes[i];
    pending.state.integers[17] = base->fields[3];
    for (i = 0; i < 10; ++i) pending.state.integers[18 + i] = base->fields[14 + i];
    pending.state.integers[28] = base->fields[26];
    pending.state.integers[29] = base->fields[27];
    pending.state.integers[30] = base->fields[12];
    pending.state.integers[31] = base->fields[13];
    pending.state.integers[45] = initial.packed_allocation;
    pending.state.integers[50] = base->fields[9];
    pending.state.integers[51] = 0;
    pending.state.integers[52] = base->fields[28];
    pending.state.integers[54] = base->fields[24];
    pending.state.integers[56] = initial.rank;
    pending.state.integers[57] = base->fields[25];
    pending.state.integers[58] = base->fields[0];
    strcpy(pending.state.name, base->name);
    memcpy(pending.allocation, initial.allocation, sizeof(pending.allocation));
    for (i = 0; i < 10; ++i) {
        pending.skills[i] = base->fields[35 + i];
        if (pending.skills[i] != -1) pending.skill_sequences[i] = sequence++;
    }
    pending.actor.battle = -1;
    pending.work_844 = base->fields[11];
    pending.work_894 = definition->fields[0];
    pending.status_valid = 0;
    *enemy = pending;
    *steps = level_steps;
    return 1;
}

int cg_battle_enemy_guardian_base(cg_battle_enemy *enemy, const cg_guild_guardian *guardian,
                                    const cg_battle_guild_source *source,
                                    const cg_character_pet_source_context *context,
                                    uint32_t (*random)(void *context), void *random_context)
{
    cg_battle_enemy pending;
    const cg_enemy *definition;
    const cg_enemy_base *base;
    const char *name;
    cg_enemy_initial_attributes initial;
    uint64_t product;
    uint32_t allocation;
    int32_t level;
    int growth;
    int bonus[10];
    int sequence = 0;
    int i;

    if (enemy == NULL || source == NULL || context == NULL || context->enemies == NULL ||
        context->enemies->entries == NULL || context->bases == NULL || context->bases->entries == NULL ||
        source->enemy_index < 0 || (size_t)source->enemy_index >= context->enemies->count ||
        context->random == NULL || random == NULL ||
        (context->identity == NULL && context->identity_generator == NULL)) return 0;
    definition = &context->enemies->entries[source->enemy_index];
    if (definition->base_index < 0 || (size_t)definition->base_index >= context->bases->count) return 0;
    base = &context->bases->entries[definition->base_index];
    name = guardian == NULL ? base->name : guardian->name;
    if (memchr(name, '\0', guardian == NULL ? sizeof(base->name) : sizeof(guardian->name)) == NULL) return 0;
    pending = *enemy;
    level = source->minimum_level;
    if (guardian == NULL) {
        if (source->minimum_level > source->maximum_level) return 0;
        level = draw_level(context, source->minimum_level, source->maximum_level);
        if (level < source->minimum_level || level > source->maximum_level) return 0;
    }
    growth = context->random(context->random_context, 5, 10);
    if (!cg_enemy_generate_allocation(context->maximum_drop, context->shuffle, context->random,
                                        context->random_context, &allocation)) return 0;
    if (context->identity != NULL) {
        if (!context->identity(context->identity_context, pending.extra)) return 0;
    }
    else if (!cg_character_identity_generate(context->identity_generator, pending.extra)) return 0;
    if (memchr(pending.extra, '\0', sizeof(pending.extra)) == NULL) return 0;
    for (i = 0; i < 10; ++i) {
        do {
            product = (uint64_t)random(random_context) * 5u;
        } while ((uint32_t)product == 0);
        bonus[i] = (int)(product >> 32);
    }
    if (!cg_enemy_calculate_guardian_attributes(base, signed_value((uint32_t)level - 1u), growth,
            allocation, bonus, context->maximum_allocation, &initial)) return 0;
    pending.state.integers[0] = 70;
    pending.state.integers[1] = pending.state.integers[2] = base->fields[29];
    pending.state.integers[8] = level;
    for (i = 0; i < 5; ++i) pending.state.integers[11 + i] = initial.attributes[i];
    pending.state.integers[17] = base->fields[3];
    for (i = 0; i < 10; ++i) pending.state.integers[18 + i] = base->fields[14 + i];
    pending.state.integers[28] = base->fields[26];
    pending.state.integers[29] = base->fields[27];
    pending.state.integers[30] = base->fields[12];
    pending.state.integers[31] = base->fields[13];
    pending.state.integers[45] = initial.packed_allocation;
    pending.state.integers[50] = base->fields[9];
    pending.state.integers[51] = 0;
    pending.state.integers[52] = base->fields[28];
    pending.state.integers[54] = base->fields[24];
    pending.state.integers[56] = initial.rank;
    pending.state.integers[57] = base->fields[25];
    pending.state.integers[58] = base->fields[0];
    strcpy(pending.state.name, name);
    memcpy(pending.allocation, initial.allocation, sizeof(pending.allocation));
    for (i = 0; i < 10; ++i) {
        pending.skills[i] = base->fields[35 + i];
        if (pending.skills[i] != -1) pending.skill_sequences[i] = sequence++;
    }
    pending.work_844 = base->fields[11];
    pending.status_valid = 0;
    *enemy = pending;
    return 1;
}

typedef struct {
    cg_battle_enemy *enemy;
    cg_item_pool *items;
    const cg_character_item_factory *factory;
    uint32_t current_time;
} enemy_drop_context;

static void emit_drop(void *context, int slot, int item_id)
{
    enemy_drop_context *drop = context;
    int number = cg_item_pool_generate(drop->items, drop->factory, item_id, drop->current_time);

    cg_item_pool_attach(drop->items, drop->enemy->number, drop->enemy->items, 28, slot, number, NULL, 0);
    if (slot == 23) cg_item_pool_set_owner(drop->items, number, drop->enemy->number);
    cg_item_pool_set_object(drop->items, number, -1);
}

int cg_battle_enemy_populate_drops(cg_battle_enemy *enemy, const cg_enemy *definition, int enemy_index,
                                    cg_item_pool *items, const cg_character_item_factory *factory,
                                    uint32_t current_time, cg_enemy_ai_random random, void *random_context)
{
    enemy_drop_context context;

    if (enemy == NULL || enemy->number < 0 || enemy->state.integers[0] != 2 ||
        items == NULL || factory == NULL) return 0;
    context.enemy = enemy;
    context.items = items;
    context.factory = factory;
    context.current_time = current_time;
    return cg_battle_enemy_generate_drops(definition, enemy_index, random, random_context, emit_drop, &context);
}

int cg_battle_enemy_generate_drops(const cg_enemy *definition, int enemy_index,
                                    cg_enemy_ai_random random, void *random_context,
                                    void (*emit)(void *context, int slot, int item_id), void *context)
{
    int32_t cumulative[5] = {0};
    int32_t items[5] = {-1, -1, -1, -1, -1};
    int32_t total = 0;
    int32_t rate;
    int draw;
    int i;

    if (definition == NULL) return 0;
    if (enemy_index < 0) return 1;
    if (random == NULL || emit == NULL) return 0;
    for (i = 0; i < 10; ++i) {
        if (definition->fields[21 + i] == 0) continue;
        rate = signed_value((uint32_t)definition->fields[21 + i] * 10000u);
        draw = random(random_context, 0, 999999);
        if (draw < 0 || draw > 999999) return 0;
        if (draw < rate) emit(context, 8 + i, definition->fields[11 + i]);
    }
    for (i = 0; i < 5; ++i) {
        if (definition->fields[36 + i] == 0) continue;
        rate = signed_value((uint32_t)definition->fields[36 + i] * 1000u);
        items[i] = definition->fields[31 + i];
        total = signed_value((uint32_t)total + (uint32_t)rate);
        cumulative[i] = total;
    }
    if (total > 999999) {
        double scale = 999999.9 / (double)total;

        for (i = 0; i < 5; ++i) cumulative[i] = (int32_t)((double)cumulative[i] * scale);
    }
    draw = random(random_context, 0, 999999);
    if (draw < 0 || draw > 999999) return 0;
    if (draw <= total) {
        for (i = 0; i < 5; ++i) {
            if (draw <= cumulative[i]) {
                emit(context, 23, items[i]);
                break;
            }
        }
    }
    return 1;
}

int cg_battle_enemy_action_speed(void *context, int number, int secondary, int mode,
                                    const cg_battle_effects *effects, int32_t *speed)
{
    const cg_battle_enemy_speed_access *access = context;
    const cg_battle_actor_speed_context *options;
    cg_battle_enemy *enemy;
    cg_battle_speed_actor actor = {0};
    const cg_tech_record *tech;
    const char *marker;
    int index;
    int adjustment;

    if (access == NULL || access->speed == NULL || speed == NULL || secondary < 0 || secondary > 1) return 0;
    options = access->speed;
    enemy = cg_battle_enemy_get(access->store, number);
    if (enemy == NULL || !enemy->status_valid || options->techs == NULL ||
        (options->techs->count != 0 && options->techs->entries == NULL)) return 0;
    actor.action[0] = enemy->actor.action[0];
    actor.action[1] = enemy->actor.action[1];
    actor.agility = enemy->status.values[4];
    actor.luck = enemy->status.luck;
    actor.hp = enemy->state.integers[9];
    actor.fp = enemy->state.integers[10];
    actor.maximum_hp = enemy->status.values[0];
    actor.maximum_fp = enemy->status.values[1];
    actor.effects = effects;
    if (actor.action[0] != 9 && actor.action[0] != 6 && actor.action[0] != 3 && actor.action[0] != 4) {
        index = cg_tech_find_index(options->techs, enemy->actor.tech[secondary]);
        if (index >= 0) {
            tech = options->techs->entries + index;
            if (memchr(tech->text[2], '\0', sizeof(tech->text[2])) == NULL) return 0;
            marker = strstr((const char *)tech->text[2], "AS:");
            if (marker != NULL) {
                if (sscanf(marker + 3, "%d", &adjustment) != 1) return 0;
                actor.tech_speed[secondary] = adjustment;
            }
        }
    }
    return cg_battle_action_speed(&actor, secondary, mode, options->threshold, options->excess_rate,
                                    options->random, options->random_context, speed);
}

int cg_battle_enemy_skill_modifiers(cg_battle_enemy_store *store, int number,
                                    const cg_battle_skill_context *context, int *attacks)
{
    cg_battle_enemy *enemy = cg_battle_enemy_get(store, number);
    cg_battle_modifier_actor actor;

    if (enemy == NULL || !enemy->status_valid) return 0;
    actor.action = enemy->actor.action[0];
    actor.tech = enemy->actor.tech[0];
    memcpy(actor.values, enemy->status.values, sizeof(actor.values));
    actor.critical = enemy->details.fields[1];
    memcpy(actor.modifiers, enemy->modifiers, sizeof(actor.modifiers));
    if (!cg_battle_skill_modifiers(&actor, NULL, context, attacks)) return 0;
    memcpy(enemy->status.values, actor.values, sizeof(actor.values));
    enemy->details.fields[1] = actor.critical;
    memcpy(enemy->modifiers, actor.modifiers, sizeof(actor.modifiers));
    return 1;
}

int cg_battle_enemy_recalculate(cg_battle_enemy *enemy, const cg_character_stat_tables *tables)
{
    static const size_t columns[10] = {28, 29, 30, 31, 22, 23, 24, 25, 26, 27};
    cg_battle_enemy pending;
    size_t i;

    if (enemy == NULL || tables == NULL ||
        (enemy->state.integers[0] != 2 && enemy->state.integers[0] != 70)) return 0;
    pending = *enemy;
    if (!cg_character_login_calculate_base(&pending.state, &pending.state, 0, 0, tables,
                                            pending.status.attributes, pending.status.values)) return 0;
    memset(pending.modifiers, 0, sizeof(pending.modifiers));
    pending.status.power = pending.state.integers[57];
    pending.status.dex = pending.state.integers[58];
    pending.status.intelligence = pending.state.integers[59];
    pending.status.charm = pending.state.integers[60];
    pending.status.fame = pending.state.integers[61];
    pending.status.luck = pending.state.integers[16];
    for (i = 0; i < 4; ++i) pending.status.elements[i] = pending.state.integers[18 + i];
    memcpy(pending.work_6c4, pending.status.elements, sizeof(pending.work_6c4));
    for (i = 0; i < 10; ++i) pending.details.fields[i] = pending.state.integers[columns[i]];
    pending.details.fields[10] = pending.state.integers[17];
    if (pending.status.values[6] < 0) pending.status.values[6] = 0;
    if (pending.state.integers[9] > pending.status.values[0])
        pending.state.integers[9] = pending.status.values[0];
    if (pending.state.integers[10] > pending.status.values[1])
        pending.state.integers[10] = pending.status.values[1];
    if (!cg_character_status_injury(pending.state.integers[38], &pending.status, &pending.details)) return 0;
    pending.status_valid = 1;
    *enemy = pending;
    return 1;
}

int cg_battle_enemy_set_experience(cg_battle_enemy *enemy, const cg_enemy *definition,
                                    const cg_enemy_base *base, int32_t steps,
                                    cg_enemy_ai_random random, void *random_context)
{
    static const int32_t experience[100] = {
        7, 13, 20, 27, 33, 40, 47, 53, 60, 67,
        80, 93, 113, 133, 153, 173, 193, 213, 240, 267,
        293, 320, 353, 387, 420, 453, 487, 520, 560, 600,
        640, 680, 727, 773, 820, 867, 913, 960, 1013, 1067,
        1120, 1173, 1233, 1293, 1353, 1413, 1473, 1533, 1600, 1667,
        1733, 1800, 1873, 1947, 2020, 2093, 2167, 2240, 2320, 2400,
        2480, 2560, 2647, 2733, 2820, 2907, 2993, 3080, 3173, 3267,
        3360, 3453, 3553, 3653, 3753, 3853, 3953, 4053, 4160, 4267,
        4373, 4480, 4593, 4707, 4820, 4933, 5047, 5160, 5280, 5400,
        5520, 5640, 5767, 5893, 6020, 6147, 6273, 6400, 6533, 6667
    };
    int draw;
    int32_t amount = 0;
    volatile float rate;
    volatile float value;
    volatile float scale;

    if (enemy == NULL || definition == NULL || base == NULL || enemy->state.integers[0] != 2) return 0;
    enemy->state.integers[48] = definition->fields[8];
    if (definition->fields[8] > 0) return 1;
    if (definition->fields[7] != -1) {
        enemy->state.integers[41] = definition->fields[7];
        return 1;
    }
    if (steps >= 0) {
        if (random == NULL) return 0;
        rate = (float)base->fields[30];
        if (rate < 0.0f) rate = 100.0f;
        draw = random(random_context, 90, 110);
        if (draw < 90 || draw > 110) return 0;
        value = (float)draw / 100.0f;
        value = value * (float)(steps < 100 ? experience[steps] : 6667);
        scale = rate / 100.0f;
        value = value * scale;
        amount = value >= -2147483648.0 && value < 2147483648.0 ? (int32_t)value : INT32_MIN;
        if (amount < 1) amount = 1;
    }
    enemy->state.integers[41] = amount;
    return 1;
}

int cg_battle_enemy_apply_definition(cg_battle_enemy *enemy, const cg_enemy *definition,
                                    const cg_enemy_base *base)
{
    const char *begin;
    const char *end;
    char token[64];
    size_t length;
    uint32_t hp;

    if (enemy == NULL || definition == NULL || base == NULL || enemy->state.integers[0] != 2 ||
        !enemy->status_valid || memchr(definition->names[0], '\0', sizeof(definition->names[0])) == NULL ||
        memchr(definition->names[1], '\0', sizeof(definition->names[1])) == NULL) return 0;
    if ((uint32_t)definition->fields[9] - 1u < 7u) enemy->work_8b8 = definition->fields[9];
    enemy->state.integers[9] = enemy->status.values[0];
    enemy->state.integers[10] = enemy->status.values[1];
    enemy->work_838 = definition->fields[6];
    strcpy(enemy->work_854, definition->names[1]);
    enemy->work_828 = definition->fields[10];
    enemy->work_82c = definition->fields[42];
    enemy->work_830 = definition->fields[41];
    enemy->work_83c[0] = definition->fields[43];
    enemy->work_83c[1] = definition->fields[44];
    enemy->work_84c = 0;
    begin = strchr(definition->names[0], '|');
    if (begin != NULL) {
        ++begin;
        end = strchr(begin, '|');
        length = end == NULL ? strlen(begin) : (size_t)(end - begin);
        memcpy(token, begin, length);
        token[length] = '\0';
        enemy->work_84c = atoi(token);
        hp = (uint32_t)enemy->status.values[0] * 2u;
        enemy->status.values[0] = hp <= INT32_MAX ? (int32_t)hp : -1 - (int32_t)(UINT32_MAX - hp);
        enemy->state.integers[9] = enemy->status.values[0];
    }
    enemy->actor.command_count = definition->fields[45];
    enemy->work_834 = base->fields[10];
    return 1;
}

cg_battle_enemy *cg_battle_enemy_get(cg_battle_enemy_store *store, int number)
{
    size_t i;

    if (store == NULL || number < 0 || (store->count != 0 && store->entries == NULL)) return NULL;
    if (store->available != NULL) {
        cg_battle_enemy *enemy = numbered_enemy(store, number);
        int kind;

        if (enemy == NULL || !enemy->active) return NULL;
        kind = enemy->state.integers[0];
        return kind != 0 && kind != 1 && kind != 3 ? enemy : NULL;
    }
    for (i = 0; i < store->count; ++i) {
        cg_battle_enemy *enemy = store->entries + i;
        int kind = enemy->state.integers[0];

        if (enemy->active && enemy->number == number && kind != 0 && kind != 1 && kind != 3) return enemy;
    }
    return NULL;
}

int cg_battle_enemy_character_read(void *context, int number, cg_battle_character_view *out)
{
    cg_battle_enemy *enemy = cg_battle_enemy_get(context, number);
    cg_battle_character_view pending = {0};

    if (enemy == NULL || out == NULL) return 0;
    pending.kind = enemy->state.integers[0];
    pending.rider = pending.mount = pending.owner = -1;
    pending.state = enemy->actor.state;
    pending.flags = enemy->state.data_flags;
    pending.hp = enemy->state.integers[9];
    pending.level = enemy->state.integers[8];
    pending.type_state = enemy->work_7f4;
    pending.luck = enemy->status.luck;
    pending.row = enemy->state.integers[247];
    *out = pending;
    return 1;
}

int cg_battle_enemy_fp_read(void *context, int number, int32_t *fp)
{
    cg_battle_enemy *enemy = cg_battle_enemy_get(context, number);

    if (enemy == NULL || fp == NULL ||
        (enemy->state.integers[0] != 2 && enemy->state.integers[0] != 70)) return 0;
    *fp = enemy->state.integers[10];
    return 1;
}

int cg_battle_enemy_actor_read(void *context, int number, cg_battle_actor_state *out)
{
    cg_battle_enemy *enemy = cg_battle_enemy_get(context, number);

    if (enemy == NULL || out == NULL) return 0;
    *out = enemy->actor;
    out->defeat_count = enemy->state.integers[36];
    out->death_count = enemy->state.integers[34];
    return 1;
}

int cg_battle_enemy_actor_write(void *context, int number, const cg_battle_actor_state *state)
{
    cg_battle_enemy *enemy = cg_battle_enemy_get(context, number);

    if (enemy == NULL || state == NULL) return 0;
    enemy->actor = *state;
    enemy->state.integers[36] = state->defeat_count;
    enemy->state.integers[34] = state->death_count;
    return 1;
}

uint32_t cg_battle_enemy_type_mask(void *context, int type)
{
    cg_battle_enemy_store *store = context;

    return store == NULL || store->type_mask == NULL ? 0 : store->type_mask(store->context, type);
}

int cg_battle_enemy_ai_read(void *context, int number, cg_battle_ai_actor *out)
{
    static const int styles[6] = {1, 2, 4, 3, 6, 5};
    cg_battle_enemy_store *store = context;
    cg_battle_enemy *enemy = cg_battle_enemy_get(store, number);
    cg_battle_ai_actor pending = {0};

    if (enemy == NULL || out == NULL || !enemy->status_valid || store->type_mask == NULL) return 0;
    pending.self.hp = enemy->state.integers[9];
    pending.self.fp = enemy->state.integers[10];
    pending.self.maximum_hp = enemy->status.values[0];
    pending.self.maximum_fp = enemy->status.values[1];
    pending.image = enemy->state.integers[1];
    pending.ai_id = enemy->work_838;
    /* Native 0x848 stores the talk ID for enemies. */
    pending.talk_id = enemy->actor.command_count;
    pending.previous_rule = enemy->work_850;
    pending.two_actions = enemy->work_82c;
    pending.weapon_type = -1;
    if (enemy->state.integers[0] == 2) {
        pending.weapon_type = 0;
        if ((uint32_t)enemy->work_8b8 - 2u < 6u) pending.weapon_type = styles[enemy->work_8b8 - 2];
    }
    pending.weapon_flags = cg_battle_enemy_type_mask(store, pending.weapon_type);
    memcpy(pending.name, enemy->state.name, 32);
    *out = pending;
    return 1;
}

int cg_battle_enemy_rule_selected(void *context, int number, int rule)
{
    cg_battle_enemy *enemy = cg_battle_enemy_get(context, number);

    if (enemy == NULL || rule < -1 || rule > 9) return 0;
    enemy->work_850 = rule;
    return 1;
}

int cg_battle_enemy_status_read(void *context, int number, cg_battle_status_actor *out)
{
    cg_battle_enemy *enemy = cg_battle_enemy_get(context, number);
    cg_battle_status_actor pending = {0};

    if (enemy == NULL || out == NULL || !enemy->status_valid) return 0;
    pending.number = number;
    pending.kind = enemy->state.integers[0];
    pending.type_state = enemy->work_7f4;
    pending.treatment = enemy->work_7fc;
    pending.hp = enemy->state.integers[9];
    pending.fp = enemy->state.integers[10];
    pending.maximum_hp = enemy->status.values[0];
    pending.maximum_fp = enemy->status.values[1];
    pending.recovery = enemy->status.values[6];
    memcpy(pending.attributes, enemy->status.attributes, sizeof(pending.attributes));
    *out = pending;
    return 1;
}

int cg_battle_enemy_status_application_read(cg_battle_enemy_store *store,
                                            const cg_enemy_ai_table *tactics, int number,
                                            cg_battle_status_application_actor *out)
{
    cg_battle_enemy *enemy = cg_battle_enemy_get(store, number);
    cg_battle_status_application_actor pending = {0};
    int index;

    if (enemy == NULL || out == NULL || !enemy->status_valid ||
        (tactics != NULL && tactics->count != 0 && tactics->entries == NULL)) return 0;
    pending.number = number;
    pending.kind = enemy->state.integers[0];
    pending.rider = pending.slot = -1;
    pending.techs = enemy->skills;
    memcpy(pending.resistance, enemy->details.fields + 4, sizeof(pending.resistance));
    index = tactics == NULL ? -1 : cg_enemy_ai_find_index(tactics, enemy->work_838);
    if (index >= 0) pending.tactics = tactics->entries + index;
    *out = pending;
    return 1;
}

int cg_battle_enemy_status_write(void *context, const cg_battle_status_actor *actor)
{
    cg_battle_enemy *enemy;

    if (actor == NULL) return 0;
    enemy = cg_battle_enemy_get(context, actor->number);
    if (enemy == NULL || actor->kind != enemy->state.integers[0] || actor->riding) return 0;
    enemy->state.integers[9] = actor->hp;
    enemy->state.integers[10] = actor->fp;
    return 1;
}

int cg_battle_enemy_magic_read(cg_battle_enemy_store *store, int number,
                                const cg_battle_magic_parameters *parameters,
                                const cg_battle_effects *effects, cg_battle_magic_actor *out)
{
    cg_battle_enemy *enemy = cg_battle_enemy_get(store, number);
    cg_battle_magic_actor pending = {0};

    if (enemy == NULL || !enemy->status_valid || parameters == NULL || out == NULL) return 0;
    pending.number = number;
    pending.kind = enemy->state.integers[0];
    pending.tribe = enemy->state.integers[17];
    pending.effective_tribe = enemy->details.fields[10];
    pending.action = enemy->actor.action[0];
    pending.default_pet = enemy->state.integers[64];
    pending.critical = enemy->details.fields[0];
    pending.critical_bonus = enemy->modifiers[4];
    pending.luck = enemy->status.luck;
    pending.spirit = enemy->status.values[5];
    pending.treatment = enemy->work_7fc;
    pending.effects = effects;
    pending.elements.reverse = effects == NULL ? 0 : effects->reverse_count;
    pending.elements.type_state = enemy->work_7f4;
    pending.elements.treated_element = enemy->work_800;
    pending.elements.treatment = enemy->work_7fc;
    pending.elements.treatment_rate = 100;
    memcpy(pending.elements.values, enemy->status.elements, sizeof(pending.elements.values));
    pending.power = cg_battle_magic_power(parameters, enemy->status.values[5], enemy->modifiers[3], effects);
    pending.defense = cg_battle_magic_defense(enemy->status.values[3], enemy->modifiers[1], effects);
    *out = pending;
    return 1;
}

uint32_t cg_battle_enemy_equipment_flags(const cg_battle_enemy *enemy, cg_item_pool *items)
{
    const cg_character_inventory_entry *item;
    uint32_t flags = 0;
    int slot;

    if (enemy == NULL || items == NULL) return 0;
    for (slot = 0; slot < 8; ++slot) {
        item = cg_item_pool_get(items, enemy->items[slot]);
        if (item == NULL || item->item.fields[63] == 0 || item->runtime_enabled == 0 ||
            item->item.fields[45] != 13) continue;
        flags |= UINT32_C(1) << ((uint32_t)item->item.fields[46] & 31u);
    }
    return flags;
}

int cg_battle_enemy_strike_read(cg_battle_enemy_store *store, cg_item_pool *items, int number,
                                cg_battle_entry *entry, const cg_battle_effects *effects,
                                const cg_tech_table *techs, cg_battle_strike_actor *out)
{
    cg_battle_enemy *enemy = cg_battle_enemy_get(store, number);
    cg_battle_strike_actor pending = {0};

    if (enemy == NULL || !enemy->status_valid || items == NULL || techs == NULL || out == NULL) return 0;
    pending.damage.weapon_type = out->damage.weapon_type;
    pending.weapon_type_flags = out->weapon_type_flags;
    pending.weapon_class = out->weapon_class;
    pending.weapon_class_flags = out->weapon_class_flags;
    pending.number = number;
    pending.entry = entry;
    pending.damage.kind = enemy->state.integers[0];
    pending.damage.tribe = enemy->state.integers[17];
    pending.damage.job = enemy->state.integers[50];
    pending.damage.action = enemy->actor.action[0];
    pending.damage.attack = enemy->status.values[2];
    pending.damage.defense = enemy->status.values[3];
    pending.damage.attack_bonus = enemy->modifiers[0];
    pending.damage.defense_bonus = enemy->modifiers[1];
    pending.damage.weapon_mask_80 = (pending.weapon_type_flags & UINT32_C(0x80)) != 0;
    pending.damage.effects = effects;
    pending.damage.elements.reverse = effects == NULL ? 0 : effects->reverse_count;
    pending.damage.elements.type_state = enemy->work_7f4;
    pending.damage.elements.treated_element = enemy->work_800;
    pending.damage.elements.treatment = enemy->work_7fc;
    pending.damage.elements.treatment_rate = 100;
    memcpy(pending.damage.elements.values, enemy->status.elements, sizeof(pending.damage.elements.values));
    pending.flags = enemy->actor.flags;
    pending.default_pet = enemy->state.integers[64];
    pending.tech_valid = cg_tech_find_index(techs, enemy->actor.tech[0]) >= 0;
    pending.treatment = enemy->work_7fc;
    pending.level = enemy->state.integers[8];
    pending.effective_tribe = enemy->details.fields[10];
    pending.agility = enemy->status.values[4];
    pending.luck = enemy->status.luck;
    pending.critical = enemy->details.fields[0];
    pending.accuracy = enemy->details.fields[2];
    pending.evasion = enemy->details.fields[3];
    pending.critical_bonus = enemy->modifiers[4];
    pending.accuracy_bonus = enemy->modifiers[5];
    pending.evasion_bonus = enemy->modifiers[6];
    pending.last_target = enemy->actor.last_target;
    pending.weapon_flags = cg_battle_enemy_equipment_flags(enemy, items);
    *out = pending;
    return 1;
}

int cg_battle_enemy_status_reflect(void *context, int number, cg_battle_entry *entry, int position,
                                    const cg_battle_status_context *status)
{
    cg_battle_status_actor actor;
    int result;

    if (!cg_battle_enemy_status_read(context, number, &actor)) return -1;
    result = cg_battle_status_reflect(&actor, entry, entry, position, status);
    if (!cg_battle_enemy_status_write(context, &actor)) return -1;
    return result;
}

int cg_battle_enemy_hit_read(cg_battle_enemy_store *store, int number, int ranged, uint32_t weapon_flags,
                            cg_battle_effects *effects, cg_battle_hit_actor *out)
{
    cg_battle_enemy *enemy = cg_battle_enemy_get(store, number);
    cg_battle_hit_actor pending = {0};

    if (enemy == NULL || out == NULL || !enemy->status_valid) return 0;
    pending.number = number;
    pending.kind = enemy->state.integers[0];
    pending.action = enemy->actor.action[0];
    pending.type_state = enemy->work_7f4;
    pending.ranged = ranged;
    pending.weapon_flags = weapon_flags;
    pending.hp = enemy->state.integers[9];
    pending.maximum_hp = enemy->status.values[0];
    pending.damage_count = enemy->state.integers[35];
    pending.overkill = enemy->actor.overkill;
    pending.flags = enemy->actor.flags;
    pending.effects = effects;
    *out = pending;
    return 1;
}

void cg_battle_enemy_hit_synchronize(void *context, cg_battle_hit_actor *actor)
{
    cg_battle_enemy *enemy;

    if (actor == NULL) return;
    enemy = cg_battle_enemy_get(context, actor->number);
    if (enemy != NULL && actor->kind == enemy->state.integers[0]) enemy->state.integers[9] = actor->hp;
}

int cg_battle_enemy_hit_write(cg_battle_enemy_store *store, const cg_battle_hit_actor *actor)
{
    cg_battle_enemy *enemy;

    if (actor == NULL) return 0;
    enemy = cg_battle_enemy_get(store, actor->number);
    if (enemy == NULL || actor->kind != enemy->state.integers[0]) return 0;
    enemy->state.integers[9] = actor->hp;
    enemy->state.integers[35] = actor->damage_count;
    enemy->actor.overkill = actor->overkill;
    return 1;
}

int cg_battle_enemy_injury_read(void *context, int number, cg_battle_injury_actor *out)
{
    cg_battle_enemy *enemy = cg_battle_enemy_get(context, number);
    cg_battle_injury_actor pending = {0};

    if (enemy == NULL || out == NULL || !enemy->status_valid) return 0;
    pending.number = number;
    pending.kind = enemy->state.integers[0];
    pending.level = enemy->state.integers[8];
    pending.injury = enemy->state.integers[38];
    pending.flags = enemy->actor.flags;
    pending.dirty = enemy->work_814;
    memcpy(pending.attributes, enemy->status.attributes, sizeof(pending.attributes));
    memcpy(pending.name, enemy->state.name, 32);
    *out = pending;
    return 1;
}

int cg_battle_enemy_injury_write(void *context, const cg_battle_injury_actor *actor)
{
    cg_battle_enemy *enemy;

    if (actor == NULL) return 0;
    enemy = cg_battle_enemy_get(context, actor->number);
    if (enemy == NULL || actor->kind != enemy->state.integers[0]) return 0;
    enemy->state.integers[38] = actor->injury;
    enemy->actor.flags = actor->flags;
    enemy->work_814 = actor->dirty;
    return 1;
}

int cg_battle_enemy_bind_injury(cg_battle_enemy_store *store, cg_battle_injury_context *injury)
{
    if (store == NULL || injury == NULL || injury->characters == NULL ||
        (store->count != 0 && store->entries == NULL) ||
        injury->characters->other != cg_battle_enemy_character_read ||
        injury->characters->context != store ||
        (injury->context != NULL && injury->context != store)) return 0;
    injury->other_read = cg_battle_enemy_injury_read;
    injury->other_write = cg_battle_enemy_injury_write;
    injury->context = store;
    return 1;
}

int cg_battle_enemy_bind(cg_battle_enemy_store *store, cg_battle_character_access *characters,
                        cg_battle_actor_access *actors, cg_battle_ai_context *ai)
{
    size_t first_number;

    if (store == NULL || characters == NULL || actors == NULL || ai == NULL || store->type_mask == NULL ||
        (store->count != 0 && store->entries == NULL) || characters->characters != actors->characters) return 0;
    first_number = cg_character_pool_pet_number_base(characters->characters) +
                        cg_character_pool_pet_capacity(characters->characters);
    if (first_number < cg_character_pool_capacity(characters->characters)) {
        first_number = cg_character_pool_capacity(characters->characters);
    }
    if (store->shared_characters != NULL) {
        if (store->shared_characters != characters->characters ||
            store->count != cg_character_pool_other_capacity(characters->characters)) return 0;
        first_number = cg_character_pool_other_number_base(characters->characters);
    }
    if (store->available != NULL &&
        (cg_character_pool_pet_capacity(characters->characters) == 0 ||
         (size_t)store->first_number != first_number)) return 0;
    characters->other = cg_battle_enemy_character_read;
    characters->context = store;
    actors->read = cg_battle_enemy_actor_read;
    actors->write = cg_battle_enemy_actor_write;
    actors->context = store;
    ai->characters = characters;
    ai->actors = actors;
    ai->type_mask = cg_battle_enemy_type_mask;
    ai->other = cg_battle_enemy_ai_read;
    ai->rule_selected = cg_battle_enemy_rule_selected;
    ai->context = store;
    return 1;
}
