#include "map_tiles.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int present;
    int fields[CG_MAP_TILE_FIELD_COUNT];
} cg_map_tile;

struct cg_map_tiles {
    cg_map_tile entries[UINT16_MAX];
};

static void normalize_line(char *line)
{
    size_t in = 0;
    size_t out = 0;
    char previous = '\0';

    while (line[in] != '\0') {
        char current = line[in++];
        if (current == '\\') {
            line[out++] = current;
            if (line[in] == '\0') {
                break;
            }
            line[out++] = line[in++];
            previous = '\0';
        } else if (current != previous) {
            previous = current == ' ' || current == '\t' ? current : '\0';
            line[out++] = current;
        }
    }
    line[out] = '\0';
    if (line[0] == ' ' || line[0] == '\t') {
        memmove(line, line + 1, strlen(line));
    }
    for (in = 0; line[in] != '\0'; ++in) {
        if (line[in] == '\r' || line[in] == '\n') {
            line[in] = '\0';
            break;
        }
    }
}

static int read_field(const char *line, size_t field, char *value, size_t size)
{
    const char *end;
    size_t length;

    while (field-- != 0) {
        line = strchr(line, ' ');
        if (line == NULL) {
            return 0;
        }
        ++line;
    }
    end = strchr(line, ' ');
    length = end == NULL ? strlen(line) : (size_t)(end - line);
    if (length >= size) {
        length = size - 1;
    }
    memcpy(value, line, length);
    value[length] = '\0';
    return 1;
}

