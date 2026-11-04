#include "petmail_data.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

cg_map_result cg_petmail_data_load(const char *path, cg_petmail_table **out)
{
    char line[256];
    cg_petmail_record pending = {{-1, -1, -1}};
    cg_petmail_table *table;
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
        for (i = 0; i < 3 && field != NULL; ++i) {
            char *next = strchr(field, '\t');

            if (next != NULL) *next++ = '\0';
            if (*field != '\0') pending.fields[i] = atoi(field);
            field = next;
        }
        if (i != 3) continue;
        if (table->count == capacity) {
            cg_petmail_record *entries;
            size_t next_capacity;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) goto no_memory;
            next_capacity = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(table->entries, next_capacity * sizeof(*entries));
            if (entries == NULL) goto no_memory;
            table->entries = entries;
            capacity = next_capacity;
        }
        table->entries[table->count++] = pending;
        for (i = 0; i < 3; ++i) pending.fields[i] = -1;
    }
    if (ferror(file)) {
        fclose(file);
        cg_petmail_data_free(table);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    *out = table;
    return CG_MAP_OK;

no_memory:
    fclose(file);
    cg_petmail_data_free(table);
    return CG_MAP_NO_MEMORY;
}

int cg_petmail_find_index(const cg_petmail_table *table, int id)
{
    size_t i;

    if (table == NULL || id < 0) return -1;
    for (i = table->count; i != 0; --i) {
        if (i - 1 <= INT_MAX && table->entries[i - 1].fields[0] == id) return (int)(i - 1);
    }
    return -1;
}

uint32_t cg_petmail_mistake_weight_total(const cg_petmail_table *table)
{
    uint32_t total = 0;
    size_t i;

    if (table == NULL) return 0;
    for (i = 0; i < table->count; ++i) total += (uint32_t)table->entries[i].fields[2];
    return total;
}

void cg_petmail_data_free(cg_petmail_table *table)
{
    if (table != NULL) {
        free(table->entries);
        free(table);
    }
}
