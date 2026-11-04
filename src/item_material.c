#include "item_material.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int signed_value(uint32_t value)
{
    return value <= INT_MAX ? (int)value : -1 - (int)(UINT32_MAX - value);
}

cg_map_result cg_item_material_load(const char *path, cg_item_material_table **out)
{
    char line[256];
    cg_item_material pending = {0};
    cg_item_material_table *table;
    size_t capacity = 0;
    int max_id = 0;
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
    while (fgets(line, sizeof(line), file) != NULL) {
        char *field;
        char *next;
        size_t length;
        size_t i;

        if (line[0] == '#' || line[0] == '\n') {
            continue;
        }
        line[strcspn(line, "\r\n")] = '\0';
        field = line;
        next = strchr(field, '\t');
        length = next == NULL ? strlen(field) : (size_t)(next - field);
        if (next != NULL || length >= sizeof(pending.name)) {
            size_t position = 0;

            while (position < length && position < sizeof(pending.name) - 1) {
                size_t width = (unsigned char)field[position] >= 0x80 ? 2 : 1;

                if (width > length - position ||
                    width > sizeof(pending.name) - 1 - position) break;
                position += width;
            }
            length = position;
        }
        memcpy(pending.name, field, length);
        pending.name[length] = '\0';
        field = next == NULL ? NULL : next + 1;
        for (i = 0; i < 73 && field != NULL; ++i) {
            next = strchr(field, '\t');
            if (next != NULL) {
                *next++ = '\0';
            }
            if (field[0] != '\0') {
                int value = atoi(field);
                if (i == 0) {
                    pending.id = value;
                    if (max_id < value) {
                        max_id = value;
                    }
                } else {
                    cg_item_material_modifier *modifier = &pending.modifiers[(i - 1) / 3];
                    switch ((i - 1) % 3) {
                    case 0: modifier->mode = value; break;
                    case 1: modifier->minimum = value; break;
                    default: modifier->maximum = value; break;
                    }
                }
            }
            field = next;
        }
        if (i != 73) {
            continue;
        }
        if (table->count == capacity) {
            size_t new_capacity;
            cg_item_material *entries;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) {
                fclose(file);
                cg_item_material_free(table);
                return CG_MAP_NO_MEMORY;
            }
            new_capacity = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(table->entries, new_capacity * sizeof(*entries));
            if (entries == NULL) {
                fclose(file);
                cg_item_material_free(table);
                return CG_MAP_NO_MEMORY;
            }
            table->entries = entries;
            capacity = new_capacity;
        }
        table->entries[table->count++] = pending;
        memset(&pending, 0, sizeof(pending));
    }
    if (ferror(file)) {
        fclose(file);
        cg_item_material_free(table);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    if (max_id < 1) {
        cg_item_material_free(table);
        return CG_MAP_INVALID_FORMAT;
    }
    *out = table;
    return CG_MAP_OK;
}

void cg_item_material_free(cg_item_material_table *table)
{
    if (table == NULL) {
        return;
    }
    free(table->entries);
    free(table);
}

const cg_item_material *cg_item_material_find(const cg_item_material_table *table, int id)
{
    size_t i;

    if (table == NULL || id < 0) {
        return NULL;
    }
    for (i = table->count; i != 0; --i) {
        if (table->entries[i - 1].id == id) {
            return &table->entries[i - 1];
        }
    }
    return NULL;
}

void cg_item_material_mappings_free(cg_item_material_mappings *mappings)
{
    if (mappings == NULL) {
        return;
    }
    free(mappings->entries);
    mappings->entries = NULL;
    mappings->count = 0;
    mappings->capacity = 0;
}

