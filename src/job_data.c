#include "job_data.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void copy_name(unsigned char name[64], const char *text)
{
    size_t length = strlen(text);
    size_t position = 0;

    while (position < length && position < 63) {
        size_t width = (unsigned char)text[position] >= 0x80 ? 2 : 1;

        if (width > length - position || width > 63 - position) break;
        position += width;
    }
    memcpy(name, text, position);
    name[position] = '\0';
}

cg_map_result cg_job_load(const char *path, cg_job_table **out)
{
    char line[256];
    cg_job_record pending = {{{0}}, {0}};
    cg_job_table *table;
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
    for (i = 0; i < 9; ++i) pending.fields[i] = -1;
    while (fgets(line, sizeof(line), file) != NULL) {
        char *field = line;

        if (line[0] == '#' || line[0] == '\n') continue;
        line[strcspn(line, "\r\n")] = '\0';
        for (i = 0; i < 39 && field != NULL; ++i) {
            char *next = strchr(field, '\t');

            if (next != NULL) *next++ = '\0';
            if (i < 2) copy_name(pending.names[i], field);
            else if (*field != '\0') {
                size_t slot = i < 34 ? i - 2 : 71 + i - 34;

                pending.fields[slot] = atoi(field);
            }
            field = next;
        }
        if (i != 39) continue;
        if (table->count == capacity) {
            cg_job_record *entries;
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
        for (i = 0; i < 9; ++i) pending.fields[i] = -1;
    }
    if (ferror(file)) {
        fclose(file);
        cg_job_free(table);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    *out = table;
    return CG_MAP_OK;

no_memory:
    fclose(file);
    cg_job_free(table);
    return CG_MAP_NO_MEMORY;
}

void cg_job_free(cg_job_table *table)
{
    if (table != NULL) {
        free(table->entries);
        free(table);
    }
}

int cg_job_find_index(const cg_job_table *table, int id)
{
    size_t i;

    if (table == NULL || id < 0) return -1;
    for (i = table->count; i != 0; --i) {
        if (i - 1 <= INT_MAX && table->entries[i - 1].fields[0] == id) return (int)(i - 1);
    }
    return -1;
}

size_t cg_job_ancestry_missing_jobs(const cg_job_ancestry_table *ancestry,
                                    const cg_job_table *jobs)
{
    size_t missing = 0;
    size_t i;

    if (ancestry == NULL || jobs == NULL) return 0;
    for (i = 0; i < ancestry->count; ++i) {
        size_t j;

        for (j = 1; j <= 5; ++j) {
            int id = ancestry->entries[i].fields[j];

            if (id != -1 && cg_job_find_index(jobs, id) < 0) ++missing;
        }
    }
    return missing;
}
