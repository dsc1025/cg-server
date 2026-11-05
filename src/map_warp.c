#include "map_warp.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

cg_map_result cg_map_warps_load(const char *path, cg_map_warps **out)
{
    char line[256];
    size_t capacity = 0;
    cg_map_warps *warps;
    FILE *file;

    if (path == NULL || out == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    file = fopen(path, "rb");
    if (file == NULL) {
        return CG_MAP_IO_ERROR;
    }
    warps = calloc(1, sizeof(*warps));
    if (warps == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        char *field;
        int values[6];
        size_t i;
        cg_map_warp *entry;

        if (line[0] == '#' || line[0] == '\n') {
            continue;
        }
        line[strcspn(line, "\r\n")] = '\0';
        field = strchr(line, '\t');
        if (field != NULL) {
            ++field;
        }
        for (i = 0; i < 6; ++i) {
            char *next;

            if (field == NULL) {
                break;
            }
            next = strchr(field, '\t');
            if (next != NULL) {
                *next++ = '\0';
            }
            values[i] = atoi(field);
            field = next;
        }
        if (i != 6) {
            continue;
        }
        if (warps->count == capacity) {
            size_t new_capacity;
            cg_map_warp *entries;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) {
                fclose(file);
                cg_map_warps_free(warps);
                return CG_MAP_NO_MEMORY;
            }
            new_capacity = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(warps->entries, new_capacity * sizeof(*entries));
            if (entries == NULL) {
                fclose(file);
                cg_map_warps_free(warps);
                return CG_MAP_NO_MEMORY;
            }
            warps->entries = entries;
            capacity = new_capacity;
            warps->capacity = capacity;
        }
        entry = &warps->entries[warps->count++];
        memset(entry, 0, sizeof(*entry));
        entry->source_floor = values[0];
        entry->source_x = values[1];
        entry->source_y = values[2];
        entry->destination_floor = values[3];
        entry->destination_x = values[4];
        entry->destination_y = values[5];
    }
    if (ferror(file)) {
        fclose(file);
        cg_map_warps_free(warps);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    *out = warps;
    return CG_MAP_OK;
}

void cg_map_warps_free(cg_map_warps *warps)
{
    if (warps == NULL) {
        return;
    }
    free(warps->entries);
    free(warps);
}

int cg_map_warps_valid(const cg_map_warps *warps, const cg_map_registry *registry)
{
    int valid;

    if (!cg_map_registry_lock(registry)) return 0;
    valid = warps != NULL && warps->count <= warps->capacity &&
        (warps->capacity == 0 || warps->entries != NULL);
    cg_map_registry_unlock(registry);
    return valid;
}

const cg_map_warp *cg_map_warps_find(const cg_map_warps *warps,
                                     const cg_map_registry *registry,
                                     int floor, int x, int y)
{
    return cg_map_warps_find_for_group(warps, registry, 0, floor, x, y);
}

static const cg_map_warp *find_for_group(const cg_map_warps *warps,
                                               const cg_map_registry *registry,
                                               unsigned int group, int floor, int x, int y)
{
    size_t i;

    if (warps == NULL || !cg_map_registry_contains(registry, group, floor, x, y)) {
        return NULL;
    }
    for (i = 0; i < warps->count; ++i) {
        const cg_map_warp *entry = &warps->entries[i];
        if (entry->source_group == group && entry->source_floor == floor &&
            entry->source_x == x && entry->source_y == y) {
            return entry;
        }
    }
    return NULL;
}

static cg_map_result add_warps(cg_map_warps *warps, const cg_map_registry *registry,
                               const cg_map_warp *forward, int sequence, int bidirectional)
{
    cg_map_warp pending[2];
    size_t count = bidirectional ? 2 : 1;
    size_t required;

    if (warps == NULL || registry == NULL || forward == NULL ||
        warps->count > warps->capacity ||
        (warps->capacity != 0 && warps->entries == NULL)) return CG_MAP_INVALID_ARGUMENT;
    pending[0] = *forward;
    if (!cg_map_registry_contains(registry, forward->source_group, forward->source_floor,
                                   forward->source_x, forward->source_y) ||
        !cg_map_warp_destination_exists(forward, registry)) return CG_MAP_INVALID_ARGUMENT;
    pending[0].sequence = sequence;
    pending[0].dynamic = 1;
    if (bidirectional) {
        pending[1] = pending[0];
        pending[1].source_group = forward->destination_group;
        pending[1].source_floor = forward->destination_floor;
        pending[1].source_x = forward->destination_x;
        pending[1].source_y = forward->destination_y;
        pending[1].destination_group = forward->source_group;
        pending[1].destination_floor = forward->source_floor;
        pending[1].destination_x = forward->source_x;
        pending[1].destination_y = forward->source_y;
        pending[1].source_image = forward->destination_image;
        pending[1].destination_image = forward->source_image;
        pending[1].condition_item = 0;
        pending[1].condition_flags[0] = 0;
        pending[1].condition_flags[1] = 0;
        pending[1].source_flag = forward->destination_flag;
        pending[1].destination_flag = forward->source_flag;
    }
    if (warps->count > SIZE_MAX - count) return CG_MAP_NO_MEMORY;
    required = warps->count + count;
    if (required > warps->capacity) {
        size_t capacity = warps->capacity == 0 ? 64 : warps->capacity;
        cg_map_warp *entries;

        if (required > SIZE_MAX / sizeof(*entries)) return CG_MAP_NO_MEMORY;
        while (capacity < required) {
            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) {
                capacity = required;
                break;
            }
            capacity *= 2;
        }
        if (capacity > SIZE_MAX / sizeof(*entries)) return CG_MAP_NO_MEMORY;
        entries = realloc(warps->entries, capacity * sizeof(*entries));
        if (entries == NULL) return CG_MAP_NO_MEMORY;
        warps->entries = entries;
        warps->capacity = capacity;
    }
    memcpy(&warps->entries[warps->count], pending, count * sizeof(*pending));
    warps->count = required;
    return CG_MAP_OK;
}

