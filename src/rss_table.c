#include "rss_table.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

cg_map_result cg_rss_load(const char *path, cg_rss_table **out)
{
    char line[256];
    cg_rss_record pending = {{0}};
    cg_rss_table *table;
    size_t capacity = 0;
    FILE *file;

    if (path == NULL || out == NULL) return CG_MAP_INVALID_ARGUMENT;
    file = fopen(path, "rb");
    if (file == NULL) return CG_MAP_IO_ERROR;
    table = calloc(1, sizeof(*table));
    if (table == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        char *field = line;
        size_t i;

        if (line[0] == '#' || line[0] == '\n') continue;
        line[strcspn(line, "\r\n")] = '\0';
        for (i = 0; i < 32 && field != NULL; ++i) {
            char *next = strchr(field, '\t');

            if (next != NULL) *next++ = '\0';
            if (*field != '\0') pending.fields[i] = atoi(field);
            field = next;
        }
        if (i != 32) continue;
        if (table->count == capacity) {
            cg_rss_record *entries;
            size_t next_capacity;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) goto no_memory;
            next_capacity = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(table->entries, next_capacity * sizeof(*entries));
            if (entries == NULL) goto no_memory;
            table->entries = entries;
            capacity = next_capacity;
        }
        table->entries[table->count++] = pending;
        memset(&pending, 0, sizeof(pending));
    }
    if (ferror(file)) {
        fclose(file);
        cg_rss_free(table);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    *out = table;
    return CG_MAP_OK;

no_memory:
    fclose(file);
    cg_rss_free(table);
    return CG_MAP_NO_MEMORY;
}

const cg_rss_record *cg_rss_find(const cg_rss_table *table, int id)
{
    size_t i;

    if (table == NULL) return NULL;
    for (i = 0; i < table->count; ++i) {
        if (table->entries[i].fields[0] == id) return &table->entries[i];
    }
    return NULL;
}

int cg_rss_choose(const cg_rss_table *table, int id, cg_dungeon_mt_random *random,
                    int *value)
{
    const cg_rss_record *record;
    int draw;
    int cumulative = 0;
    size_t i;

    if (table == NULL || value == NULL ||
        (table->count != 0 && table->entries == NULL)) return 0;
    record = cg_rss_find(table, id);
    if (record == NULL) {
        *value = 0;
        return 1;
    }
    if (!cg_dungeon_mt_range_between(random, 1, record->fields[31], &draw)) return 0;
    for (i = 0; i < 15; ++i) {
        int weight = record->fields[16 + i];
        uint32_t sum;
        int next;

        if (weight == 0) continue;
        sum = (uint32_t)cumulative + (uint32_t)weight;
        next = sum <= INT_MAX ? (int)sum : -1 - (int)(UINT32_MAX - sum);
        if (cumulative < draw && draw <= next) {
            *value = record->fields[1 + i];
            return 1;
        }
        cumulative = next;
    }
    *value = 0;
    return 1;
}

int cg_rss_choose_for_resistance(const cg_rss_table *table, int resistance,
                                   int level_index, cg_dungeon_mt_random *random,
                                   int *value)
{
    int band;
    int id;

    if (table == NULL || value == NULL ||
        (table->count != 0 && table->entries == NULL)) return 0;
    if (resistance < 1 || resistance > 999999 || level_index < 0 || level_index >= 10) {
        *value = 0;
        return 1;
    }
    band = resistance <= 304 ? (resistance - 1) / 16 : 19;
    id = 19 + band - 2 * level_index;
    if (id > 20) id = 20;
    return cg_rss_choose(table, id, random, value);
}

void cg_rss_free(cg_rss_table *table)
{
    if (table != NULL) {
        free(table->entries);
        free(table);
    }
}
