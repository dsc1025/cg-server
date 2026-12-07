#ifndef CG_MAP_REGISTRY_H
#define CG_MAP_REGISTRY_H

#include "map_tiles.h"
#include "dungeon_random.h"

typedef struct cg_map_registry cg_map_registry;
struct cg_encounter_file;

cg_map_result cg_map_registry_create(cg_map_registry **out);
/* Stop all registry users before freeing maps and synchronization state. */
void cg_map_registry_free(cg_map_registry *registry);
/* Hold across borrowed-map use when another thread may remove maps. Recursive per thread. */
int cg_map_registry_lock(const cg_map_registry *registry);
void cg_map_registry_unlock(const cg_map_registry *registry);
/* Configure before generation; NULL disables saving. The registry copies the prefix. */
cg_map_result cg_map_registry_configure_dungeon_saving(cg_map_registry *registry, const char *directory);
/* Copies the prefix for removal even with saving disabled; NULL disables both. */
cg_map_result cg_map_registry_configure_dungeon_storage(cg_map_registry *registry,
                                                          const char *directory, int saving);
cg_map_result cg_map_registry_save_dungeon(const cg_map_registry *registry, size_t index);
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
/* Reserve before starting users; does not publish or remove maps. */
cg_map_result cg_map_registry_reserve_dungeons(cg_map_registry *registry, size_t capacity);
int cg_map_registry_init_dungeon_slots(const cg_map_registry *registry, int *slots, size_t count);
/* Returns 1 with a borrowed map, 0 absent, -1 invalid; caller synchronizes the registry. */
int cg_map_registry_first_dungeon_floor(const cg_map_registry *registry, int sequence);
int cg_map_registry_choose_dungeon(const cg_map_registry *registry, int sequence,
                                     cg_dungeon_random *random, const cg_map_file **out);
cg_map_result cg_map_registry_load_directory(cg_map_registry *registry, unsigned int group,
                                             const char *path, const cg_map_tiles *tiles);
const cg_map_file *cg_map_registry_find(const cg_map_registry *registry,
                                        unsigned int group, int floor);
int cg_map_registry_contains(const cg_map_registry *registry, unsigned int group,
                             int floor, int x, int y);
cg_map_result cg_map_registry_set_name(cg_map_registry *registry, unsigned int group,
                                        int floor, const char *name);
cg_map_result cg_map_registry_set_walkable(cg_map_registry *registry, unsigned int group,
                                           int floor, int x, int y, int value);
cg_map_result cg_map_registry_set_cell(cg_map_registry *registry, unsigned int group,
                                       int floor, int x, int y, int tile, int object);

#endif
