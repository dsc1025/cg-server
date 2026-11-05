#ifndef CG_NPC_STAND_ENEMY_H
#define CG_NPC_STAND_ENEMY_H

#include <stdint.h>
#include <stddef.h>

typedef struct {
    uint32_t word_850;
    uint16_t words_85c[4];
} cg_npc_stand_enemy_options;

int cg_npc_stand_enemy_parse_options(const char *argument, cg_npc_stand_enemy_options *out);
int cg_npc_stand_enemy_dungeon_argument(const char *argument, const int32_t destination[4],
                                          int32_t template_floor, const int32_t template_position[2],
                                          int32_t notification, char *out, size_t capacity);

#endif
