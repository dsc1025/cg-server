#ifndef CG_MAP_TILES_H
#define CG_MAP_TILES_H

#include "map_file.h"

/* Historical MAP_DATAINT slots; effect fields remain raw data. */
typedef enum {
    CG_MAP_TILE_WIDTH = 0,
    CG_MAP_TILE_HEIGHT = 1,
    CG_MAP_TILE_WALKABLE = 2,
    CG_MAP_TILE_HAVEHEIGHT = 3,
    CG_MAP_TILE_DEFENCE = 4,
    CG_MAP_TILE_INTODAMAGE = 5,
    CG_MAP_TILE_OUTOFDAMAGE = 6,
    CG_MAP_TILE_SETED_BATTLEMAP = 7,
    CG_MAP_TILE_BATTLEMAP = 8,
    CG_MAP_TILE_BATTLEMAP2 = 9,
    CG_MAP_TILE_BATTLEMAP3 = 10,
    CG_MAP_TILE_INTODARKNESS = 11,
    CG_MAP_TILE_INTOCONFUSION = 12,
    CG_MAP_TILE_OUTOFPOISON = 13,
    CG_MAP_TILE_OUTOFPARALYSIS = 14,
    CG_MAP_TILE_OUTOFSILENCE = 15,
    CG_MAP_TILE_OUTOFSTONE = 16,
    CG_MAP_TILE_OUTOFDARKNESS = 17,
    CG_MAP_TILE_OUTOFCONFUSION = 18,
    CG_MAP_TILE_FIELD_COUNT = 19
} cg_map_tile_field;

typedef struct cg_map_tiles cg_map_tiles;

cg_map_result cg_map_tiles_load(const char *path, cg_map_tiles **out);
void cg_map_tiles_free(cg_map_tiles *tiles);
int cg_map_tiles_get(const cg_map_tiles *tiles, uint16_t id, size_t field, int *value);
int cg_map_cell_battle_resources(const cg_map_file *map, const cg_map_tiles *tiles,
                                  int x, int y, int resources[3]);
cg_map_result cg_map_file_validate_tiles(const cg_map_file *map, const cg_map_tiles *tiles);
int cg_map_cell_walkable(const cg_map_file *map, const cg_map_tiles *tiles,
                         int x, int y, int override);
/* Terrain only; diagonal steps require both orthogonal neighbors as well as the destination. */
int cg_map_step_walkable(const cg_map_file *map, const cg_map_tiles *tiles,
                            int x, int y, int direction);
cg_map_result cg_map_file_set_walkable(cg_map_file *map, int x, int y, int value);

#endif
