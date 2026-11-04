#include "rebirth_data.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int field_value(const char *field, int delimited)
{
    char text[256];
    size_t length = strlen(field);
    size_t position = 0;

    if (length < sizeof(text) && !delimited) {
        memcpy(text, field, length + 1);
    } else {
        while (position < length && position < sizeof(text) - 1) {
            size_t width = (unsigned char)field[position] >= 0x80 ? 2 : 1;

            if (width > length - position || width > sizeof(text) - 1 - position) break;
            position += width;
        }
        memcpy(text, field, position);
        text[position] = '\0';
    }
    return atoi(text);
}

static int read_values(char *line, int *values, size_t count)
{
    char *field = line;
    size_t i;

    line[strcspn(line, "\r\n")] = '\0';
    for (i = 0; i < count && field != NULL; ++i) {
        char *next = strchr(field, '\t');

        if (next != NULL) *next++ = '\0';
        values[i] = field_value(field, next != NULL);
        field = next;
    }
    return i == count;
}

cg_map_result cg_rebirth_load(const char *path, size_t level_count, cg_rebirth_table **out)
{
    char line[256];
    cg_rebirth_table *table;
    FILE *file;
    size_t category;
    size_t level;

    if (path == NULL || out == NULL || level_count > 30) return CG_MAP_INVALID_ARGUMENT;
    table = calloc(1, sizeof(*table));
    if (table == NULL) return CG_MAP_NO_MEMORY;
    table->level_count = level_count;
    for (category = 0; category < 4; ++category) {
        for (level = 0; level < level_count; ++level) {
            int *values = table->entries[category][level].fields;
            int number = (int)level + 1;

            values[0] = (int)category + 1;
            values[1] = number;
            values[2] = number * 60;
            values[3] = 10;
            values[4] = 95 - number * 5;
            values[5] = 10;
            values[6] = 100 + number * 5;
            values[7] = 10;
        }
    }
    file = *path == '\0' ? NULL : fopen(path, "rb");
    if (file != NULL) {
        while (fgets(line, sizeof(line), file) != NULL) {
            int values[8];

            if (line[0] == '#' || line[0] == '\n') continue;
            if (!read_values(line, values, 8)) continue;
            if (values[0] < 1 || values[0] > 4 || values[1] < 1 ||
                (size_t)values[1] > level_count) continue;
            memcpy(table->entries[values[0] - 1][values[1] - 1].fields, values, sizeof(values));
        }
        if (ferror(file)) {
            fclose(file);
            cg_rebirth_free(table);
            return CG_MAP_IO_ERROR;
        }
        fclose(file);
    }
    *out = table;
    return CG_MAP_OK;
}

cg_map_result cg_battle_rebirth_load(const char *path, size_t level_count,
                                     cg_battle_rebirth_table **out)
{
    char line[512];
    cg_battle_rebirth_table *table;
    FILE *file;
    size_t level;
    size_t position = 0;

    if (path == NULL || out == NULL || level_count > 30) return CG_MAP_INVALID_ARGUMENT;
    table = calloc(1, sizeof(*table));
    if (table == NULL) return CG_MAP_NO_MEMORY;
    table->level_count = level_count;
    for (level = 0; level < level_count; ++level) {
        int *values = table->entries[level].fields;
        int number = (int)level + 1;
        size_t i;

        for (i = 1; i < 20; i += 2) values[i] = 10;
        values[5] = 0;
        values[0] = number * 600;
        values[2] = level == 0 ? 150 : number * 100;
        values[6] = 10000 / values[2];
        values[8] = number * 60;
        values[10] = number * 60;
        values[12] = level == 0 ? 150 : number * 100;
        values[14] = 90 + number * 10;
        values[16] = 10000 / values[14];
        values[18] = 200;
    }
    file = *path == '\0' ? NULL : fopen(path, "rb");
    if (file != NULL) {
        while (fgets(line, sizeof(line), file) != NULL) {
            int values[20];
            int complete;

            if (line[0] == '#' || line[0] == '\n') continue;
            complete = read_values(line, values, 20);
            if (complete && position < level_count) {
                memcpy(table->entries[position].fields, values, sizeof(values));
            }
            if (position < level_count) ++position;
        }
        if (ferror(file)) {
            fclose(file);
            cg_battle_rebirth_free(table);
            return CG_MAP_IO_ERROR;
        }
        fclose(file);
    }
    *out = table;
    return CG_MAP_OK;
}

void cg_rebirth_free(cg_rebirth_table *table)
{
    free(table);
}

void cg_battle_rebirth_free(cg_battle_rebirth_table *table)
{
    free(table);
}

int cg_rebirth_value(const cg_rebirth_table *table, int category, int level, int field,
                        int (*random)(void *context, int minimum, int maximum), void *context, int32_t *out)
{
    const cg_rebirth_record *record;
    uint32_t bits;
    int32_t lower;
    int32_t upper;
    int32_t factor;
    int32_t value;

    if (table == NULL || out == NULL || (unsigned)category >= 4u || level < 1 ||
        table->level_count > 30 || (size_t)level > table->level_count || (unsigned)field >= 8u) return 0;
    record = &table->entries[category][level - 1];
    field &= ~1;
    bits = 100u - (uint32_t)record->fields[field + 1];
    lower = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
    bits = 100u + (uint32_t)record->fields[field + 1];
    upper = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
    if (lower > upper) {
        int32_t temporary = lower;

        lower = upper;
        upper = temporary;
    }
    if (lower != upper && random == NULL) return 0;
    factor = lower == upper ? lower : random(context, lower, upper);
    bits = (uint32_t)record->fields[field] * (uint32_t)factor + 50u;
    value = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
    *out = value / 100;
    return 1;
}
