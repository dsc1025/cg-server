#ifndef CG_MAP_REGISTRY_H
#define CG_MAP_REGISTRY_H

#include "map_tiles.h"
#include "dungeon_random.h"

typedef struct cg_map_registry cg_map_registry;
struct cg_encounter_file;

cg_map_result cg_map_registry_create(cg_map_registry **out);
void cg_map_registry_free(cg_map_registry *registry);
cg_map_result cg_map_registry_bind_encounters(cg_map_registry *registry, unsigned int group,
                                               const struct cg_encounter_file *encounters);
cg_map_result cg_map_registry_load(cg_map_registry *registry, unsigned int group,
                                   const char *path, const cg_map_tiles *tiles);
cg_map_result cg_map_registry_add_dungeon(cg_map_registry *registry, cg_map_file *map,
                                         size_t index);
cg_map_result cg_map_registry_add_house(cg_map_registry *registry, cg_map_file *map,
                                       size_t index);
int cg_map_registry_remove_dungeon(cg_map_registry *registry, size_t index);
int cg_map_registry_dungeon_slots_valid(const cg_map_registry *registry,
                                         const int *slots, size_t count);
/* Returns 1 with a borrowed map, 0 absent, -1 invalid; caller synchronizes the registry. */
int cg_map_registry_choose_dungeon(const cg_map_registry *registry, int sequence,
                                     cg_dungeon_random *random, const cg_map_file **out);
cg_map_result cg_map_registry_load_directory(cg_map_registry *registry, unsigned int group,
                                             const char *path, const cg_map_tiles *tiles);
const cg_map_file *cg_map_registry_find(const cg_map_registry *registry,
                                        unsigned int group, int floor);
int cg_map_registry_contains(const cg_map_registry *registry, unsigned int group,
                             int floor, int x, int y);
cg_map_result cg_map_registry_set_walkable(cg_map_registry *registry, unsigned int group,
                                           int floor, int x, int y, int value);
cg_map_result cg_map_registry_set_cell(cg_map_registry *registry, unsigned int group,
                                       int floor, int x, int y, int tile, int object);

#endif