cg_map_result cg_map_tiles_load(const char *path, cg_map_tiles **out)
{
    char line[512];
    char value[64];
    cg_map_tiles *tiles;
    FILE *file;

    if (path == NULL || out == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    file = fopen(path, "rb");
    if (file == NULL) {
        return CG_MAP_IO_ERROR;
    }
    tiles = calloc(1, sizeof(*tiles));
    if (tiles == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        cg_map_tile *entry;
        int id;
        size_t field;

        normalize_line(line);
        if (line[0] == '#') {
            continue;
        }
        read_field(line, 0, value, sizeof(value));
        id = atoi(value);
        if (id >= 220000) {
            id -= 200000;
        } else if (id >= 20000) {
            continue;
        }
        if (id < 0 || id >= UINT16_MAX) {
            continue;
        }
        entry = &tiles->entries[id];
        memset(entry, 0, sizeof(*entry));
        entry->present = 1;
        entry->fields[CG_MAP_TILE_WALKABLE] = 1;
        for (field = 0; field < CG_MAP_TILE_FIELD_COUNT; ++field) {
            if (read_field(line, field + 1, value, sizeof(value))) {
                entry->fields[field] = atoi(value);
            }
        }
    }
    if (ferror(file)) {
        fclose(file);
        free(tiles);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    *out = tiles;
    return CG_MAP_OK;
}

void cg_map_tiles_free(cg_map_tiles *tiles)
{
    free(tiles);
}

int cg_map_tiles_get(const cg_map_tiles *tiles, uint16_t id, size_t field, int *value)
{
    if (tiles == NULL || value == NULL || id == UINT16_MAX || field >= CG_MAP_TILE_FIELD_COUNT ||
        !tiles->entries[id].present) {
        return 0;
    }
    *value = tiles->entries[id].fields[field];
    return 1;
}

int cg_map_cell_battle_resources(const cg_map_file *map, const cg_map_tiles *tiles,
                                  int x, int y, int resources[3])
{
    size_t index;
    size_t i;
    int pending[3] = {0};

    if (map == NULL || tiles == NULL || resources == NULL || map->tiles == NULL ||
        x < 0 || y < 0 || x >= map->width || y >= map->height) return 0;
    index = (size_t)y * map->width + (size_t)x;
    if (index >= map->cell_count) return 0;
    for (i = 0; i < 3; ++i) {
        cg_map_tiles_get(tiles, map->tiles[index], CG_MAP_TILE_BATTLEMAP + i, &pending[i]);
    }
    memcpy(resources, pending, sizeof(pending));
    return 1;
}

cg_map_result cg_map_file_validate_tiles(const cg_map_file *map, const cg_map_tiles *tiles)
{
    size_t i;

    if (map == NULL || tiles == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    if (map->extended) {
        return CG_MAP_OK;
    }
    if (map->tiles == NULL || map->objects == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    for (i = 0; i < map->cell_count; ++i) {
        uint16_t tile = map->tiles[i];
        uint16_t object = map->objects[i];
        if (tile == UINT16_MAX || object == UINT16_MAX ||
            !tiles->entries[tile].present || !tiles->entries[object].present) {
            return CG_MAP_INVALID_FORMAT;
        }
    }
    return CG_MAP_OK;
}

cg_map_result cg_map_file_set_walkable(cg_map_file *map, int x, int y, int value)
{
    size_t cell;
    size_t i;

    if (map == NULL || x < 0 || y < 0 || x > map->width || y > map->height ||
        map->walk_override_count > map->walk_override_capacity ||
        (map->walk_override_capacity != 0 && map->walk_overrides == NULL)) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    if (map->walk_override_capacity == 0) {
        cg_map_walk_override *entries = realloc(map->walk_overrides, 16 * sizeof(*entries));

        if (entries == NULL) return CG_MAP_NO_MEMORY;
        map->walk_overrides = entries;
        map->walk_override_capacity = 16;
    }
    cell = (size_t)y * map->width + (size_t)x;
    for (i = 0; i < map->walk_override_count; ++i) {
        if (map->walk_overrides[i].cell == cell) break;
    }
    if (value != -1 && value != 1) {
        if (i < map->walk_override_count) {
            memmove(map->walk_overrides + i, map->walk_overrides + i + 1,
                    (map->walk_override_count - i - 1) * sizeof(*map->walk_overrides));
            --map->walk_override_count;
        }
        return CG_MAP_OK;
    }
    if (i == map->walk_override_count) {
        if (map->walk_override_count == map->walk_override_capacity) {
            size_t capacity;
            cg_map_walk_override *entries;

            if (map->walk_override_capacity > SIZE_MAX / 2 / sizeof(*entries)) {
                return CG_MAP_NO_MEMORY;
            }
            capacity = map->walk_override_capacity == 0 ? 16 : map->walk_override_capacity * 2;
            entries = realloc(map->walk_overrides, capacity * sizeof(*entries));
            if (entries == NULL) return CG_MAP_NO_MEMORY;
            map->walk_overrides = entries;
            map->walk_override_capacity = capacity;
        }
        map->walk_overrides[i].cell = cell;
        ++map->walk_override_count;
    }
    map->walk_overrides[i].value = value == -1 ? -2 : 1;
    return CG_MAP_OK;
}

int cg_map_step_walkable(const cg_map_file *map, const cg_map_tiles *tiles,
                            int x, int y, int direction)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    unsigned facing = (uint32_t)direction & 7u;
    uint32_t x_bits = (uint32_t)x + (uint32_t)offsets[facing][0];
    uint32_t y_bits = (uint32_t)y + (uint32_t)offsets[facing][1];
    int next_x = x_bits <= INT32_MAX ? (int32_t)x_bits : -1 - (int32_t)(UINT32_MAX - x_bits);
    int next_y = y_bits <= INT32_MAX ? (int32_t)y_bits : -1 - (int32_t)(UINT32_MAX - y_bits);
    int horizontal;
    int vertical;

    if (!cg_map_cell_walkable(map, tiles, next_x, next_y, -1)) return 0;
    if (offsets[facing][0] == 0 || offsets[facing][1] == 0) return 1;
    horizontal = cg_map_cell_walkable(map, tiles, next_x, y, -1);
    vertical = cg_map_cell_walkable(map, tiles, x, next_y, -1);
    return horizontal && vertical;
}

int cg_map_cell_walkable(const cg_map_file *map, const cg_map_tiles *tiles,
                         int x, int y, int override)
{
    size_t index;
    size_t i;
    int property;

    if (map == NULL || x < 0 || y < 0 || x >= map->width || y >= map->height) {
        return 0;
    }
    index = (size_t)y * map->width + (size_t)x;
    if (index >= map->cell_count) {
        return 0;
    }
    if (override != -1) {
        return override > 0;
    }
    if (map->walk_override_count > map->walk_override_capacity ||
        (map->walk_override_capacity != 0 && map->walk_overrides == NULL)) return 0;
    for (i = 0; i < map->walk_override_count; ++i) {
        if (map->walk_overrides[i].cell == index && map->walk_overrides[i].value != -1) {
            return map->walk_overrides[i].value > 0;
        }
    }
    if (map->extended) {
        return map->collision == NULL || (map->collision[index] & 0x0100) == 0;
    }
    if (map->tiles == NULL || map->objects == NULL ||
        !cg_map_tiles_get(tiles, map->objects[index], CG_MAP_TILE_WALKABLE, &property)) {
        return 0;
    }
    if (property == 2) {
        return 1;
    }
    if (property != 1 || map->tiles[index] == 0 ||
        !cg_map_tiles_get(tiles, map->tiles[index], CG_MAP_TILE_WALKABLE, &property)) {
        return 0;
    }
    return property == 1;
}
