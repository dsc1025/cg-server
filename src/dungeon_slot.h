#ifndef CG_DUNGEON_SLOT_H
#define CG_DUNGEON_SLOT_H

#include "map_registry.h"
#include "dungeon_config.h"
#include "dungeon_fixed_floor.h"
#include "encounter_file.h"
#include "tech_area.h"
#include "map_warp.h"

typedef void (*cg_dungeon_floor_ready)(void *user, int floor_index,
                                        const cg_dungeon_config *config,
                                        const cg_dungeon_plan *plan,
                                        const cg_dungeon_floor_context *context);

enum {
    CG_DUNGEON_ENCOUNTER_FALLBACK = 2
};

typedef struct {
    int (*create)(void *user, cg_dungeon_fixed_floor_kind kind,
                     const cg_dungeon_config *config, const cg_map_file *map);
    void (*destroy)(void *user, const cg_map_file *map);
} cg_dungeon_fixed_npc_hooks;

/* create borrows selected for the call; the registry retains ownership of the map. */
typedef struct {
    int (*create)(void *user, const cg_dungeon_config *config, const cg_map_file *map,
                     const cg_dungeon_template *selected);
    void (*destroy)(void *user, const cg_map_file *map);
} cg_dungeon_template_npc_hooks;

/* Low-level slot operations require the associated registry lock. */
int cg_dungeon_slot_reserve(int *slots, size_t count, size_t *index);
int cg_dungeon_slot_release(int *slots, size_t count, size_t index);
cg_map_result cg_dungeon_slot_publish(int *slots, size_t count, size_t index,
                                      cg_map_registry *registry, cg_map_file *map);
int cg_dungeon_slot_destroy(int *slots, size_t count, size_t index,
                             cg_map_registry *registry, cg_encounter_file *encounters,
                             cg_map_warps *warps);
/* Call after removing live entities; callers synchronize all supplied tables. */
cg_map_result cg_dungeon_slots_destroy(int *slots, size_t count,
                                         cg_map_registry *registry,
                                         cg_encounter_file *encounters,
                                         cg_tech_area_table *areas, cg_map_warps *warps,
                                         int config_id, int sequence, size_t *removed);
int cg_dungeon_slot_generate_template(int *slots, size_t slot_count,
                                       cg_map_registry *registry, int template_floor,
                                       const cg_encounter_file *encounters,
                                       cg_tech_area_table *areas, int sequence, size_t *index);
/* selected changes after selection; published warp failures retain the map and set index. */
/* Selects a template before reserving sequence; caller synchronizes counter and runtime. */
int cg_dungeon_slot_generate_configured_template(int *slots, size_t slot_count,
                                                  cg_map_registry *registry,
                                                  const cg_dungeon_config *config,
                                                  cg_dungeon_random *random,
                                                  const cg_encounter_file *encounters,
                                                  cg_tech_area_table *areas,
                                                  const cg_dungeon_runtime_table *runtime,
                                                  int32_t *counter, int *sequence,
                                                  cg_map_warps *warps, int outside_x, int outside_y,
                                                  cg_dungeon_template *selected, size_t *index);
/* index is zero until publication; warp/NPC failure retains the map; selected may change earlier. */
/* Register a failed template for delayed cleanup; remove partial entities at expiration. */
/* sequence changes on reservation, including a later allocation/publication failure. */
int cg_dungeon_slot_generate_template_npc(int *slots, size_t slot_count,
                                           cg_map_registry *registry,
                                           const cg_dungeon_config *config,
                                           cg_dungeon_random *random,
                                           const cg_encounter_file *encounters,
                                           cg_tech_area_table *areas,
                                           const cg_dungeon_runtime_table *runtime,
                                           int32_t *counter, int *sequence,
                                           cg_map_warps *warps, int outside_x, int outside_y,
                                           const cg_dungeon_template_npc_hooks *hooks,
                                           void *user, cg_dungeon_template *selected,
                                           size_t *index);
int cg_dungeon_slot_destroy_template(int *slots, size_t slot_count, size_t index,
                                      cg_map_registry *registry, cg_tech_area_table *areas,
                                      cg_map_warps *warps);
int cg_dungeon_slot_generate_ordinary(int *slots, size_t slot_count, cg_map_registry *registry,
                                       const cg_dungeon_config *config,
                                       cg_encounter_file *encounters, int sequence,
                                       int floor_index, cg_dungeon_plan *plan,
                                       cg_dungeon_floor_context *context,
                                       const unsigned char base_name[64],
                                       cg_map_warps *warps, int previous_floor,
                                       int previous_x, int previous_y,
                                       cg_dungeon_room *rooms, cg_dungeon_room_links *links,
                                       size_t capacity, unsigned char *visited,
                                       size_t visited_capacity, size_t *index);
/* Publishes the map without warps; the registry owns context->map on success. */
int cg_dungeon_slot_generate_ordinary_map(int *slots, size_t slot_count,
                                           cg_map_registry *registry,
                                           const cg_dungeon_config *config,
                                           cg_encounter_file *encounters, int sequence,
                                           int floor_index, cg_dungeon_plan *plan,
                                           cg_dungeon_floor_context *context,
                                           const unsigned char base_name[64],
                                           cg_dungeon_room *rooms, cg_dungeon_room_links *links,
                                           size_t capacity, unsigned char *visited,
                                           size_t visited_capacity, size_t *index);
