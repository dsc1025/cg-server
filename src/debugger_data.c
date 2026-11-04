#include "debugger_data.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void copy_name(char name[32], const char *text)
{
    size_t length = strlen(text);
    size_t position = 0;

    if (length < 32) {
        memcpy(name, text, length + 1);
        return;
    }
    while (position < 31) {
        size_t width = (unsigned char)text[position] >= 0x80 ? 2 : 1;

        if (width > 31 - position) break;
        position += width;
    }
    memcpy(name, text, position);
    name[position] = '\0';
}

cg_map_result cg_debugger_load(const char *path, cg_debugger_table **out)
{
    char line[256];
    cg_debugger_table *table;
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
        char *name = line;
        size_t i;

        if (line[0] == '#' || line[0] == '\n') continue;
        line[strcspn(line, "\r\n")] = '\0';
        for (i = 0; line[i] != '\0'; ++i) {
            if (line[i] == '\t') line[i] = ' ';
        }
        while (name[0] == ' ' && name[1] == ' ') ++name;
        if (table->count == capacity) {
            char (*names)[32];
            size_t next_capacity;

            if (capacity > SIZE_MAX / 2 / sizeof(*names)) goto no_memory;
            next_capacity = capacity == 0 ? 64 : capacity * 2;
            names = realloc(table->names, next_capacity * sizeof(*names));
            if (names == NULL) goto no_memory;
            table->names = names;
            capacity = next_capacity;
        }
        copy_name(table->names[table->count++], name);
    }
    if (ferror(file)) {
        fclose(file);
        cg_debugger_free(table);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    *out = table;
    return CG_MAP_OK;

no_memory:
    fclose(file);
    cg_debugger_free(table);
    return CG_MAP_NO_MEMORY;
}

int cg_debugger_contains(const cg_debugger_table *table, const char *name)
{
    size_t i;

    if (table == NULL || name == NULL) return 0;
    for (i = 0; i < table->count; ++i) {
        if (strcmp(table->names[i], name) == 0) return 1;
    }
    return 0;
}

void cg_debugger_free(cg_debugger_table *table)
{
    if (table == NULL) return;
    free(table->names);
    free(table);
}
