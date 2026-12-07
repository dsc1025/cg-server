#include "debugger_data.h"

#include <stdio.h>
#include <pthread.h>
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

static pthread_mutex_t names_lock = PTHREAD_MUTEX_INITIALIZER;

static size_t find_name(const cg_debugger_table *table, const char *name)
{
    size_t i;

    for (i = 0; i < table->count; ++i) {
        if (strcmp(table->names[i], name) == 0) break;
    }
    return i;
}

int cg_debugger_contains(const cg_debugger_table *table, const char *name)
{
    if (table == NULL || name == NULL) return 0;
    pthread_mutex_lock(&names_lock);
    int found = find_name(table, name) < table->count;
    pthread_mutex_unlock(&names_lock);
    return found;
}

int cg_debugger_update(cg_debugger_table *table, const char *name, int add)
{
    if (table == NULL || name == NULL || !*name || strlen(name) > 23) return 0;
    int updated = 0;
    pthread_mutex_lock(&names_lock);
    if (add && table->count < 100) {
        char (*names)[32] = realloc(table->names, (table->count + 1) * sizeof(*names));
        if (names != NULL) {
            table->names = names;
            copy_name(table->names[table->count++], name);
            updated = 1;
        }
    } else if (!add && strcmp(name, "all") == 0) {
        table->count = 0;
        updated = 1;
    } else if (!add) {
        size_t i = find_name(table, name);
        if (i < table->count) {
            --table->count;
            memmove(table->names + i, table->names + i + 1, (table->count - i) * sizeof(*table->names));
            updated = 1;
        }
    }
    pthread_mutex_unlock(&names_lock);
    return updated;
}

void cg_debugger_free(cg_debugger_table *table)
{
    if (table == NULL) return;
    free(table->names);
    free(table);
}