/* Returns 1 after connection, 0 after 11 failures, -1 on a fatal error; excludes NPCs and exit. */
/* Failed connections retain published maps for sequence cleanup. */
int cg_dungeon_slot_generate_ordinary_retry(int *slots, size_t slot_count,
                                             cg_map_registry *registry,
                                             const cg_dungeon_config *config,
                                             cg_encounter_file *encounters, int sequence,
                                             int floor_index, cg_dungeon_plan *plan,
                                             cg_dungeon_floor_context *context,
                                             const unsigned char base_name[64],
                                             cg_map_warps *warps, int debug,
                                             int previous_floor, int previous_x, int previous_y,
                                             cg_dungeon_room *rooms, cg_dungeon_room_links *links,
                                             size_t capacity, unsigned char *visited,
                                             size_t visited_capacity, size_t *index);
/* Runs ready synchronously before the next floor; it must retain map and workspace ownership. */
/* Returns like ordinary_retry; final outside-exit failure is nonfatal, as in the sample. */
int cg_dungeon_slot_generate_ordinary_floors(int *slots, size_t slot_count,
                                              cg_map_registry *registry,
                                              const cg_dungeon_config *config,
                                              cg_encounter_file *encounters, int sequence,
                                              cg_dungeon_plan *plan,
                                              cg_dungeon_floor_context *context,
                                              const unsigned char base_name[64],
                                              cg_map_warps *warps, int debug,
                                              cg_dungeon_floor_ready ready, void *user,
                                              cg_dungeon_room *rooms,
                                              cg_dungeon_room_links *links,
                                              size_t capacity, unsigned char *visited,
                                              size_t visited_capacity, size_t *last_index);
/* Connection failures leave the published map and earlier warps owned by their tables. */
cg_map_result cg_dungeon_slot_connect_ordinary(const cg_map_registry *registry,
                                                const cg_dungeon_config *config,
                                                const cg_dungeon_plan *plan,
                                                const cg_dungeon_floor_context *context,
                                                int floor_index, cg_map_warps *warps,
                                                int previous_floor, int previous_x,
                                                int previous_y);
cg_map_result cg_dungeon_slot_connect_exit(const cg_map_registry *registry,
                                            const cg_dungeon_config *config,
                                            const cg_dungeon_plan *plan,
                                            const cg_dungeon_floor_context *context,
                                            int floor_index, cg_map_warps *warps);
/* prepare_fixed publishes an unbound map owned by the registry; bind after NPC creation. */
int cg_dungeon_slot_prepare_fixed(int *slots, size_t slot_count, cg_map_registry *registry,
                                    cg_dungeon_fixed_floor_kind kind,
                                    const cg_dungeon_config *config, int sequence,
                                    int floor_count, const unsigned char base_name[64],
                                    const cg_dungeon_border *border,
                                    cg_dungeon_mt_random *random, cg_map_file **out,
                                    size_t *index);
int cg_dungeon_slot_bind_fixed_encounter(cg_map_file *map, cg_dungeon_fixed_floor_kind kind,
                                          const cg_dungeon_config *config,
                                          cg_encounter_file *encounters, int floor_count);
/* Publishes the fixed map and encounter record without creating connections or NPCs. */
int cg_dungeon_slot_generate_fixed_map(int *slots, size_t slot_count, cg_map_registry *registry,
                                         cg_dungeon_fixed_floor_kind kind,
                                         const cg_dungeon_config *config,
                                         cg_encounter_file *encounters, int sequence,
                                         int floor_count, const unsigned char base_name[64],
                                         const cg_dungeon_border *border,
                                         cg_dungeon_mt_random *random, size_t *index);
/* A failed connection retains the published fixed map. */
cg_map_result cg_dungeon_slot_connect_fixed(const cg_map_registry *registry,
                                             cg_dungeon_fixed_floor_kind kind,
                                             const cg_dungeon_config *config,
                                             size_t index, cg_map_warps *warps,
                                             int destination_floor, int destination_x,
                                             int destination_y);
/* Hooks leave the map in the registry; destroy must also handle partial creation failures. */
/* Encounter failure returns FALLBACK with index zero; continue with return position 1,0,2,5. */
int cg_dungeon_slot_generate_npc_floor(int *slots, size_t slot_count,
                                        cg_map_registry *registry,
                                        const cg_dungeon_config *config,
                                        cg_encounter_file *encounters, int sequence,
                                        int floor_count, const unsigned char base_name[64],
                                        cg_map_warps *warps, int destination_floor,
                                        int destination_x, int destination_y,
                                        const cg_dungeon_fixed_npc_hooks *hooks, void *user,
                                        size_t *index);
/* Encounter failure returns FALLBACK with index zero; the main dungeon remains successful. */
int cg_dungeon_slot_generate_boss_floor(int *slots, size_t slot_count,
                                         cg_map_registry *registry,
                                         const cg_dungeon_config *config,
                                         cg_encounter_file *encounters, int sequence,
                                         int floor_count, const unsigned char base_name[64],
                                         const cg_dungeon_border *border,
                                         cg_dungeon_mt_random *random, cg_map_warps *warps,
                                         int previous_floor, int previous_x, int previous_y,
                                         int condition_item,
                                         const cg_dungeon_fixed_npc_hooks *hooks, void *user,
                                         size_t *index);
int cg_dungeon_slot_generate_fixed(int *slots, size_t slot_count, cg_map_registry *registry,
                                     cg_dungeon_fixed_floor_kind kind,
                                     const cg_dungeon_config *config,
                                     cg_encounter_file *encounters, int sequence,
                                     int floor_count, const unsigned char base_name[64],
                                     const cg_dungeon_border *border,
                                     cg_dungeon_mt_random *random, cg_map_warps *warps,
                                     int destination_floor, int destination_x, int destination_y,
                                     size_t *index);

#endif
