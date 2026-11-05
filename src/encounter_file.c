#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "encounter_file.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int initialize_mutex(cg_encounter_file *encounters)
{
    pthread_mutexattr_t attributes;

    if (pthread_mutexattr_init(&attributes) != 0) return 0;
    encounters->mutex = malloc(sizeof(*encounters->mutex));
    if (encounters->mutex == NULL ||
        pthread_mutexattr_settype(&attributes, PTHREAD_MUTEX_RECURSIVE) != 0 ||
        pthread_mutex_init(encounters->mutex, &attributes) != 0) {
        free(encounters->mutex);
        encounters->mutex = NULL;
        pthread_mutexattr_destroy(&attributes);
        return 0;
    }
    pthread_mutexattr_destroy(&attributes);
    return 1;
}

int cg_encounter_file_lock(const cg_encounter_file *encounters)
{
    return encounters != NULL && encounters->mutex != NULL && pthread_mutex_lock(encounters->mutex) == 0;
}

void cg_encounter_file_unlock(const cg_encounter_file *encounters)
{
    if (encounters != NULL && encounters->mutex != NULL) pthread_mutex_unlock(encounters->mutex);
}

static int field_value(const char *text, int delimited)
{
    char field[256];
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

cg_map_result cg_encounter_file_load(const char *path, cg_encounter_file **out)
{
    return cg_encounter_file_load_with_dungeons(path, out, NULL, NULL);
}

cg_map_result cg_encounter_file_load_with_dungeons(const char *path, cg_encounter_file **out,
                                                   cg_encounter_dungeon_lookup lookup,
                                                   void *context)
{
    char line[1024];
    size_t capacity = 0;
    cg_encounter_file *encounters;
    FILE *file;

    if (path == NULL || out == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    file = fopen(path, "rb");
    if (file == NULL) {
        return CG_MAP_IO_ERROR;
    }
    encounters = calloc(1, sizeof(*encounters));
    if (encounters == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    if (!initialize_mutex(encounters)) {
        fclose(file);
        cg_encounter_file_free(encounters);
        return CG_MAP_NO_MEMORY;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        cg_encounter_record record = {{0}};
        char *field;
        size_t i;
        int duplicate = 0;

        if (line[0] == '#' || line[0] == '\n') {
            continue;
        }
        line[strcspn(line, "\r\n")] = '\0';
        for (i = 14; i < 34; ++i) {
            record.fields[i] = -1;
        }
        field = line;
        for (i = 0; i < 36 && field != NULL; ++i) {
            char *next = strchr(field, '\t');

            if (next != NULL) {
                *next++ = '\0';
            }
            if (i < 14 || field[0] != '\0') {
                record.fields[i] = field_value(field, next != NULL);
            }
            field = next;
        }
        if (i < 14 || record.fields[10] < 1 || record.fields[10] > 10) {
            continue;
        }
        if (record.fields[8] > record.fields[9]) {
            int value = record.fields[8];
            record.fields[8] = record.fields[9];
            record.fields[9] = value;
        }
        for (i = 14; i < 24 && !duplicate; ++i) {
            size_t j;
            if (record.fields[i] == -1) {
                continue;
            }
            for (j = i + 1; j < 24; ++j) {
                if (record.fields[i] == record.fields[j]) {
                    duplicate = 1;
                    break;
                }
            }
        }
        if (duplicate || (record.fields[2] == 1 &&
                          (lookup == NULL || !lookup(context, record.fields[0],
                                                     record.fields[1])))) {
            continue;
        }
        if (encounters->count == capacity) {
            size_t new_capacity;
            cg_encounter_record *entries;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) {
                fclose(file);
                cg_encounter_file_free(encounters);
                return CG_MAP_NO_MEMORY;
            }
            new_capacity = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(encounters->entries, new_capacity * sizeof(*entries));
            if (entries == NULL) {
                fclose(file);
                cg_encounter_file_free(encounters);
                return CG_MAP_NO_MEMORY;
            }
            encounters->entries = entries;
            capacity = new_capacity;
        }
        encounters->entries[encounters->count++] = record;
    }
    if (ferror(file)) {
        fclose(file);
        cg_encounter_file_free(encounters);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    encounters->base_count = encounters->count;
    *out = encounters;
    return CG_MAP_OK;
}

static cg_map_result save_dungeons(const char *path,
                                               const cg_encounter_file *encounters)
{
    FILE *file;
    size_t i;
    int failed = 0;

    if (path == NULL || encounters == NULL ||
        (encounters->count != 0 && encounters->entries == NULL)) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    file = fopen(path, "wb");
    if (file == NULL) return CG_MAP_IO_ERROR;
    for (i = 0; i < encounters->count && !failed; ++i) {
        const cg_encounter_record *record = &encounters->entries[i];
        int fields[36];
        size_t j;

        if ((encounters->active != NULL && !encounters->active[i]) ||
            record->fields[2] != 1) continue;
        memcpy(fields, record->fields, sizeof(fields));
        if (fields[4] > fields[6]) {
            int value = fields[4];

            fields[4] = fields[6];
            fields[6] = value;
        }
        if (fields[5] > fields[7]) {
            int value = fields[5];

            fields[5] = fields[7];
            fields[7] = value;
        }
        for (j = 0; j < 36; ++j) {
            if (fprintf(file, "%d\t", fields[j]) < 0) {
                failed = 1;
                break;
            }
        }
        if (!failed && fputc('\n', file) == EOF) failed = 1;
    }
    if (fclose(file) != 0) failed = 1;
    return failed ? CG_MAP_IO_ERROR : CG_MAP_OK;
}

void cg_encounter_file_free(cg_encounter_file *encounters)
{
    if (encounters == NULL) {
        return;
    }
    free(encounters->entries);
    free(encounters->active);
    if (encounters->mutex != NULL) {
        pthread_mutex_destroy(encounters->mutex);
        free(encounters->mutex);
    }
    free(encounters);
}

static cg_map_result bind_map(const cg_encounter_file *encounters,
                                         unsigned int group, cg_map_file *map)
{
    uint16_t *indices;
    int level;
    size_t i;

    if (encounters == NULL || map == NULL || group >= 6 || map->id > INT_MAX ||
        encounters->count > UINT16_MAX ||
        (encounters->count != 0 && encounters->entries == NULL) ||
        map->width == 0 || map->height == 0 ||
        map->cell_count != (size_t)map->width * map->height ||
        map->cell_count > SIZE_MAX / sizeof(*indices)) return CG_MAP_INVALID_ARGUMENT;
    indices = malloc(map->cell_count * sizeof(*indices));
    if (indices == NULL) return CG_MAP_NO_MEMORY;
    memset(indices, 0xff, map->cell_count * sizeof(*indices));
    level = map->encounter_level;
    for (i = 0; i < encounters->count; ++i) {
        const cg_encounter_record *entry = &encounters->entries[i];
        int left;
        int top;
        int64_t right;
        int64_t bottom;
        int x;
        int y;

        if ((encounters->active != NULL && !encounters->active[i]) ||
            entry->fields[2] != (int)group || entry->fields[3] != (int)map->id) continue;
        left = entry->fields[4] < entry->fields[6] ? entry->fields[4] : entry->fields[6];
        right = entry->fields[4] > entry->fields[6] ? entry->fields[4] : entry->fields[6];
        top = entry->fields[5] < entry->fields[7] ? entry->fields[5] : entry->fields[7];
        bottom = entry->fields[5] > entry->fields[7] ? entry->fields[5] : entry->fields[7];
        if (!map->extended) {
            ++right;
            ++bottom;
        }
        if (left < 0) left = 0;
        if (top < 0) top = 0;
        if (right > map->width) right = map->width;
        if (bottom > map->height) bottom = map->height;
        for (y = top; y < bottom; ++y) {
            for (x = left; x < right; ++x) {
                size_t cell = (size_t)y * map->width + (size_t)x;
                uint16_t previous = indices[cell];
                uint32_t sum;

                if (previous != 0 && previous < encounters->count &&
                    entry->fields[11] <= encounters->entries[previous].fields[11]) continue;
                indices[cell] = (uint16_t)i;
                sum = (uint32_t)entry->fields[34] + (uint32_t)entry->fields[35];
                level = sum <= INT_MAX ? (int)sum : -1 - (int)(UINT32_MAX - sum);
            }
        }
    }
    free(map->encounters);
    map->encounters = indices;
    map->encounter_level = level;
    return CG_MAP_OK;
}

static int find_id(const cg_encounter_file *encounters, int id, size_t *index)
{
    size_t i;

    if (encounters == NULL || index == NULL) return 0;
    for (i = 0; i < encounters->count; ++i) {
        if ((encounters->active == NULL || encounters->active[i]) &&
            encounters->entries[i].fields[0] == id) {
            *index = i;
            return 1;
        }
    }
    return 0;
}

static cg_map_result reserve_entries(cg_encounter_file *encounters, size_t capacity)
{
    cg_encounter_record *entries;
    unsigned char *active;

    if (encounters == NULL || capacity < encounters->count || capacity > UINT16_MAX ||
        capacity > SIZE_MAX / sizeof(*entries) || encounters->base_count > encounters->count ||
        (encounters->count != 0 && encounters->entries == NULL)) return CG_MAP_INVALID_ARGUMENT;
    if (capacity == 0) {
        encounters->fixed_capacity = 1;
        return CG_MAP_OK;
    }
    entries = calloc(capacity, sizeof(*entries));
    active = calloc(capacity, sizeof(*active));
    if (entries == NULL || active == NULL) {
        free(entries);
        free(active);
        return CG_MAP_NO_MEMORY;
    }
    if (encounters->count != 0) {
        memcpy(entries, encounters->entries, encounters->count * sizeof(*entries));
        if (encounters->active == NULL) memset(active, 1, encounters->count);
        else memcpy(active, encounters->active, encounters->count);
    }
    free(encounters->entries);
    free(encounters->active);
    encounters->entries = entries;
    encounters->active = active;
    encounters->count = capacity;
    encounters->fixed_capacity = 1;
    return CG_MAP_OK;
}

static cg_map_result count_encounters(const char *path, int optional, size_t *count)
{
    FILE *file;
    char line[1024];
    int failed;

    if (path == NULL) return optional ? CG_MAP_OK : CG_MAP_INVALID_ARGUMENT;
    file = fopen(path, "rb");
    if (file == NULL) return optional ? CG_MAP_OK : CG_MAP_IO_ERROR;
    while (fgets(line, sizeof(line), file) != NULL) {
        if (line[0] == '#' || line[0] == '\n') continue;
        if (*count == UINT16_MAX) {
            fclose(file);
            return CG_MAP_INVALID_FORMAT;
        }
        ++*count;
    }
    failed = ferror(file);
    if (fclose(file) != 0) failed = 1;
    return failed ? CG_MAP_IO_ERROR : CG_MAP_OK;
}

cg_map_result cg_encounter_file_reserve_paths(cg_encounter_file *encounters, const char *base_path,
                                                const char *stored_path, size_t reserve)
{
    cg_map_result result;
    size_t count = reserve;

    if (encounters == NULL || reserve > UINT16_MAX) return CG_MAP_INVALID_ARGUMENT;
    result = count_encounters(base_path, 0, &count);
    if (result != CG_MAP_OK) return result;
    result = count_encounters(stored_path, 1, &count);
    if (result != CG_MAP_OK) return result;
    return cg_encounter_file_reserve(encounters, count);
}

static int clone_dungeon(cg_encounter_file *encounters, size_t source,
                                     int id, int sequence, int floor, int value1, int value2,
                                     int width, int height, size_t *index)
{
    cg_encounter_record copy;
    size_t slot;

    if (encounters == NULL || index == NULL || source >= encounters->count ||
        (encounters->active != NULL && !encounters->active[source])) return 0;
    copy = encounters->entries[source];
    for (slot = 0; slot < encounters->count; ++slot) {
        if (encounters->active != NULL && !encounters->active[slot]) break;
    }
    if (slot > UINT16_MAX) return 0;
    if (slot == encounters->count && encounters->fixed_capacity) return 0;
    if (slot == encounters->count) {
        cg_encounter_record *entries;
        unsigned char *active;

        if (slot == SIZE_MAX || slot + 1 > SIZE_MAX / sizeof(*entries)) return 0;
        active = malloc(slot + 1);
        if (active == NULL) return 0;
        if (encounters->active == NULL) {
            memset(active, 1, slot);
        } else {
            memcpy(active, encounters->active, slot);
        }
        entries = realloc(encounters->entries, (slot + 1) * sizeof(*entries));
        if (entries == NULL) {
            free(active);
            return 0;
        }
        free(encounters->active);
        encounters->active = active;
        encounters->entries = entries;
        encounters->count = slot + 1;
    }
    copy.fields[0] = id;
    copy.fields[1] = sequence;
    copy.fields[2] = 1;
    copy.fields[3] = floor;
    copy.fields[4] = 0;
    copy.fields[5] = 0;
    copy.fields[6] = width;
    copy.fields[7] = height;
    copy.fields[34] = value1;
    copy.fields[35] = value2;
    encounters->entries[slot] = copy;
    encounters->active[slot] = 1;
    *index = slot;
    return 1;
}

static int set_dungeon_floor(cg_encounter_file *encounters, size_t index,
                                        int floor, int width, int height)
{
    if (encounters == NULL || encounters->active == NULL ||
        index >= encounters->count || !encounters->active[index] ||
        encounters->entries[index].fields[2] != 1) return 0;
    encounters->entries[index].fields[3] = floor;
    encounters->entries[index].fields[4] = 0;
    encounters->entries[index].fields[5] = 0;
    encounters->entries[index].fields[6] = width;
    encounters->entries[index].fields[7] = height;
    return 1;
}

static int release_dungeon(cg_encounter_file *encounters, size_t index)
{
    if (encounters == NULL || encounters->active == NULL ||
        index >= encounters->count || !encounters->active[index] ||
        encounters->entries[index].fields[2] != 1) return 0;
    encounters->active[index] = 0;
    return 1;
}

static cg_map_result release_sequence(cg_encounter_file *encounters,
                                                  int id, int sequence, size_t *released)
{
    size_t count = 0;
    size_t i;

    if (encounters == NULL || released == NULL ||
        (encounters->count != 0 && encounters->entries == NULL)) return CG_MAP_INVALID_ARGUMENT;
    for (i = 0; i < encounters->count; ++i) {
        const cg_encounter_record *record = &encounters->entries[i];

        if ((encounters->active == NULL || encounters->active[i]) &&
            record->fields[0] == id && record->fields[1] == sequence &&
            record->fields[2] == 1) ++count;
    }
    if (count != 0) {
        if (encounters->active == NULL) {
            unsigned char *active = malloc(encounters->count);

            if (active == NULL) return CG_MAP_NO_MEMORY;
            memset(active, 1, encounters->count);
            encounters->active = active;
        }
        for (i = 0; i < encounters->count; ++i) {
            const cg_encounter_record *record = &encounters->entries[i];

            if (record->fields[0] == id && record->fields[1] == sequence &&
                record->fields[2] == 1) encounters->active[i] = 0;
        }
    }
    *released = count;
    return CG_MAP_OK;
}

int cg_encounter_file_clone_dungeon(cg_encounter_file *encounters, size_t source,
                                     int id, int sequence, int floor, int value1, int value2,
                                     int width, int height, size_t *index)
{
    int result;

    if (!cg_encounter_file_lock(encounters)) return 0;
    result = clone_dungeon(encounters, source, id, sequence, floor, value1, value2, width, height, index);
    cg_encounter_file_unlock(encounters);
    return result;
}

int cg_encounter_file_set_dungeon_floor(cg_encounter_file *encounters, size_t index,
                                        int floor, int width, int height)
{
    int result;

    if (!cg_encounter_file_lock(encounters)) return 0;
    result = set_dungeon_floor(encounters, index, floor, width, height);
    cg_encounter_file_unlock(encounters);
    return result;
}

int cg_encounter_file_release_dungeon(cg_encounter_file *encounters, size_t index)
{
    int result;

    if (!cg_encounter_file_lock(encounters)) return 0;
    result = release_dungeon(encounters, index);
    cg_encounter_file_unlock(encounters);
    return result;
}

cg_map_result cg_encounter_file_release_sequence(cg_encounter_file *encounters,
                                                  int id, int sequence, size_t *released)
{
    cg_map_result result;

    if (!cg_encounter_file_lock(encounters)) return CG_MAP_INVALID_ARGUMENT;
    result = release_sequence(encounters, id, sequence, released);
    cg_encounter_file_unlock(encounters);
    return result;
}

static const cg_encounter_record *find_at(const cg_encounter_file *encounters,
                                                     const cg_map_registry *registry,
                                                     unsigned int group, int floor,
                                                     int x, int y)
{
    const cg_map_file *map;
    uint16_t selected = UINT16_MAX;
    size_t i;

    if (encounters == NULL || !cg_map_registry_contains(registry, group, floor, x, y)) {
        return NULL;
    }
    map = cg_map_registry_find(registry, group, floor);
    if (map->encounters != NULL) {
        size_t index = (size_t)y * map->width + (size_t)x;
        uint16_t encounter_index = map->encounters[index];

        return encounter_index < encounters->count &&
               (encounters->active == NULL || encounters->active[encounter_index]) ?
               &encounters->entries[encounter_index] : NULL;
    }
    for (i = 0; i < encounters->count; ++i) {
        const cg_encounter_record *entry = &encounters->entries[i];
        int min_x = entry->fields[4] < entry->fields[6] ? entry->fields[4] : entry->fields[6];
        int max_x = entry->fields[4] > entry->fields[6] ? entry->fields[4] : entry->fields[6];
        int min_y = entry->fields[5] < entry->fields[7] ? entry->fields[5] : entry->fields[7];
        int max_y = entry->fields[5] > entry->fields[7] ? entry->fields[5] : entry->fields[7];

        if ((encounters->active != NULL && !encounters->active[i]) ||
            entry->fields[2] != (int)group || entry->fields[3] != floor ||
            x < min_x || y < min_y || x > max_x || y > max_y ||
            (map->extended && (x == max_x || y == max_y))) {
            continue;
        }
        if (selected != 0 && selected < encounters->count &&
            entry->fields[11] <= encounters->entries[selected].fields[11]) {
            continue;
        }
        selected = (uint16_t)i;
    }
    return selected < encounters->count ? &encounters->entries[selected] : NULL;
}

cg_map_result cg_encounter_file_save_dungeons(const char *path, const cg_encounter_file *encounters)
{
    cg_map_result result;

    if (!cg_encounter_file_lock(encounters)) return CG_MAP_INVALID_ARGUMENT;
    result = save_dungeons(path, encounters);
    cg_encounter_file_unlock(encounters);
    return result;
}

cg_map_result cg_encounter_file_bind_map(const cg_encounter_file *encounters, unsigned int group, cg_map_file *map)
{
    cg_map_result result;

    if (!cg_encounter_file_lock(encounters)) return CG_MAP_INVALID_ARGUMENT;
    result = bind_map(encounters, group, map);
    cg_encounter_file_unlock(encounters);
    return result;
}

int cg_encounter_file_find_id(const cg_encounter_file *encounters, int id, size_t *index)
{
    int result;

    if (!cg_encounter_file_lock(encounters)) return 0;
    result = find_id(encounters, id, index);
    cg_encounter_file_unlock(encounters);
    return result;
}

cg_map_result cg_encounter_file_reserve(cg_encounter_file *encounters, size_t capacity)
{
    cg_map_result result;

    if (!cg_encounter_file_lock(encounters)) return CG_MAP_INVALID_ARGUMENT;
    result = reserve_entries(encounters, capacity);
    cg_encounter_file_unlock(encounters);
    return result;
}

const cg_encounter_record *cg_encounter_file_find_at(const cg_encounter_file *encounters,
                                                     const cg_map_registry *registry,
                                                     unsigned int group, int floor, int x, int y)
{
    const cg_encounter_record *record;

    if (!cg_map_registry_lock(registry)) return NULL;
    if (!cg_encounter_file_lock(encounters)) {
        cg_map_registry_unlock(registry);
        return NULL;
    }
    record = find_at(encounters, registry, group, floor, x, y);
    cg_encounter_file_unlock(encounters);
    cg_map_registry_unlock(registry);
    return record;
}
