#include "job_ancestry.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

cg_map_result cg_job_ancestry_load(const char *path, cg_job_ancestry_table **out)
{
    char line[256];
    cg_job_ancestry pending = {{0}, {0}};
    cg_job_ancestry_table *table;
    size_t capacity = 0;
    size_t i;
    FILE *file;

    if (path == NULL || out == NULL) return CG_MAP_INVALID_ARGUMENT;
    file = fopen(path, "rb");
    if (file == NULL) return CG_MAP_IO_ERROR;
    table = calloc(1, sizeof(*table));
    if (table == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    for (i = 0; i < 16; ++i) pending.fields[i] = -1;
    while (fgets(line, sizeof(line), file) != NULL) {
        char *field;
        char *next;
        size_t length;

        if (line[0] == '#' || line[0] == '\n') continue;
        line[strcspn(line, "\r\n")] = '\0';
        next = strchr(line, '\t');
        if (next != NULL) *next++ = '\0';
        length = strlen(line);
        if (next != NULL || length >= sizeof(pending.name)) {
            size_t position = 0;

            while (position < length && position < sizeof(pending.name) - 1) {
                size_t width = (unsigned char)line[position] >= 0x80 ? 2 : 1;

                if (width > length - position || width > sizeof(pending.name) - 1 - position) break;
                position += width;
            }
            length = position;
        }
        memcpy(pending.name, line, length);
        pending.name[length] = '\0';
        field = next;
        for (i = 0; i < 16 && field != NULL; ++i) {
            next = strchr(field, '\t');
            if (next != NULL) *next++ = '\0';
            if (*field != '\0') pending.fields[i] = atoi(field);
            field = next;
        }
        if (i != 16) continue;
        if (table->count == capacity) {
            cg_job_ancestry *entries;
            size_t new_capacity;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) goto no_memory;
            new_capacity = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(table->entries, new_capacity * sizeof(*entries));
            if (entries == NULL) goto no_memory;
            table->entries = entries;
            capacity = new_capacity;
        }
        table->entries[table->count++] = pending;
        memset(&pending, 0, sizeof(pending));
        for (i = 0; i < 16; ++i) pending.fields[i] = -1;
    }
    if (ferror(file)) {
        fclose(file);
        cg_job_ancestry_free(table);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    *out = table;
    return CG_MAP_OK;

no_memory:
    fclose(file);
    cg_job_ancestry_free(table);
    return CG_MAP_NO_MEMORY;
}

void cg_job_ancestry_free(cg_job_ancestry_table *table)
{
    if (table != NULL) {
        free(table->entries);
        free(table);
    }
}
