#include "item_recipe.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void initialize_record(cg_item_recipe *record)
{
    size_t i;

    memset(record, 0, sizeof(*record));
    for (i = 0; i < 14; ++i) record->fields[i] = -1;
}

static void copy_name(unsigned char name[64], const char *text, int delimited)
{
    size_t length = strlen(text);
    size_t position = 0;

    if (length < 64 && !delimited) {
        memcpy(name, text, length + 1);
        return;
    }
    while (position < length && position < 63) {
        size_t width = (unsigned char)text[position] >= 0x80 ? 2 : 1;

        if (width > length - position || width > 63 - position) break;
        position += width;
    }
    memcpy(name, text, position);
    name[position] = '\0';
}

cg_map_result cg_item_recipes_load(const char *path, const cg_skill_table *skills,
                                    const cg_item_template_table *items, cg_item_recipes **out)
{
    char line[256];
    cg_item_recipe pending;
    cg_item_recipes *table;
    size_t capacity = 0;
    int maximum_id = 0;
    FILE *file;

    if (path == NULL || skills == NULL || items == NULL || out == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    file = fopen(path, "rb");
    if (file == NULL) return CG_MAP_IO_ERROR;
    table = calloc(1, sizeof(*table));
    if (table == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    initialize_record(&pending);
    while (fgets(line, sizeof(line), file) != NULL) {
        char *field = line;
        size_t i;

        if (line[0] == '#' || line[0] == '\n') continue;
        line[strcspn(line, "\r\n")] = '\0';
        for (i = 0; i < 15 && field != NULL; ++i) {
            char *next = strchr(field, '\t');

            if (next != NULL) *next++ = '\0';
            if (i == 0) copy_name(pending.name, field, next != NULL);
            else if (*field != '\0') {
                int value = atoi(field);

                pending.fields[i - 1] = value;
                if (i == 1 && maximum_id < value) maximum_id = value;
                if (i == 3 && cg_skill_find_index(skills, value) < 0) break;
                if ((i == 2 || (i >= 5 && i <= 9)) &&
                    cg_item_template_find(items, value) == NULL) break;
            }
            field = next;
        }
        if (i != 15) continue;
        if (table->count == capacity) {
            cg_item_recipe *entries;
            size_t next_capacity;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) goto no_memory;
            next_capacity = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(table->entries, next_capacity * sizeof(*entries));
            if (entries == NULL) goto no_memory;
            table->entries = entries;
            capacity = next_capacity;
        }
        table->entries[table->count++] = pending;
        initialize_record(&pending);
    }
    if (ferror(file)) {
        fclose(file);
        cg_item_recipes_free(table);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    if (maximum_id < 1) {
        cg_item_recipes_free(table);
        return CG_MAP_INVALID_FORMAT;
    }
    *out = table;
    return CG_MAP_OK;

no_memory:
    fclose(file);
    cg_item_recipes_free(table);
    return CG_MAP_NO_MEMORY;
}

int cg_item_recipes_find_index(const cg_item_recipes *table, int id)
{
    size_t i;

    if (table == NULL || id < 0) return -1;
    for (i = table->count; i != 0; --i) {
        if (i - 1 <= INT_MAX && table->entries[i - 1].fields[0] == id) return (int)(i - 1);
    }
    return -1;
}

int cg_item_recipes_find_for_skill(const cg_item_recipes *table, int skill_id, size_t start)
{
    size_t i;

    if (table == NULL) return -1;
    for (i = start; i < table->count && i <= INT_MAX; ++i) {
        if (table->entries[i].fields[2] == skill_id) return (int)i;
    }
    return -1;
}

void cg_item_recipes_free(cg_item_recipes *table)
{
    if (table != NULL) {
        free(table->entries);
        free(table);
    }
}

