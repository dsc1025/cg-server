#include "gene_box_rate.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int compare_rates(const void *first, const void *second)
{
    const cg_gene_box_rate *a = first;
    const cg_gene_box_rate *b = second;

    return (b->threshold > a->threshold) - (b->threshold < a->threshold);
}

cg_map_result cg_gene_box_rate_load(const char *path, cg_gene_box_rate_table **out)
{
    char line[1024];
    cg_gene_box_rate_table *table;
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
        cg_gene_box_rate pending;
        char *second;
        char *end;

        if (line[0] == '#' || line[0] == '\n') continue;
        line[strcspn(line, "\r\n")] = '\0';
        second = strchr(line, '\t');
        if (second == NULL) continue;
        *second++ = '\0';
        end = strchr(second, '\t');
        if (end != NULL) *end = '\0';
        pending.threshold = atoi(line);
        pending.wait_seconds = atoi(second);
        if (table->count == capacity) {
            size_t next_capacity;
            cg_gene_box_rate *entries;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) goto no_memory;
            next_capacity = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(table->entries, next_capacity * sizeof(*entries));
            if (entries == NULL) goto no_memory;
            table->entries = entries;
            capacity = next_capacity;
        }
        table->entries[table->count++] = pending;
    }
    if (ferror(file)) {
        fclose(file);
        cg_gene_box_rate_free(table);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    if (table->count > 1) {
        qsort(table->entries, table->count, sizeof(*table->entries), compare_rates);
    }
    *out = table;
    return CG_MAP_OK;

no_memory:
    fclose(file);
    cg_gene_box_rate_free(table);
    return CG_MAP_NO_MEMORY;
}

int cg_gene_box_rate_wait(const cg_gene_box_rate_table *table, int current, int capacity)
{
    float percentage = 50.0f;
    size_t i;

    if (capacity > 0) percentage = ((float)current / (float)capacity) * 100.0f;
    if (table != NULL) {
        for (i = 0; i < table->count; ++i) {
            if ((float)table->entries[i].threshold <= percentage) {
                return table->entries[i].wait_seconds;
            }
        }
    }
    return 60;
}

void cg_gene_box_rate_free(cg_gene_box_rate_table *table)
{
    if (table == NULL) return;
    free(table->entries);
    free(table);
}
