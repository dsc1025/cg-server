#include "enemy_talk.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

cg_map_result cg_enemy_talk_load(const char *path, cg_enemy_talk_table **out)
{
    char line[256];
    cg_enemy_talk pending;
    cg_enemy_talk_table *table;
    size_t capacity = 0;
    size_t i;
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
    for (i = 0; i < 26; ++i) {
        pending.fields[i] = -1;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        char *field;

        if (line[0] == '#' || line[0] == '\n') {
            continue;
        }
        line[strcspn(line, "\r\n")] = '\0';
        field = line;
        for (i = 0; i < 26 && field != NULL; ++i) {
            char *next = strchr(field, '\t');

            if (next != NULL) {
                *next++ = '\0';
            }
            if (field[0] != '\0') {
                pending.fields[i] = atoi(field);
            }
            field = next;
        }
        if (i != 26) {
            continue;
        }
        if (table->count == capacity) {
            cg_enemy_talk *entries;
            size_t new_capacity;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) {
                fclose(file);
                cg_enemy_talk_free(table);
                return CG_MAP_NO_MEMORY;
            }
            new_capacity = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(table->entries, new_capacity * sizeof(*entries));
            if (entries == NULL) {
                fclose(file);
                cg_enemy_talk_free(table);
                return CG_MAP_NO_MEMORY;
            }
            table->entries = entries;
            capacity = new_capacity;
        }
        table->entries[table->count++] = pending;
        for (i = 0; i < 26; ++i) {
            pending.fields[i] = -1;
        }
    }
    if (ferror(file)) {
        fclose(file);
        cg_enemy_talk_free(table);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    *out = table;
    return CG_MAP_OK;
}

void cg_enemy_talk_free(cg_enemy_talk_table *table)
{
    if (table != NULL) {
        free(table->entries);
        free(table);
    }
}

int cg_enemy_talk_find_index(const cg_enemy_talk_table *table, int id)
{
    size_t i;

    if (table == NULL) {
        return -1;
    }
    for (i = 0; i < table->count && i <= INT_MAX; ++i) {
        if (table->entries[i].fields[0] == id) {
            return (int)i;
        }
    }
    return -1;
}

size_t cg_enemy_talk_collect(const cg_enemy_talk *talk, int event,
                             cg_enemy_talk_condition condition, void *context,
                             const cg_message_file *messages, cg_enemy_talk_message out[5])
{
    size_t count = 0;
    size_t i;

    if (talk == NULL || condition == NULL || messages == NULL || out == NULL) {
        return 0;
    }
    for (i = 0; i < 5; ++i) {
        int first;
        int second;

        if (talk->fields[1 + i] != event ||
            condition(context, talk->fields[6 + i], i) == -1) {
            continue;
        }
        first = talk->fields[16 + i];
        second = talk->fields[21 + i];
        out[count].text = cg_message_file_get(messages, talk->fields[11 + i]);
        out[count].style_16 = first < 0 ? 0 : first;
        out[count].style_21 = second < 0 ? 0 : second;
        ++count;
    }
    return count;
}
