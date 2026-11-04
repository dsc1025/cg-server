#include "battle_guild.h"

#include <limits.h>

int cg_battle_guild_item_charge(cg_battle_runtime *battle, int position,
                                  int (*random)(void *context, int low, int high), void *random_context)
{
    cg_battle_guild_entry *entry;
    int rooms[3];
    int count = 0;
    int room;
    int draw;

    if (battle == NULL || position < 0 || position >= 20) return -1;
    entry = &battle->guild_entries[position / 10][position % 5];
    for (room = 0; room < 3; ++room) {
        if (entry->values[room] >= 0) rooms[count++] = room;
    }
    if (count == 0) {
        if (entry->values[3] >= 0) entry->values[3] = 0x3200;
        return 1;
    }
    draw = 0;
    if (count > 1) {
        if (random == NULL) return -1;
        draw = random(random_context, 0, count - 1);
        if (draw < 0 || draw >= count) return -1;
    }
    entry->values[rooms[draw]] = 0x3200;
    return 1;
}

int cg_battle_guild_resolve_source(const cg_guild_guardian *guardian,
                                     const cg_battle_guild_source_context *context, cg_battle_guild_source *result)
{
    static const int32_t defaults[6][3] = {
        {305600, 50, 50}, {305601, 10, 10}, {305602, 50, 60},
        {305603, 50, 60}, {305604, 50, 60}, {305605, 50, 60}
    };
    cg_battle_guild_source pending = {0};
    uint64_t product;
    uint32_t raw;
    int32_t value;
    int id;
    int index;

    if (context == NULL || context->enemies == NULL || result == NULL ||
        (context->enemies->count != 0 && context->enemies->entries == NULL)) return -1;
    if (guardian == NULL) {
        if (context->random == NULL) return -1;
        do {
            product = (uint64_t)context->random(context->random_context) * 100u;
        } while ((uint32_t)product < 0x60u);
        value = (int32_t)(product >> 32);
        index = value < 10 ? 0 : value < 20 ? 1 : value < 40 ? 2 : value < 60 ? 3 : value < 80 ? 4 : 5;
        pending.default_index = index;
        id = defaults[index][0];
        pending.minimum_level = defaults[index][1];
        pending.maximum_level = defaults[index][2];
    } else {
        if (context->definitions == NULL || context->ranks == NULL ||
            context->definitions->entries == NULL || context->ranks->entries == NULL ||
            guardian->fields[0] < 0 || (size_t)guardian->fields[0] >= context->definitions->count ||
            guardian->fields[1] < 0 || (size_t)guardian->fields[1] >= context->ranks->count) return -1;
        id = context->definitions->entries[guardian->fields[0]].fields[4];
        pending.rank = &context->ranks->entries[guardian->fields[1]];
        value = 25;
        if (pending.rank->fields[2] > 0) {
            raw = (uint32_t)pending.rank->fields[1] * (uint32_t)guardian->fields[7];
            value = raw <= INT32_MAX ? (int32_t)raw : -1 - (int32_t)(UINT32_MAX - raw);
            value /= pending.rank->fields[2];
        }
        pending.minimum_level = pending.maximum_level = value;
    }
    if (id < 0) return -1;
    pending.enemy_index = cg_enemy_find_index((void *)context->enemies, id);
    if (pending.enemy_index < 0) return -1;
    *result = pending;
    return 1;
}

int cg_battle_guild_select(int side, const cg_battle_guild_context *context,
                              uint32_t (*random)(void *context), void *random_context,
                              cg_battle_guild_selection *result)
{
    int candidates[20];
    cg_battle_guild_entry *entry;
    uint64_t product;
    uint32_t count = 0;
    uint32_t low;
    uint32_t index = 0;
    int selected;
    int slot;
    int type;
    int i;

    if (context == NULL || context->battle == NULL || side < 0 || side > 1 || result == NULL) return -1;
    result->slot = result->room = -1;
    result->guardian = NULL;
    if ((context->battle->skill_flags & UINT32_C(0x10)) == 0) return 0;
    if (random == NULL) return -1;
    for (slot = 0; slot < 5; ++slot) {
        entry = &context->battle->guild_entries[side][slot];
        for (type = 0; type < 4; ++type) {
            do {
                product = (uint64_t)random(random_context) * UINT32_C(0x3200);
            } while ((uint32_t)product < UINT32_C(0x1000));
            if ((int32_t)(product >> 32) < entry->values[type]) candidates[count++] = slot * 4 + type;
        }
    }
    if (count == 0) return 0;
    if (count != 1) {
        do {
            product = (uint64_t)random(random_context) * count;
            low = (uint32_t)product;
        } while (low < (uint32_t)(0u - count) % count);
        index = (uint32_t)(product >> 32);
    }
    selected = candidates[index];
    slot = selected / 4;
    type = selected % 4;
    if (type != 3) {
        entry = &context->battle->guild_entries[side][slot];
        if (entry->guild == NULL) return 0;
        for (i = 0; i < 3; ++i) {
            if (entry->guild->guardians[i].display_slot == type + 1) {
                result->guardian = &entry->guild->guardians[i];
                break;
            }
        }
        if (result->guardian == NULL) return 0;
    }
    result->slot = slot;
    result->room = type;
    return 1;
}

