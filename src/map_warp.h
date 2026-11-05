#ifndef CG_MAP_WARP_H
#define CG_MAP_WARP_H

#include "map_registry.h"

typedef struct {
    int source_floor;
    int source_x;
    int source_y;
    int destination_floor;
    int destination_x;
    int destination_y;
    unsigned int source_group;
    unsigned int destination_group;
    int sequence;
    int dynamic;
    int source_image;
    int destination_image;
    /* Native argument fields 6-8 apply only to this source endpoint. */
    int condition_item;
    int condition_flags[2];
    int source_flag;
    int destination_flag;
} cg_map_warp;

typedef struct {
    cg_map_warp *entries;
    size_t count;
    size_t capacity;
} cg_map_warps;

cg_map_result cg_map_warps_load(const char *path, cg_map_warps **out);
void cg_map_warps_free(cg_map_warps *warps);
int cg_map_warps_valid(const cg_map_warps *warps, const cg_map_registry *registry);
/* Hold the registry lock across lookup/use when dynamic warps may change. */
const cg_map_warp *cg_map_warps_find(const cg_map_warps *warps,
                                     const cg_map_registry *registry,
                                     int floor, int x, int y);
const cg_map_warp *cg_map_warps_find_for_group(const cg_map_warps *warps,
                                               const cg_map_registry *registry,
                                               unsigned int group, int floor, int x, int y);
cg_map_result cg_map_warps_add(cg_map_warps *warps, const cg_map_registry *registry,
                               const cg_map_warp *forward, int sequence, int bidirectional);
/* Caller holds the associated registry lock. */
size_t cg_map_warps_release_dungeon(cg_map_warps *warps, int sequence, int floor);
int cg_map_warp_destination_exists(const cg_map_warp *warp,
                                   const cg_map_registry *registry);

#endif
