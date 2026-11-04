#include "boss_npc_data.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void copy_name(unsigned char name[64], const char *text, int delimited)
{
    size_t length = strlen(text);
    size_t position = 0;

    if (length < 64 && !delimited) {
        memcpy(name, text, length + 1);
        return;
    }
    while (position < length && position < 63) {
        size_t width = (unsigned char)text[position] >= 0x80 ? 2 : 1;

        if (width > length - position || width > 63 - position) break;
        position += width;
    }
    memcpy(name, text, position);
    name[position] = '\0';
}

cg_map_result cg_boss_npc_load(const char *path, cg_boss_npc_table **out)
{
    char line[256];
    cg_boss_npc_table *table;
    size_t back;
    FILE *file;
    cg_map_result result = CG_MAP_OK;

    if (path == NULL || out == NULL) return CG_MAP_INVALID_ARGUMENT;
    file = fopen(path, "rb");
    if (file == NULL) return CG_MAP_IO_ERROR;
    table = calloc(1, sizeof(*table));
    if (table == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        if (line[0] == '#' || line[0] == '\n') continue;
        if (table->capacity == SIZE_MAX / sizeof(*table->entries)) {
            result = CG_MAP_NO_MEMORY;
            goto done;
        }
        ++table->capacity;
    }
    if (ferror(file) || fseek(file, 0, SEEK_SET) != 0) {
        result = CG_MAP_IO_ERROR;
        goto done;
    }
    if (table->capacity != 0) {
        table->entries = calloc(table->capacity, sizeof(*table->entries));
        if (table->entries == NULL) {
            result = CG_MAP_NO_MEMORY;
            goto done;
        }
    }
    back = table->capacity;
    while (fgets(line, sizeof(line), file) != NULL) {
        char *columns[9];
        char *field = line;
        cg_boss_npc_record *record;
        size_t i;
        size_t column_count;
        int flag;

        if (line[0] == '#' || line[0] == '\n') continue;
        line[strcspn(line, "\r\n")] = '\0';
        for (i = 0; i < 9 && field != NULL; ++i) {
            char *next = strchr(field, '\t');

            if (next != NULL) *next++ = '\0';
            columns[i] = field;
            field = next;
        }
        column_count = i;
        if (column_count < 8) continue;
        if (table->front_count >= back) {
            result = CG_MAP_INVALID_FORMAT;
            goto done;
        }
        flag = atoi(columns[7]) != 0;
        if (flag) record = &table->entries[table->front_count++];
        else record = &table->entries[--back];
        record->flag = flag;
        for (i = 0; i < 7; ++i) record->fields[i] = atoi(columns[i]);
        if (column_count == 9) {
            copy_name(record->name, columns[8], field != NULL);
            ++table->count;
        }
    }
    if (ferror(file)) result = CG_MAP_IO_ERROR;

done:
    fclose(file);
    if (result != CG_MAP_OK) {
        cg_boss_npc_free(table);
        return result;
    }
    *out = table;
    return CG_MAP_OK;
}

int cg_boss_npc_find_index(const cg_boss_npc_table *table, int id)
{
    size_t i;

    if (table == NULL || table->count > table->capacity ||
        (table->capacity != 0 && table->entries == NULL)) return -1;
    for (i = 0; i < table->count && i <= INT_MAX; ++i) {
        if (table->entries[i].fields[0] == id) return (int)i;
    }
    return -1;
}

const cg_boss_npc_record *cg_boss_npc_select(const cg_boss_npc_table *table, int id,
                                             cg_dungeon_mt_random *random)
{
    int index;

    if (table == NULL || table->count > table->capacity ||
        table->front_count > table->capacity ||
        (table->capacity != 0 && table->entries == NULL)) return NULL;
    if (id == 0) {
        if (table->front_count == 0 || table->front_count > INT_MAX ||
            !cg_dungeon_mt_range_between(random, 0, (int)table->front_count - 1, &index)) {
            return NULL;
        }
    } else {
        if (id < 0) return NULL;
        index = cg_boss_npc_find_index(table, id);
        if (index < 0) return NULL;
    }
    return &table->entries[index];
}

int cg_boss_npc_argument(const cg_boss_npc_record *record, int fallback_item,
                           char argument[128])
{
    if (record == NULL || argument == NULL) return 0;
    snprintf(argument, 128, "%d|%d|%d|%d|%d", record->fields[3], record->fields[4],
             record->fields[5], record->fields[2],
             record->fields[6] > 0 ? record->fields[6] : fallback_item);
    return 1;
}

static int pilot_item_random(void *context, int minimum, int maximum)
{
    int value;

    if (!cg_dungeon_mt_range_between(context, minimum, maximum, &value)) return -1;
    return value;
}

cg_map_result cg_boss_npc_prepare_argument(const cg_boss_npc_table *table, int id,
                                            const cg_item_template_table *items,
                                            cg_dungeon_mt_random *random,
                                            const cg_boss_npc_record **selected,
                                            int *item_id, char argument[128])
{
    const cg_boss_npc_record *record;
    cg_map_result result;
    char pending[128] = {0};
    int item;

    if (table == NULL || selected == NULL || item_id == NULL || argument == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    record = cg_boss_npc_select(table, id, random);
    if (record == NULL) return CG_MAP_INVALID_FORMAT;
    item = record->fields[6];
    if (item < 1) {
        result = cg_item_template_pilot_item(items, pilot_item_random, random, &item);
        if (result != CG_MAP_OK) return result;
    }
    cg_boss_npc_argument(record, item, pending);
    memcpy(argument, pending, sizeof(pending));
    *selected = record;
    *item_id = item;
    return CG_MAP_OK;
}

int cg_boss_npc_extend_argument(const char *template_argument, const int return_position[4],
                                  int template_floor, const int template_position[2],
                                  int return_flag, char argument[512])
{
    const char *cursor = template_argument;
    char pending[512] = {0};
    char padding[19];
    size_t fields = 1;

    if (template_argument == NULL || return_position == NULL || template_position == NULL ||
        argument == NULL) return 0;
    while (fields < 19 && (cursor = strchr(cursor, '|')) != NULL) {
        ++fields;
        ++cursor;
    }
    memset(padding, '|', 19 - fields);
    padding[19 - fields] = '\0';
    snprintf(pending, sizeof(pending), "%s%s%d,%d,%d,%d|1|%d|%d,%d|%d|",
             template_argument, padding, return_position[0], return_position[1],
             return_position[2], return_position[3], template_floor,
             template_position[0], template_position[1], return_flag);
    memcpy(argument, pending, sizeof(pending));
    return 1;
}

void cg_boss_npc_free(cg_boss_npc_table *table)
{
    if (table != NULL) {
        free(table->entries);
        free(table);
    }
}
