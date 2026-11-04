#include "enemy_group.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int signed_value(uint32_t value)
{
    return value <= INT_MAX ? (int)value : -1 - (int)(UINT32_MAX - value);
}

static void copy_name(char name[32], const char *text, int delimited)
{
    size_t length = strlen(text);
    size_t position = 0;

    if (!delimited && length < 32) {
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

cg_map_result cg_enemy_group_load(const char *path, cg_enemy_group_lookup lookup,
                                  void *context, cg_enemy_group_table **out)
{
    char line[256];
    size_t capacity = 0;
    cg_enemy_group_table *table;
    FILE *file;

    if (path == NULL || lookup == NULL || out == NULL) {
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
    while (fgets(line, sizeof(line), file) != NULL) {
        cg_enemy_group group;
        char *field;
        size_t i;
        int valid_enemies = 0;
        int duplicate = 0;

        if (line[0] == '#' || line[0] == '\n') {
            continue;
        }
        line[strcspn(line, "\r\n")] = '\0';
        field = line;
        while (field[0] == ' ' && field[1] == ' ') {
            ++field;
        }
        memset(&group, 0, sizeof(group));
        for (i = 0; i < 33; ++i) {
            group.fields[i] = -1;
        }
        for (i = 0; i < 10; ++i) {
            group.enemy_indexes[i] = -1;
        }
        for (i = 0; i < 35 && field != NULL; ++i) {
            char *next = strchr(field, '\t');

            if (next != NULL) {
                *next++ = '\0';
            }
            if (i < 2) {
                copy_name(group.names[i], field, next != NULL);
            } else if (field[0] != '\0') {
                group.fields[i - 2] = atoi(field);
            }
            field = next;
        }
        if (i != 35) {
            continue;
        }
        for (i = 0; i < 10; ++i) {
            if (group.fields[i + 3] != -1) {
                group.enemy_indexes[i] = lookup(context, group.fields[i + 3]);
                if (group.enemy_indexes[i] < 0) {
                    group.fields[i + 3] = -1;
                } else {
                    ++valid_enemies;
                }
            }
        }
        for (i = 0; i < 10 && !duplicate; ++i) {
            size_t j;
            if (group.fields[i + 3] == -1) {
                continue;
            }
            for (j = i + 1; j < 10; ++j) {
                if (group.fields[i + 3] == group.fields[j + 3]) {
                    duplicate = 1;
                    break;
                }
            }
        }
        if (valid_enemies == 0 || duplicate) {
            continue;
        }
        if (table->count == capacity) {
            size_t new_capacity;
            cg_enemy_group *entries;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) {
                fclose(file);
                cg_enemy_group_free(table);
                return CG_MAP_NO_MEMORY;
            }
            new_capacity = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(table->entries, new_capacity * sizeof(*entries));
            if (entries == NULL) {
                fclose(file);
                cg_enemy_group_free(table);
                return CG_MAP_NO_MEMORY;
            }
            table->entries = entries;
            capacity = new_capacity;
        }
        table->entries[table->count++] = group;
    }
    if (ferror(file)) {
        fclose(file);
        cg_enemy_group_free(table);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    *out = table;
    return CG_MAP_OK;
}

cg_map_result cg_enemy_group_load_enemies(const char *path, cg_enemy_table *enemies,
                                          cg_enemy_group_table **out)
{
    if (enemies == NULL || (enemies->count != 0 && enemies->entries == NULL)) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    return cg_enemy_group_load(path, cg_enemy_find_first_index, enemies, out);
}

void cg_enemy_group_free(cg_enemy_group_table *table)
{
    if (table == NULL) {
        return;
    }
    free(table->entries);
    free(table);
}

const cg_enemy_group *cg_enemy_group_select(const cg_enemy_group_table *table,
                                             const cg_encounter_record *encounter,
                                             cg_enemy_group_has_item has_item,
                                             void *item_context,
                                             cg_enemy_group_random random,
                                             void *random_context)
{
    const cg_enemy_group *candidates[10];
    int weights[10];
    size_t count = 0;
    int total = 0;
    int position;
    int last;
    int cumulative = 0;
    size_t i;

    if (table == NULL || encounter == NULL || random == NULL) {
        return NULL;
    }
    for (i = 0; i < 10; ++i) {
        int group_id = encounter->fields[14 + i];
        size_t j;

        if (group_id == -1) {
            continue;
        }
        for (j = 0; j < table->count; ++j) {
            if (table->entries[j].fields[0] == group_id) {
                const cg_enemy_group *group = &table->entries[j];
                int required = group->fields[1];
                int forbidden = group->fields[2];

                if ((required != -1 || forbidden != -1) && has_item == NULL) {
                    return NULL;
                }
                if ((required == -1 || has_item(item_context, required)) &&
                    (forbidden == -1 || !has_item(item_context, forbidden))) {
                    candidates[count] = group;
                    weights[count] = encounter->fields[24 + i];
                    total = signed_value((uint32_t)total + (uint32_t)weights[count]);
                    ++count;
                }
                break;
            }
        }
    }
    if (count == 0) {
        return NULL;
    }
    last = signed_value((uint32_t)total - 1u);
    if (last == 0) {
        position = 0;
    } else if (last > 0) {
        position = random(random_context, 0, last);
    } else {
        position = random(random_context, last, 0);
    }
    for (i = 0; i + 1 < count; ++i) {
        cumulative = signed_value((uint32_t)cumulative + (uint32_t)weights[i]);
        if (weights[i] != 0 && position < cumulative) {
            return candidates[i];
        }
    }
    return candidates[count - 1];
}