cg_map_result cg_item_material_mappings_set(cg_item_material_mappings *mappings,
                                            const cg_item_material_table *materials,
                                            int item_exists, int item_id, int item_type,
                                            int material_id)
{
    size_t i;

    if (mappings == NULL || materials == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    if (!item_exists || item_id < 0 || item_type < 0 || material_id < 0 ||
        cg_item_material_find(materials, material_id) == NULL) {
        return CG_MAP_INVALID_FORMAT;
    }
    for (i = 0; i < mappings->count; ++i) {
        if (mappings->entries[i].item_id == item_id &&
            mappings->entries[i].item_type == item_type) {
            mappings->entries[i].material_id = material_id;
            return CG_MAP_OK;
        }
    }
    if (mappings->count == mappings->capacity) {
        cg_item_material_mapping *entries;
        size_t capacity;

        if (mappings->capacity > SIZE_MAX / 2 / sizeof(*entries)) {
            return CG_MAP_NO_MEMORY;
        }
        capacity = mappings->capacity == 0 ? 16 : mappings->capacity * 2;
        entries = realloc(mappings->entries, capacity * sizeof(*entries));
        if (entries == NULL) {
            return CG_MAP_NO_MEMORY;
        }
        mappings->entries = entries;
        mappings->capacity = capacity;
    }
    mappings->entries[mappings->count].item_id = item_id;
    mappings->entries[mappings->count].item_type = item_type;
    mappings->entries[mappings->count].material_id = material_id;
    ++mappings->count;
    return CG_MAP_OK;
}

int cg_item_material_mappings_find(const cg_item_material_mappings *mappings,
                                    int item_id, int item_type)
{
    size_t i;

    if (mappings == NULL) {
        return -1;
    }
    for (i = 0; i < mappings->count; ++i) {
        if (mappings->entries[i].item_id == item_id &&
            mappings->entries[i].item_type == item_type) {
            return mappings->entries[i].material_id;
        }
    }
    return -1;
}

cg_map_result cg_item_material_select(int item_type, int mapped_id, int weapon_override,
                                      const int material_fields[79],
                                      cg_item_material_category category, void *context,
                                      int *selected_id)
{
    uint32_t type = (uint32_t)item_type;
    unsigned int field = 48;

    if (material_fields == NULL || selected_id == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    if (mapped_id >= 0) {
        *selected_id = mapped_id;
        return CG_MAP_OK;
    }
    if (type - 56U <= 5U) {
        *selected_id = -1;
        return CG_MAP_OK;
    }
    if (type > 6 && !weapon_override) {
        if (type - 7U <= 7U) {
            field = 49;
        } else {
            if (category == NULL) {
                return CG_MAP_INVALID_ARGUMENT;
            }
            if ((uint32_t)category(context, item_type) <= 4U) {
                field = 49;
            } else if (type - 15U <= 6U ||
                       (uint32_t)category(context, item_type) <= 6U) {
                field = 50;
            } else {
                *selected_id = -1;
                return CG_MAP_OK;
            }
        }
    }
    *selected_id = material_fields[field];
    if (*selected_id < 0) {
        *selected_id = -1;
    }
    return CG_MAP_OK;
}

cg_map_result cg_item_material_apply(const cg_item_material *material, int values[24],
                                     int scale_enabled, int scale_percent,
                                     cg_item_material_random random, void *context)
{
    size_t i;

    if (material == NULL || values == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    if (random == NULL) {
        for (i = 0; i < 24; ++i) {
            if (material->modifiers[i].minimum != material->modifiers[i].maximum) {
                return CG_MAP_INVALID_ARGUMENT;
            }
        }
    }
    for (i = 0; i < 24; ++i) {
        const cg_item_material_modifier *modifier = &material->modifiers[i];
        int low = modifier->minimum;
        int high = modifier->maximum;
        int value;

        if (low > high) {
            int temporary = low;
            low = high;
            high = temporary;
        }
        value = low == high ? low : random(context, low, high);
        if (scale_enabled) {
            value = signed_value((uint32_t)scale_percent * (uint32_t)value) / 100;
        }
        if (modifier->mode == 0) {
            double result = (double)signed_value((uint32_t)value + 100u) *
                            0.01 * (double)values[i];

            values[i] = result < (double)INT_MIN || result >= (double)INT_MAX + 1.0 ?
                        INT_MIN : (int)result;
        } else {
            values[i] = signed_value((uint32_t)values[i] + (uint32_t)value);
        }
    }
    return CG_MAP_OK;
}

cg_map_result cg_item_material_apply_fields(const cg_item_material *material, int fields[79],
                                            int scale_enabled, int scale_percent,
                                            cg_item_material_random random, void *context)
{
    static const unsigned char indexes[24] = {
        13, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28,
        29, 30, 31, 39, 40, 41, 42, 43, 44, 36, 37, 38
    };
    int values[24];
    cg_map_result result;
    size_t i;

    if (material == NULL || fields == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    for (i = 0; i < 24; ++i) {
        values[i] = fields[indexes[i]];
    }
    result = cg_item_material_apply(material, values, scale_enabled, scale_percent,
                                    random, context);
    if (result != CG_MAP_OK) {
        return result;
    }
    for (i = 0; i < 24; ++i) {
        fields[indexes[i]] = values[i];
    }
    fields[65] = fields[13];
    return CG_MAP_OK;
}
