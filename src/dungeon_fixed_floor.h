#ifndef CG_DUNGEON_FIXED_FLOOR_H
#define CG_DUNGEON_FIXED_FLOOR_H

#include "dungeon_config.h"

typedef enum {
    CG_DUNGEON_NPC_FLOOR,
    CG_DUNGEON_BOSS_FLOOR
} cg_dungeon_fixed_floor_kind;

cg_map_result cg_dungeon_fixed_floor_create(cg_dungeon_fixed_floor_kind kind,
                                             const cg_dungeon_config *config,
                                             uint32_t id, int sequence, int encounter_level,
                                             uint16_t encounter_index,
                                             const unsigned char name[64],
                                             const cg_dungeon_border *border,
                                             cg_dungeon_mt_random *random,
                                             cg_map_file **out);

#endif