int cg_battle_guild_place(int side, int number, const cg_battle_guild_selection *selection,
                             const cg_battle_guild_context *context)
{
    cg_battle_character_view view;
    cg_battle_entry *entry;
    int position;

    if (context == NULL || context->battle == NULL || context->characters == NULL ||
        side < 0 || side > 1 || selection == NULL || selection->slot < 0 || selection->slot >= 5 ||
        selection->room < 0 || selection->room > 3 ||
        cg_battle_character_read(context->characters, number, &view) != 1 || view.kind != 70) return -1;
    entry = &context->battle->roster.entries[side][10];
    if (cg_battle_character_read(context->characters, entry->character, &view) == 1) return -1;
    position = side * 10 + selection->slot;
    if (cg_battle_character_read(context->characters,
            context->battle->roster.entries[side][selection->slot].character, &view) != 1 || view.kind != 1) position += 5;
    cg_battle_entry_reset(entry);
    entry->character = number;
    entry->fields[0] = position;
    return 1;
}

int cg_battle_guild_consume(int side, const cg_battle_guild_selection *selection,
                               const cg_battle_guild_context *context)
{
    cg_battle_guild_entry *entry;
    cg_guild *guild;
    int slot;

    if (context == NULL || context->battle == NULL || side < 0 || side > 1 || selection == NULL ||
        selection->slot < 0 || selection->slot >= 5 || selection->room < 0 || selection->room > 3) return -1;
    entry = &context->battle->guild_entries[side][selection->slot];
    if (selection->room == 3) entry->values[3] = 0;
    else {
        guild = entry->guild;
        if (guild == NULL) return -1;
        for (slot = 0; slot < 5; ++slot) {
            entry = &context->battle->guild_entries[side][slot];
            if (entry->guild == guild) entry->values[selection->room] = -1;
        }
    }
    return 1;
}

int cg_battle_guild_leave(cg_battle_runtime *battle, int side, int slot)
{
    cg_battle_guild_entry *entry;
    int i;

    if (battle == NULL || side < 0 || side > 1 || slot < 0 || slot >= 10) return -1;
    entry = &battle->guild_entries[side][slot % 5];
    entry->guild = NULL;
    for (i = 0; i < 4; ++i) entry->values[i] = -1;
    return 1;
}

int cg_battle_guild_enter(int number, int side, int slot, const cg_battle_guild_context *context)
{
    cg_battle_guild_entry *entry;
    cg_character_runtime *owner;
    cg_guild_guardian *guardian;
    cg_battle_character_view opponent;
    int32_t closeness;
    int blocked = 0;
    int i;
    int opponent_slot;

    if (context == NULL || context->battle == NULL || context->characters == NULL ||
        side < 0 || side > 1 || slot < 0 || slot >= 5) return -1;
    owner = cg_character_pool_get(context->characters->characters, number);
    if (owner == NULL || owner->state.integers[0] != 1) return -1;
    entry = &context->battle->guild_entries[side][slot];
    if ((context->battle->skill_flags & UINT32_C(0x10)) == 0) {
        for (i = 0; i < 4; ++i) entry->values[i] = -1;
        return 1;
    }
    if (context->guilds == NULL) return -1;
    entry->guild = cg_guild_find(context->guilds, owner->state.guild_id);
    for (i = 0; i < 3; ++i) {
        if (entry->guild == NULL || entry->guild->guardians[i].active != 1) {
            entry->values[i] = -1;
            continue;
        }
        guardian = &entry->guild->guardians[i];
        if (cg_guild_guardian_link(guardian, context->definitions) != 1) return -1;
        if (guardian->enemy_id == -1) {
            entry->values[i] = -1;
            continue;
        }
        if (context->battle->round < 2) entry->values[i] = 0;
        else if (context->battle->type != 2 && context->battle->side_kind[side ^ 1] == 1) {
            blocked = 0;
            for (opponent_slot = 0; opponent_slot < 10; ++opponent_slot) {
                if (cg_battle_character_read(context->characters,
                        context->battle->roster.entries[side ^ 1][opponent_slot].character, &opponent) == 1 &&
                    opponent.level == 1) {
                    blocked = 1;
                    break;
                }
            }
            if (blocked || entry->values[i] == -1) continue;
            if (guardian->type < 1 || guardian->type > 3) return -1;
            closeness = owner->state.guild_closeness[guardian->type - 1];
            if ((owner->other_flags & 1u) != 0) {
                if (entry->values[i] < 0x3200) entry->values[i] = 0x3200;
            }
            else {
                closeness /= 100;
                if (entry->values[i] < closeness) entry->values[i] = closeness;
                if (entry->values[i] < 0) entry->values[i] = 0;
            }
        }
    }
    if (context->battle->round < 2) entry->values[3] = 0;
    return 1;
}
