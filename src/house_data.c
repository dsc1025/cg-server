#define _POSIX_C_SOURCE 200809L

#include "house_data.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int cg_house_master_parse(const char *argument, cg_house_master_config *out)
{
    cg_house_master_config pending;
    int32_t *fields[] = {
        &pending.marker[0], &pending.location[0][0], &pending.location[0][1],
        &pending.location[0][2], &pending.location[0][3], &pending.marker[1],
        &pending.location[1][0], &pending.location[1][1], &pending.location[1][2],
        &pending.location[1][3], &pending.room_id, &pending.deed_id
    };
    const char separators[] = "|,,,||,,,|||";

    if (argument == NULL || out == NULL) return 0;
    for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); ++i) {
        char *end;
        long value;

        if (*argument < '0' || *argument > '9') return 0;
        errno = 0;
        value = strtol(argument, &end, 10);
        if (errno != 0 || value < 0 || value > INT32_MAX) return 0;
        *fields[i] = (int32_t)value;
        if (i + 1 == sizeof(fields) / sizeof(fields[0]) && *end == '\0') {
            argument = end;
            break;
        }
        if (*end != separators[i]) return 0;
        argument = end + 1;
    }
    if (*argument != '\0') return 0;
    *out = pending;
    return 1;
}

static int contract_path(char *path, size_t capacity, const char *directory,
                            int floor, int x, int y)
{
    int length;

    if (directory == NULL || *directory == '\0' || floor < 0 || x < 0 || y < 0) return 0;
    length = snprintf(path, capacity, "%s/%d_%d_%d", directory, floor, x, y);
    return length >= 0 && (size_t)length < capacity;
}

cg_map_result cg_house_contract_remove(const char *directory, int floor, int x, int y)
{
    char path[1024];

    if (!contract_path(path, sizeof(path), directory, floor, x, y)) return CG_MAP_INVALID_ARGUMENT;
    if (unlink(path) != 0 && errno != ENOENT) return CG_MAP_IO_ERROR;
    return CG_MAP_OK;
}

static int contract_line(FILE *file, char *out, size_t capacity)
{
    size_t used = 0;
    int byte;

    while ((byte = fgetc(file)) != EOF && byte != '\n') {
        if (byte == '\r') {
            byte = fgetc(file);
            if (byte != '\n') return 0;
            break;
        }
        if (byte == '\0' || used + 1 >= capacity) return 0;
        out[used++] = (char)byte;
    }
    out[used] = '\0';
    return !ferror(file) && used != 0;
}

static int contract_integer(FILE *file, int32_t *out)
{
    char line[32];
    char *end;
    long value;

    if (!contract_line(file, line, sizeof(line))) return 0;
    errno = 0;
    value = strtol(line, &end, 10);
    if (errno != 0 || end == line || *end != '\0' || value < 0 || value > INT32_MAX) return 0;
    *out = (int32_t)value;
    return 1;
}

cg_map_result cg_house_contract_load(const char *directory, int floor, int x, int y,
                                        cg_house_contract *out)
{
    cg_house_contract pending = {0};
    char path[1024];
    FILE *file;
    int valid;
    int failed;

    if (out == NULL || !contract_path(path, sizeof(path), directory, floor, x, y)) return CG_MAP_INVALID_ARGUMENT;
    file = fopen(path, "rb");
    if (file == NULL) return errno == ENOENT ? CG_MAP_NOT_FOUND : CG_MAP_IO_ERROR;
    valid = contract_line(file, pending.cdkey, sizeof(pending.cdkey)) &&
            contract_integer(file, &pending.registration) &&
            contract_line(file, pending.character_name, sizeof(pending.character_name)) &&
            contract_integer(file, &pending.expires) &&
            contract_line(file, pending.identifier, sizeof(pending.identifier)) &&
            fgetc(file) == EOF;
    failed = ferror(file);
    if (fclose(file) != 0 || failed) return CG_MAP_IO_ERROR;
    if (!valid) return CG_MAP_INVALID_FORMAT;
    *out = pending;
    return CG_MAP_OK;
}

static int contract_text_valid(const char *text, size_t capacity)
{
    return *text != '\0' && memchr(text, '\0', capacity) != NULL && strpbrk(text, "\r\n") == NULL;
}

cg_map_result cg_house_contract_store(const char *directory, int floor, int x, int y,
                                        const cg_house_contract *contract)
{
    char path[1024];
    char temporary[sizeof(path) + 16];
    int descriptor;
    FILE *file;
    int failed;

    if (contract == NULL || !contract_path(path, sizeof(path), directory, floor, x, y) ||
        contract->registration < 0 || contract->expires < 0 ||
        !contract_text_valid(contract->cdkey, sizeof(contract->cdkey)) ||
        !contract_text_valid(contract->character_name, sizeof(contract->character_name)) ||
        !contract_text_valid(contract->identifier, sizeof(contract->identifier))) return CG_MAP_INVALID_ARGUMENT;
    snprintf(temporary, sizeof(temporary), "%s.XXXXXX", path);
    descriptor = mkstemp(temporary);
    if (descriptor < 0) return CG_MAP_IO_ERROR;
    file = fdopen(descriptor, "wb");
    if (file == NULL) {
        close(descriptor);
        unlink(temporary);
        return CG_MAP_IO_ERROR;
    }
    failed = fprintf(file, "%s\n%d\n%s\n%d\n%s\n", contract->cdkey, (int)contract->registration,
                        contract->character_name, (int)contract->expires, contract->identifier) < 0 ||
             fflush(file) != 0 || fsync(descriptor) != 0;
    if (fclose(file) != 0) failed = 1;
    if (failed || rename(temporary, path) != 0) {
        unlink(temporary);
        return CG_MAP_IO_ERROR;
    }
    return CG_MAP_OK;
}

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

