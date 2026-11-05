#ifndef CG_NPC_MINE_MASTER_H
#define CG_NPC_MINE_MASTER_H

#include <stdint.h>
#include "map_objects.h"
#include "item_pool.h"

typedef struct {
    int32_t positions[3][4];
    int32_t mode;
    int polling;
} cg_npc_mine_master_config;

int cg_npc_mine_master_parse(const char *argument, cg_npc_mine_master_config *out);
int cg_npc_mine_master_find_marker(const cg_npc_mine_master_config *config,
                                     const cg_map_objects *objects, cg_item_pool *items);

#endif
