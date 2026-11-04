#include "dungeon_fixed_floor.h"

#include <limits.h>
#include <string.h>

static int tile_id(int value, uint16_t *out)
{
    if (value > 200000) value -= 200000;
    if (value < 0 || value >= UINT16_MAX) return 0;
    *out = (uint16_t)value;
    return 1;
}

static int apply_ground_border(cg_map_file *map, const cg_dungeon_border *border,
                                 cg_dungeon_mt_random *random)
{
    cg_dungeon_border_rule_context rule;
    int x;
    int y;

    rule.border = border;
    rule.random = cg_dungeon_border_mt_random;
    rule.random_context = random;
    for (y = 1; y < map->height - 1; ++y) {
        for (x = 1; x < map->width - 1; ++x) {
            int neighborhood[9];
            int result;
            int dx;
            int dy;
            size_t index = (size_t)y * map->width + (size_t)x;

            for (dy = -1; dy <= 1; ++dy) {
                for (dx = -1; dx <= 1; ++dx) {
                    neighborhood[(dy + 1) * 3 + dx + 1] =
                        map->tiles[(size_t)(y + dy) * map->width + (size_t)(x + dx)];
                }
            }
            if (cg_dungeon_border_rule(&rule, neighborhood, &result) != 1) return 0;
            if ((result >= 1001 && result <= 9999) ||
                (result >= 220000 && result <= 229999)) {
                map->tiles[index] = (uint16_t)result;
            } else if (result >= 10000 && result <= 19999) {
                map->objects[index] = (uint16_t)result;
            }
        }
    }
    return 1;
}

cg_map_result cg_dungeon_fixed_floor_create(cg_dungeon_fixed_floor_kind kind,
                                             const cg_dungeon_config *config,
                                             uint32_t id, int sequence, int encounter_level,
                                             uint16_t encounter_index,
                                             const unsigned char name[64],
                                             const cg_dungeon_border *border,
                                             cg_dungeon_mt_random *random,
                                             cg_map_file **out)
{
    cg_map_file *map;
    cg_map_result result;
    uint16_t ground;
    uint16_t wall = 0;
    uint16_t object = 0;
    uint16_t width;
    uint16_t height;
    size_t i;
    int x;
    int y;

    if (config == NULL || name == NULL || out == NULL || id == 0 || id > INT_MAX ||
        (kind != CG_DUNGEON_NPC_FLOOR && kind != CG_DUNGEON_BOSS_FLOOR) ||
        (kind == CG_DUNGEON_BOSS_FLOOR && (border == NULL || random == NULL))) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    if (!tile_id(config->fields[19], &ground) ||
        (kind == CG_DUNGEON_BOSS_FLOOR &&
         (!tile_id(config->fields[20], &wall) || !tile_id(config->fields[26], &object)))) {
        return CG_MAP_INVALID_FORMAT;
    }
    width = kind == CG_DUNGEON_NPC_FLOOR ? 10 : 18;
    height = kind == CG_DUNGEON_NPC_FLOOR ? 10 : 22;
    result = cg_map_file_create_dungeon(id, width, height, &map);
    if (result != CG_MAP_OK) return result;
    map->dungeon_config_id = config->fields[0];
    map->sequence = sequence;
    map->encounter_level = encounter_level == 0 ? 1 : encounter_level;
    map->source_floor = 0;
    memcpy(map->name, name, sizeof(map->name));
    map->name[sizeof(map->name) - 1] = '\0';
    for (i = 0; i < map->cell_count; ++i) map->tiles[i] = ground;
    if (kind == CG_DUNGEON_BOSS_FLOOR) {
        for (y = 2; y <= 13; ++y) {
            for (x = 2; x <= 14; ++x) {
                if (y != 2 && y != 13 && x != 2 && x != 14) continue;
                i = (size_t)y * map->width + (size_t)x;
                if (object == 0) map->tiles[i] = wall;
                else map->objects[i] = object;
            }
        }
        if (!apply_ground_border(map, border, random)) {
            cg_map_file_free(map);
            return CG_MAP_INVALID_FORMAT;
        }
    }
    result = cg_map_file_set_dungeon_encounter(map, encounter_index);
    if (result != CG_MAP_OK) {
        cg_map_file_free(map);
        return result;
    }
    *out = map;
    return CG_MAP_OK;
}
