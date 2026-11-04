#ifndef CG_MAP_BATTLE_RESOURCE_H
#define CG_MAP_BATTLE_RESOURCE_H

#include "map_registry.h"

typedef int (*cg_map_resource_random)(void *context, int minimum, int maximum);

typedef struct {
    int option;
    const int *floors;
    size_t count;
} cg_map_duel_policy;

int cg_map_duel_floor(const cg_map_duel_policy *policy, int floor);
/* ccee0 initial scene: choose one of the cell's three resources. Missing
   terrain returns UINT32_MAX without consuming a random draw. */
int cg_map_duel_scene_select(const cg_map_registry *registry, const cg_map_tiles *tiles,
                                 unsigned int group, int floor, int x, int y,
                                 cg_map_resource_random random, void *context, uint32_t *resource);
cg_map_result cg_map_duel_policy_parse(int option, const char *list, int floors[100],
                                        cg_map_duel_policy *out);
int cg_map_battle_resource_select(const cg_map_registry *registry, unsigned int group,
                                   int floor, int category, int client_version,
                                   const cg_map_duel_policy *policy,
                                   cg_map_resource_random random,
                                   void *context, uint32_t *resource);

#endif
