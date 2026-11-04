#include "house_data.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int field_value(const char *text, int delimited)
{
    char field[64];
    size_t length = strlen(text);
    size_t position = 0;

    if (length < sizeof(field) && !delimited) {
        memcpy(field, text, length + 1);
    } else {
        while (position < length && position < sizeof(field) - 1) {
            size_t width = (unsigned char)text[position] >= 0x80 ? 2 : 1;

            if (width > length - position || width > sizeof(field) - 1 - position) break;
            position += width;
        }
        memcpy(field, text, position);
        field[position] = '\0';
    }
    return atoi(field);
}

cg_map_result cg_house_rooms_load(const char *path, cg_house_rooms **out)
{
    char line[256];
    cg_house_rooms *table;
    size_t capacity = 0;
    int maximum_id = 0;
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
        cg_house_room record = {{0}};
        char *field = line;
        size_t i;

        if (line[0] == '#' || line[0] == '\n') continue;
        line[strcspn(line, "\r\n")] = '\0';
        for (i = 0; i < 15 && field != NULL; ++i) {
            char *next = strchr(field, '\t');

            if (next != NULL) *next++ = '\0';
            if (*field != '\0') record.fields[i] = field_value(field, next != NULL);
            field = next;
        }
        if (record.fields[0] > maximum_id) maximum_id = record.fields[0];
        if (table->count == capacity) {
            cg_house_room *entries;
            size_t next_capacity;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) goto no_memory;
            next_capacity = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(table->entries, next_capacity * sizeof(*entries));
            if (entries == NULL) goto no_memory;
            table->entries = entries;
            capacity = next_capacity;
        }
        table->entries[table->count++] = record;
    }
    if (ferror(file)) {
        fclose(file);
        cg_house_rooms_free(table);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    if (maximum_id < 1) {
        cg_house_rooms_free(table);
        return CG_MAP_INVALID_FORMAT;
    }
    *out = table;
    return CG_MAP_OK;

no_memory:
    fclose(file);
    cg_house_rooms_free(table);
    return CG_MAP_NO_MEMORY;
}

int cg_house_rooms_find_index(const cg_house_rooms *table, int id)
{
    size_t i;

    if (table == NULL || id < 0) return -1;
    for (i = table->count; i != 0; --i) {
        if (i - 1 <= INT_MAX && table->entries[i - 1].fields[0] == id) return (int)(i - 1);
    }
    return -1;
}

cg_map_result cg_house_maps_create(cg_house_rooms *rooms, cg_map_registry *registry,
                                    uint16_t fdnum, size_t requested_capacity,
                                    const unsigned char *name, size_t *capacity,
                                    size_t *created)
{
    size_t required = 10;
    size_t next = 1;
    size_t i;

    if (rooms == NULL || registry == NULL || capacity == NULL || created == NULL ||
        (rooms->count != 0 && rooms->entries == NULL) ||
        requested_capacity > INT_MAX) return CG_MAP_INVALID_ARGUMENT;
    *created = 0;
    for (i = 0; i < rooms->count; ++i) {
        const cg_house_room *room = &rooms->entries[i];
        size_t copies;

        if (room->fields[2] < 0) continue;
        copies = room->fields[1] == 0 ? (size_t)fdnum + 10 : 1;
        if (copies > (size_t)INT_MAX - required) return CG_MAP_INVALID_FORMAT;
        required += copies;
    }
    *capacity = requested_capacity > required ? requested_capacity : required;
    for (i = 0; i < rooms->count; ++i) {
        cg_house_room *room = &rooms->entries[i];
        const cg_map_file *source;
        size_t copies;
        size_t j;

        if (room->fields[2] < 0) continue;
        source = cg_map_registry_find(registry, 0, room->fields[2]);
        if (source == NULL || source->tiles == NULL || source->objects == NULL ||
            source->width == 0 || source->height == 0) continue;
        copies = room->fields[1] == 0 ? (size_t)fdnum + 10 : 1;
        if (next + copies >= *capacity) return CG_MAP_INVALID_FORMAT;
        room->fields[15] = (int)next;
        room->fields[17] = -1;
        for (j = 0; j < copies; ++j) {
            cg_map_file *map;
            cg_map_result result = cg_map_file_clone_house(source, (uint32_t)next,
                                                           room->fields[0], room->fields[7],
                                                           room->fields[8], name, &map);

            if (result != CG_MAP_OK) return result;
            result = cg_map_registry_add_house(registry, map, next);
            if (result != CG_MAP_OK) {
                cg_map_file_free(map);
                return result;
            }
            ++next;
            ++*created;
        }
        room->fields[16] = (int)(next - 1);
    }
    return CG_MAP_OK;
}

void cg_house_rooms_free(cg_house_rooms *table)
{
    if (table != NULL) {
        free(table->entries);
        free(table);
    }
}

