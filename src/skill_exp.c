#include "skill_exp.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

cg_map_result cg_skill_exp_load(const char *path, size_t level_count,
                                cg_skill_exp_table **out)
{
    char line[1024];
    cg_skill_exp_table *table;
    size_t position = 0;
    size_t i;
    FILE *file;

    if (path == NULL || out == NULL || level_count > 128) return CG_MAP_INVALID_ARGUMENT;
    file = fopen(path, "rb");
    if (file == NULL) return CG_MAP_IO_ERROR;
    table = calloc(1, sizeof(*table));
    if (table == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    table->level_count = level_count;
    while (fgets(line, sizeof(line), file) != NULL) {
        if (line[0] == '#' || line[0] == '\n') continue;
        if (table->count == SIZE_MAX / sizeof(*table->entries)) {
            fclose(file);
            cg_skill_exp_free(table);
            return CG_MAP_NO_MEMORY;
        }
        ++table->count;
    }
    if (ferror(file) || fseek(file, 0, SEEK_SET) != 0) goto io_error;
    if (table->count != 0) {
        table->entries = calloc(table->count, sizeof(*table->entries));
        if (table->entries == NULL) {
            fclose(file);
            cg_skill_exp_free(table);
            return CG_MAP_NO_MEMORY;
        }
        for (i = 0; i < table->count; ++i) table->entries[i].id = -1;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        cg_skill_exp_record *record;
        char *field = line;

        if (line[0] == '#' || line[0] == '\n') continue;
        if (position >= table->count) {
            fclose(file);
            cg_skill_exp_free(table);
            return CG_MAP_INVALID_FORMAT;
        }
        line[strcspn(line, "\r\n")] = '\0';
        record = &table->entries[position];
        for (i = 0; i <= level_count && field != NULL; ++i) {
            char *next = strchr(field, '\t');

            if (next != NULL) *next++ = '\0';
            if (i == 0) record->id = atoi(field);
            else record->values[i - 1] = atoi(field);
            field = next;
        }
        if (i == level_count + 1) ++position;
    }
    if (ferror(file)) goto io_error;
    fclose(file);
    *out = table;
    return CG_MAP_OK;

io_error:
    fclose(file);
    cg_skill_exp_free(table);
    return CG_MAP_IO_ERROR;
}

int cg_skill_exp_find_index(const cg_skill_exp_table *table, int id)
{
    size_t i;

    if (table == NULL) return -1;
    for (i = 0; i < table->count && i <= INT_MAX; ++i) {
        if (table->entries[i].id == id) return (int)i;
    }
    return -1;
}

void cg_skill_exp_free(cg_skill_exp_table *table)
{
    if (table != NULL) {
        free(table->entries);
        free(table);
    }
}
