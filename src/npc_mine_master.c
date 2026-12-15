#include "npc_mine_master.h"
#include "utf8.h"

#include <stdlib.h>
#include <string.h>
#include <limits.h>

int cg_npc_mine_master_find_marker(const cg_npc_mine_master_config *config,
                                     const cg_map_objects *objects, cg_item_pool *items)
{
    const cg_map_object *object;
    size_t remaining;

    if (config == NULL || objects == NULL || items == NULL) return -1;
    object = cg_map_objects_first(objects, (unsigned)config->positions[1][0],
        config->positions[1][1], config->positions[1][2], config->positions[1][3]);
    remaining = cg_map_objects_capacity(objects);
    while (object != NULL && remaining != 0) {
        if (object->fields[0] == 2) {
            const cg_character_inventory_entry *item = cg_item_pool_get(items, object->fields[1]);

            if (item != NULL && item->item.fields[0] == 19111) return object->fields[1];
        }
        --remaining;
        object = object->next == SIZE_MAX || object->next > INT_MAX ? NULL :
                    cg_map_objects_get(objects, (int)object->next);
    }
    return -1;
}

static size_t copy_token(char *out, size_t capacity, const char *text, size_t length)
{
    size_t copied = 0;

    while (copied < length && copied < capacity - 1) {
        size_t width = cg_utf8_width(text[copied]);

        if (width == 0 || width > length - copied || width > capacity - 1 - copied) break;
        copied += width;
    }
    memcpy(out, text, copied);
    out[copied] = '\0';
    return copied;
}

static int32_t read_number(const char *text, size_t length)
{
    char token[128];
    long long value;

    copy_token(token, sizeof(token), text, length);
    value = strtoll(token, NULL, 10);
    if (value > INT32_MAX) return INT32_MAX;
    if (value < INT32_MIN) return INT32_MIN;
    return (int32_t)value;
}

int cg_npc_mine_master_parse(const char *argument, cg_npc_mine_master_config *out)
{
    cg_npc_mine_master_config pending = {0};
    const char *field = argument;

    if (argument == NULL || out == NULL) return 0;
    for (int i = 0; i < 4 && field != NULL; ++i) {
        const char *next = strchr(field, '|');
        char token[4096];
        const char *value = token;

        copy_token(token, sizeof(token), field, next == NULL ? strlen(field) : (size_t)(next - field));
        for (int j = 0; j < (i == 3 ? 1 : 4); ++j) {
            const char *comma = strchr(value, ',');
            int32_t number = read_number(value, comma == NULL ? strlen(value) : (size_t)(comma - value));

            if (i == 3) pending.mode = number;
            else pending.positions[i][j] = number;
            if (i == 0 && j == 3) pending.polling = 1;
            if (comma == NULL) break;
            value = comma + 1;
        }
        field = next == NULL ? NULL : next + 1;
    }
    if (pending.mode < 0 || pending.mode > 2) pending.mode = 0;
    *out = pending;
    return 1;
}