const cg_map_warp *cg_map_warps_find_for_group(const cg_map_warps *warps,
                                               const cg_map_registry *registry,
                                               unsigned int group, int floor, int x, int y)
{
    const cg_map_warp *warp;

    if (!cg_map_registry_lock(registry)) return NULL;
    warp = find_for_group(warps, registry, group, floor, x, y);
    cg_map_registry_unlock(registry);
    return warp;
}

cg_map_result cg_map_warps_add(cg_map_warps *warps, const cg_map_registry *registry,
                               const cg_map_warp *forward, int sequence, int bidirectional)
{
    cg_map_result result;

    if (!cg_map_registry_lock(registry)) return CG_MAP_INVALID_ARGUMENT;
    result = add_warps(warps, registry, forward, sequence, bidirectional);
    cg_map_registry_unlock(registry);
    return result;
}

size_t cg_map_warps_release_dungeon(cg_map_warps *warps, int sequence, int floor)
{
    size_t retained = 0;
    size_t removed;
    size_t i;

    if (warps == NULL) return 0;
    for (i = 0; i < warps->count; ++i) {
        const cg_map_warp *entry = &warps->entries[i];

        if (entry->dynamic && entry->sequence == sequence &&
            ((entry->source_group == 1 && entry->source_floor == floor) ||
             (entry->destination_group == 1 && entry->destination_floor == floor))) continue;
        if (retained != i) warps->entries[retained] = *entry;
        ++retained;
    }
    removed = warps->count - retained;
    warps->count = retained;
    return removed;
}

int cg_map_warp_destination_exists(const cg_map_warp *warp,
                                   const cg_map_registry *registry)
{
    return warp != NULL &&
           cg_map_registry_contains(registry, warp->destination_group, warp->destination_floor,
                                    warp->destination_x, warp->destination_y);
}
