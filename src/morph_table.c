#include "morph_table.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static cg_map_result load_table(const char *path, cg_morph_table **out, int initial)
{
    char line[256];
    cg_morph_record pending;
    size_t capacity = 0;
    cg_morph_table *table;
    FILE *file;

    if (path == NULL || out == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    file = fopen(path, "rb");
    if (file == NULL) {
        return CG_MAP_IO_ERROR;
    }
    table = calloc(1, sizeof(*table));
    if (table == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    pending.fields[0] = initial;
    pending.fields[1] = initial;
    pending.fields[2] = initial;
    while (fgets(line, sizeof(line), file) != NULL) {
        char *field;
        size_t i;

        if (line[0] == '#' || line[0] == '\n') {
            continue;
        }
        line[strcspn(line, "\r\n")] = '\0';
        field = line;
        for (i = 0; i < 3 && field != NULL; ++i) {
            char *next = strchr(field, '\t');

            if (next != NULL) {
                *next++ = '\0';
            }
            if (field[0] != '\0') {
                pending.fields[i] = atoi(field);
            }
            field = next;
        }
        if (i != 3) {
            continue;
        }
        if (table->count == capacity) {
            size_t new_capacity;
            cg_morph_record *entries;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) {
                fclose(file);
                cg_morph_table_free(table);
                return CG_MAP_NO_MEMORY;
            }
            new_capacity = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(table->entries, new_capacity * sizeof(*entries));
            if (entries == NULL) {
                fclose(file);
                cg_morph_table_free(table);
                return CG_MAP_NO_MEMORY;
            }
            table->entries = entries;
            capacity = new_capacity;
        }
        table->entries[table->count++] = pending;
        pending.fields[0] = initial;
        pending.fields[1] = initial;
        pending.fields[2] = initial;
    }
    if (ferror(file)) {
        fclose(file);
        cg_morph_table_free(table);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    *out = table;
    return CG_MAP_OK;
}

cg_map_result cg_morph_table_load(const char *path, cg_morph_table **out)
{
    return load_table(path, out, 0);
}

cg_map_result cg_morph_puk2_load(const char *path, cg_morph_table **out)
{
    return load_table(path, out, -1);
}

cg_map_result cg_guise_load(const char *path, cg_morph_table **out)
{
    return load_table(path, out, 0);
}

void cg_morph_table_free(cg_morph_table *table)
{
    if (table == NULL) {
        return;
    }
    free(table->entries);
    free(table);
}

int cg_morph_puk2_allowed(const cg_morph_table *table, int id)
{
    size_t i;

    if ((uint32_t)id - 101000U <= 999U || (uint32_t)id - 107000U <= 999U) {
        return 1;
    }
    if (table == NULL) {
        return 0;
    }
    for (i = 0; i < table->count; ++i) {
        if (table->entries[i].fields[0] == id) {
            return table->entries[i].fields[2] != 0;
        }
    }
    return 0;
}

size_t cg_morph_candidates(const cg_morph_table *table, int threshold,
                           int *out, size_t capacity)
{
    size_t count = 0;
    size_t i;

    if (table == NULL || (out == NULL && capacity != 0)) {
        return 0;
    }
    for (i = 0; i < table->count; ++i) {
        if (table->entries[i].fields[1] <= threshold) {
            if (count < capacity) {
                out[count] = table->entries[i].fields[2];
            }
            ++count;
        }
    }
    return count;
}

int cg_morph_choose(const cg_morph_table *table, int threshold, cg_morph_random random,
                     void *context, int *image_id)
{
    size_t count;
    size_t selected = 0;
    size_t i;

    if (table == NULL || image_id == NULL) return 0;
    count = cg_morph_candidates(table, threshold, NULL, 0);
    if (count == 0) return 0;
    if (count > 1) {
        int value;

        if (random == NULL || count - 1 > INT_MAX) return 0;
        value = random(context, 0, (int)(count - 1));
        if (value < 0 || (size_t)value >= count) return 0;
        selected = (size_t)value;
    }
    for (i = 0; i < table->count; ++i) {
        if (table->entries[i].fields[1] <= threshold) {
            if (selected == 0) {
                *image_id = table->entries[i].fields[2];
                return 1;
            }
            --selected;
        }
    }
    return 0;
}
