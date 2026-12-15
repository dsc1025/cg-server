#include "npc_warp.h"
#include "utf8.h"

#include <stdlib.h>
#include <string.h>

static int32_t token_number(const char *start, size_t length)
{
    char text[128];
    size_t copied = 0;
    long long number;

    while (copied < length && copied < sizeof(text) - 1) {
        size_t width = cg_utf8_width(start[copied]);

        if (width == 0 || width > length - copied || width > sizeof(text) - 1 - copied) break;
        copied += width;
    }
    memcpy(text, start, copied);
    text[copied] = '\0';
    number = strtoll(text, NULL, 10);
    if (number > INT32_MAX) return INT32_MAX;
    if (number < INT32_MIN) return INT32_MIN;
    return (int32_t)number;
}

int cg_npc_warp_parse(const char *argument, cg_npc_warp_config *out)
{
    int32_t tokens[14] = {-1, -1, -1, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    cg_npc_warp_config pending = {0};

    if (argument == NULL || out == NULL) return 0;
    for (size_t i = 0; i < 14; ++i) {
        const char *end = strchr(argument, '|');
        size_t length = end == NULL ? strlen(argument) : (size_t)(end - argument);

        tokens[i] = token_number(argument, length);
        if (end == NULL) break;
        argument = end + 1;
    }
    memcpy(pending.fields, tokens, 4 * sizeof(*tokens));
    pending.fields[4] = tokens[12];
    if (tokens[5] > 0) {
        pending.fields[5] = tokens[5];
        pending.fields[6] = tokens[6] != 0;
        pending.fields[7] = tokens[7] != 0;
    }
    if (tokens[13] > 0) pending.fields[8] = tokens[13];
    if (tokens[4] >= 1 && tokens[4] <= 14) pending.fields[9] = tokens[4];
    memcpy(pending.fields + 10, tokens + 8, 4 * sizeof(*tokens));
    *out = pending;
    return 1;
}

int cg_npc_warp_can_enter(const cg_npc_warp_config *config, cg_character_pool *pool,
                            int number, int maximum_items)
{
    const cg_character_runtime *owner = cg_character_pool_get(pool, number);
    int members[5];
    int count;

    if (config == NULL || owner == NULL || owner->state.integers[0] != 1) return 0;
    if (config->fields[5] <= 0) return 1;
    count = cg_character_pool_party_members(pool, number, members);
    if (count < 1) return config->fields[6] == 1;
    for (int i = 0; i < count; ++i) {
        const cg_character_runtime *member = cg_character_pool_get(pool, members[i]);
        int found = 0;

        if (member == NULL) continue;
        for (int slot = 0; slot < maximum_items; ++slot) {
            const cg_character_inventory_entry *item = cg_character_pool_inventory_item(pool, members[i], 0, slot);

            if (item != NULL && item->item.fields[0] == config->fields[5]) {
                found = 1;
                break;
            }
        }
        if (found && config->fields[6] == 0) return 1;
        if (!found && config->fields[6] == 1) return 0;
    }
    return config->fields[6] == 1;
}

int cg_npc_warp_consume(const cg_npc_warp_config *config, cg_character_pool *pool,
                        int number, int maximum_items, int *slot, cg_character_inventory_entry *removed)
{
    const cg_character_runtime *owner = cg_character_pool_get(pool, number);

    if (slot == NULL || removed == NULL) return -1;
    *slot = -1;
    if (config == NULL || owner == NULL || owner->state.integers[0] != 1) return -1;
    if (config->fields[5] <= 0 || config->fields[7] == 0) return 0;
    for (int i = 0; i < maximum_items; ++i) {
        const cg_character_inventory_entry *item = cg_character_pool_inventory_item(pool, number, 0, i);

        if (item == NULL || item->item.fields[0] != config->fields[5]) continue;
        if (cg_character_pool_detach_inventory(pool, number, i, removed) != 1) return -1;
        *slot = i;
        if (removed->number > 0 && !cg_character_pool_release_item(pool, removed->number)) return -1;
        return 1;
    }
    return 0;
}

static void move_member(const cg_npc_warp_execution_context *context,
                        cg_character_runtime *member, const int32_t destination[4], int sound)
{
    int32_t original[4];

    memcpy(original, member->state.integers + 3, sizeof(original));
    if (sound > 0) context->sound(context->context, member, sound);
    if (!context->move(context->context, member, destination)) {
        context->move(context->context, member, original);
    }
}

int cg_npc_warp_execute(const cg_npc_warp_config *config, cg_character_pool *pool,
                        int number, const cg_npc_warp_execution_context *context)
{
    cg_character_runtime *owner = cg_character_pool_get(pool, number);
    cg_character_runtime *leader;
    int members[5];
    int count;
    int consume;
    int waive_followers = 0;
    int32_t destination[4];
    int result = 1;

    if (config == NULL || owner == NULL || owner->state.integers[0] != 1 ||
        context == NULL || context->move == NULL || context->finished == NULL ||
        (config->fields[8] > 0 && context->sound == NULL)) return 0;
    consume = config->fields[5] != 0 && config->fields[7] != 0;
    if (consume && context->consumed == NULL) return 0;
    count = cg_character_pool_party_members(pool, number, members);
    if (count < 1) {
        context->finished(context->context, owner);
        return 1;
    }
    leader = cg_character_pool_get(pool, members[0]);
    if (!cg_npc_warp_can_enter(config, pool, number, context->maximum_items)) {
        memcpy(destination, config->fields + 10, sizeof(destination));
        for (int i = 0; i < count; ++i) {
            cg_character_runtime *member = cg_character_pool_get(pool, members[i]);

            if (member == NULL) continue;
            if (config->fields[11] < 1) memcpy(destination, member->state.integers + 3, sizeof(destination));
            context->move(context->context, member, destination);
            if (i == 0 && config->fields[11] >= 1) {
                memcpy(destination, member->state.integers + 3, sizeof(destination));
            }
        }
        context->finished(context->context, owner);
        return 1;
    }
    memcpy(destination, config->fields, sizeof(destination));
    for (int i = 0; i < count; ++i) {
        cg_character_runtime *member = cg_character_pool_get(pool, members[i]);

        if (member == NULL) continue;
        if (consume && (i == 0 || !waive_followers)) {
            cg_character_inventory_entry removed;
            int slot;
            int consumed = cg_npc_warp_consume(config, pool, member->number,
                                                context->maximum_items, &slot, &removed);

            if (consumed < 0) {
                result = -1;
                break;
            }
            if (consumed == 0) continue;
            context->consumed(context->context, member, slot, &removed);
            waive_followers = config->fields[6] == 0;
        }
        move_member(context, member, destination, config->fields[8]);
        if (member == leader) memcpy(destination, member->state.integers + 3, sizeof(destination));
    }
    context->finished(context->context, owner);
    return result;
}

int cg_npc_warp_enabled(const cg_npc_warp_config *config, uint32_t current_time)
{
    uint32_t phase;
    uint32_t mask;

    if (config == NULL) return 0;
    if (config->fields[9] == 0) return 1;
    phase = (((current_time + UINT32_C(0xc517fa19)) % UINT32_C(0x278d00)) %
                UINT32_C(0x34bc0)) % UINT32_C(0x1c20);
    if ((phase / 300u - 19u < 5u) || phase < 1200u) mask = 8;
    else if (phase <= 2099u) mask = 1;
    else if (phase <= 4799u) mask = 2;
    else mask = 4;
    return ((uint32_t)config->fields[9] & mask) != 0;
}

int cg_npc_warp_expired(const cg_npc_warp_config *config, int32_t current_time)
{
    return config != NULL && config->fields[4] != 0 && config->fields[4] <= current_time;
}

int cg_npc_warp_validate(const cg_npc_warp_config *config, const cg_map_registry *maps)
{
    if (config == NULL || maps == NULL ||
        !cg_map_registry_contains(maps, (unsigned)config->fields[0], config->fields[1],
                                    config->fields[2], config->fields[3])) return 0;
    if (config->fields[11] != 0 &&
        !cg_map_registry_contains(maps, (unsigned)config->fields[10], config->fields[11],
                                    config->fields[12], config->fields[13])) return 0;
    return 1;
}
