#include "item_limit.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int compare_limits(const void *left, const void *right)
{
    const cg_item_limit *a = left;
    const cg_item_limit *b = right;
    uint32_t difference = (uint32_t)a->item_id - (uint32_t)b->item_id;

    return difference <= INT_MAX ? (int)difference :
           -1 - (int)(UINT32_MAX - difference);
}

static int parse_integer(const char *field)
{
    char text[256];
    size_t length = strcspn(field, ",");

    if (length >= sizeof(text)) length = sizeof(text) - 1;
    memcpy(text, field, length);
    text[length] = '\0';
    return atoi(text);
}

cg_map_result cg_item_limit_load(const char *path, cg_item_limit_table **out)
{
    cg_item_limit_table *table;
    FILE *file;
    char line[1024];
    size_t capacity = 0;

    if (path == NULL || out == NULL) return CG_MAP_INVALID_ARGUMENT;
    file = fopen(path, "rb");
    if (file == NULL) return CG_MAP_IO_ERROR;
    table = calloc(1, sizeof(*table));
    if (table == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        char *second;
        cg_item_limit entry;

        if (line[0] == '#' || line[0] == '\n') continue;
        line[strcspn(line, "\r\n")] = '\0';
        second = strchr(line, ',');
        if (second == NULL) continue;
        entry.item_id = parse_integer(line);
        entry.minutes = parse_integer(second + 1);
        if (table->count == capacity) {
            cg_item_limit *entries;
            size_t next;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) {
                fclose(file);
                cg_item_limit_free(table);
                return CG_MAP_NO_MEMORY;
            }
            next = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(table->entries, next * sizeof(*entries));
            if (entries == NULL) {
                fclose(file);
                cg_item_limit_free(table);
                return CG_MAP_NO_MEMORY;
            }
            table->entries = entries;
            capacity = next;
        }
        table->entries[table->count++] = entry;
    }
    if (ferror(file)) {
        fclose(file);
        cg_item_limit_free(table);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    if (table->count > 1) {
        qsort(table->entries, table->count, sizeof(*table->entries), compare_limits);
    }
    *out = table;
    return CG_MAP_OK;
}

void cg_item_limit_free(cg_item_limit_table *table)
{
    if (table == NULL) return;
    free(table->entries);
    free(table);
}

const cg_item_limit *cg_item_limit_find(const cg_item_limit_table *table, int item_id)
{
    size_t low = 0;
    size_t high;

    if (table == NULL || table->count == 0 || table->entries == NULL) return NULL;
    high = table->count - 1;
    while (low <= high) {
        size_t middle = low + (high - low) / 2;
        const cg_item_limit *entry = &table->entries[middle];

        if (entry->item_id == item_id) return entry;
        if (entry->item_id < item_id) {
            low = middle + 1;
        } else {
            if (middle == 0) break;
            high = middle - 1;
        }
    }
    return NULL;
}

int cg_item_limit_minutes(const cg_item_limit_table *table, int item_id)
{
    const cg_item_limit *entry = cg_item_limit_find(table, item_id);

    return entry == NULL ? -1 : entry->minutes;
}
