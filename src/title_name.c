#include "title_name.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void copy_name(unsigned char name[32], const char *text, int delimited)
{
    size_t length = strlen(text);
    size_t position = 0;

    if (length < 32 && !delimited) {
        memcpy(name, text, length + 1);
        return;
    }
    while (position < length && position < 31) {
        size_t width = (unsigned char)text[position] >= 0x80 ? 2 : 1;

        if (width > length - position || width > 31 - position) break;
        position += width;
    }
    memcpy(name, text, position);
    name[position] = '\0';
}

cg_map_result cg_title_names_load(const char *path, cg_title_names **out)
{
    char line[1024];
    cg_title_names *table;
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
        char *name;
        char *end;
        size_t spaces = 0;

        if (line[0] == '#' || line[0] == '\n') continue;
        line[strcspn(line, "\r\n")] = '\0';
        while (line[spaces] == ' ') ++spaces;
        if (spaces != 0) field += spaces - 1;
        name = strchr(field, '\t');
        if (name == NULL) continue;
        *name++ = '\0';
        end = strchr(name, '\t');
        if (end != NULL) *end = '\0';
        if (table->count == capacity) {
            cg_title_name *entries;
            size_t next_capacity;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) goto no_memory;
            next_capacity = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(table->entries, next_capacity * sizeof(*entries));
            if (entries == NULL) goto no_memory;
            table->entries = entries;
            capacity = next_capacity;
        }
        table->entries[table->count].id = atoi(field);
        copy_name(table->entries[table->count].name, name, end != NULL);
        ++table->count;
    }
    if (ferror(file)) {
        fclose(file);
        cg_title_names_free(table);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    *out = table;
    return CG_MAP_OK;

no_memory:
    fclose(file);
    cg_title_names_free(table);
    return CG_MAP_NO_MEMORY;
}

int cg_title_names_find_index(const cg_title_names *table, int id)
{
    size_t i;

    if (table == NULL) return -1;
    for (i = 0; i < table->count && i <= INT_MAX; ++i) {
        if (table->entries[i].id == id) return (int)i;
    }
    return -1;
}

void cg_title_names_free(cg_title_names *table)
{
    if (table != NULL) {
        free(table->entries);
        free(table);
    }
}
