#include "ride_pet.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

cg_map_result cg_ride_pet_load(const char *path, cg_ride_pet_table **out)
{
    char line[256];
    cg_ride_pet_table *table;
    size_t count = 0;
    size_t parsed = 0;
    FILE *file;

    if (path == NULL || out == NULL) return CG_MAP_INVALID_ARGUMENT;
    file = fopen(path, "rb");
    if (file == NULL) return CG_MAP_IO_ERROR;
    while (fgets(line, sizeof(line), file) != NULL) {
        if (line[0] == '#' || line[0] == '\n') continue;
        if (count == SIZE_MAX / sizeof(cg_ride_pet)) {
            fclose(file);
            return CG_MAP_NO_MEMORY;
        }
        ++count;
    }
    if (ferror(file) || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return CG_MAP_IO_ERROR;
    }
    table = calloc(1, sizeof(*table));
    if (table == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    if (count != 0) {
        table->entries = calloc(count, sizeof(*table->entries));
        if (table->entries == NULL) {
            fclose(file);
            cg_ride_pet_free(table);
            return CG_MAP_NO_MEMORY;
        }
    }
    /* The native lookup count includes malformed rows and zero-filled tail slots. */
    table->count = count;
    while (fgets(line, sizeof(line), file) != NULL) {
        char *field = line;
        int *values[3];
        size_t i;

        if (line[0] == '#' || line[0] == '\n') continue;
        if (parsed >= count) {
            fclose(file);
            cg_ride_pet_free(table);
            return CG_MAP_INVALID_FORMAT;
        }
        line[strcspn(line, "\r\n")] = '\0';
        values[0] = &table->entries[parsed].image_id;
        values[1] = &table->entries[parsed].speed_start;
        values[2] = &table->entries[parsed].speed_end;
        for (i = 0; i < 3 && field != NULL; ++i) {
            char *next = strchr(field, '\t');

            if (next != NULL) *next++ = '\0';
            *values[i] = atoi(field);
            field = next;
        }
        if (i == 3) ++parsed;
    }
    if (ferror(file)) {
        fclose(file);
        cg_ride_pet_free(table);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    *out = table;
    return CG_MAP_OK;
}

const cg_ride_pet *cg_ride_pet_find(const cg_ride_pet_table *table, int image_id)
{
    size_t i;

    if (table == NULL) return NULL;
    for (i = 0; i < table->count; ++i) {
        if (table->entries[i].image_id == image_id) return &table->entries[i];
    }
    return NULL;
}

static int signed_value(uint32_t value)
{
    return value <= INT_MAX ? (int)value : -1 - (int)(UINT32_MAX - value);
}

int cg_ride_pet_speed(const cg_ride_pet_table *table, int image_id, int skill_level)
{
    const cg_ride_pet *pet = cg_ride_pet_find(table, image_id);
    uint32_t numerator;
    int delta;

    if (pet == NULL) return -1;
    if (skill_level > 10) skill_level = 10;
    if (skill_level < 1) skill_level = 1;
    numerator = ((uint32_t)pet->speed_end - (uint32_t)pet->speed_start) *
                (uint32_t)(skill_level - 1) + 5u;
    delta = signed_value(numerator) / 9;
    return signed_value((uint32_t)delta + (uint32_t)pet->speed_start);
}

void cg_ride_pet_free(cg_ride_pet_table *table)
{
    if (table == NULL) return;
    free(table->entries);
    free(table);
}
