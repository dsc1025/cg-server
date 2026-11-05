#ifndef CG_NPC_BOSS_BOX_H
#define CG_NPC_BOSS_BOX_H

#include <stdint.h>

typedef struct {
    int32_t fields[6];
} cg_npc_boss_box_config;

int cg_npc_boss_box_parse(const char *argument, cg_npc_boss_box_config *out);

#endif
