#ifndef CG_MAP_DATA_H
#define CG_MAP_DATA_H

#include "dungeon_config.h"
#include "dungeon_slot.h"
#include "encounter_file.h"
#include "map_warp.h"
#include "tech_area.h"
#include "effect_file.h"
#include "item_box_runtime.h"
#include "message_file.h"
#include "house_data.h"
#include "npc_data.h"

typedef struct {
    const char *tiles;
    const char *dungeon_configs;
    const char *main_directory;
    const char *material_directory;
    const char *encounters;
    const char *tech_areas;
    const char *stored_tech_areas;
    const char *borders;
    const char *warps;
    const char *dungeon_times;
    const char *effects;
    const char *npcs;
    const char *stored_npcs;
} cg_map_data_paths;

typedef struct {
    cg_map_tiles *tiles;
    cg_dungeon_config_table *dungeon_configs;
    cg_map_registry *maps;
    cg_encounter_file *encounters;
    cg_tech_area_table *tech_areas;
    cg_dungeon_border *borders;
    cg_map_warps *warps;
    cg_make_times *dungeon_times;
    cg_effect_table *effects;
    cg_npc_table *npcs;
} cg_map_data;

typedef struct {
    void (*warning)(void *user, const cg_dungeon_runtime_entry *entry);
    void (*evacuate)(void *user, const cg_dungeon_runtime_entry *entry);
    int (*cleanup)(void *context, const cg_dungeon_runtime_entry *entry);
    void *cleanup_context;
} cg_dungeon_lifecycle_hooks;

typedef struct {
    cg_dungeon_plan plan;
    cg_dungeon_floor_context context;
    cg_dungeon_room *rooms;
    cg_dungeon_room_links *links;
    size_t capacity;
    unsigned char *visited;
    size_t visited_capacity;
    size_t last_index;
    int sequence;
} cg_dungeon_workspace;

/* Random sources remain borrowed. Free only workspaces returned by this constructor. */
cg_map_result cg_dungeon_workspace_create(size_t capacity, cg_dungeon_random *random,
                                            cg_dungeon_mt_random *shuffle_random,
                                            cg_dungeon_workspace **out);
/* Published maps remain owned by the map registry. */
void cg_dungeon_workspace_free(cg_dungeon_workspace *workspace);

typedef struct {
    int return_position[4];
    int template_floor;
    int template_position[2];
    int template_sequence;
    int template_registered;
    size_t npc_index;
    size_t boss_index;
    size_t template_index;
} cg_dungeon_special_floors;

typedef struct {
    cg_dungeon_position_check position;
    cg_dungeon_floor_ready ready;
    const cg_dungeon_fixed_npc_hooks *fixed_hooks;
    const cg_dungeon_template_npc_hooks *template_hooks;
    const cg_message_file *messages;
    /* ready may update the pointed item; NULL preserves the native -1 default. */
    const int *condition_item;
    cg_dungeon_special_floors *specials;
    int (*complete)(void *user, const cg_dungeon_config *config, const cg_dungeon_workspace *workspace);
} cg_dungeon_generation_hooks;

typedef struct {
    cg_map_data *data;
    int *slots;
    size_t slot_count;
    cg_dungeon_runtime_entry *entries;
    size_t count;
    cg_item_box_runtime *boxes;
    int32_t *counter;
    cg_dungeon_workspace *workspace;
    const unsigned char *base_name;
    int debug;
    const cg_dungeon_generation_hooks *hooks;
    void *user;
    int32_t now;
    cg_map_result result;
    int generated;
    int registered;
    int box_registered;
} cg_dungeon_generation_job;

cg_map_result cg_map_data_load(const cg_map_data_paths *paths, size_t tech_area_reserve,
                                size_t npc_reserve,
                                cg_encounter_dungeon_lookup lookup, void *context,
                                cg_map_data **out);
/* Attempts all three files and returns the first failure. */
cg_map_result cg_map_data_save_dungeons(const cg_map_data *data, const char *npc_path,
                                         const char *encounter_path, const char *tech_area_path);
void cg_map_data_free(cg_map_data *data);
cg_map_result cg_map_data_create_houses(cg_map_data *data, cg_house_rooms *rooms,
                                        uint16_t fdnum, size_t requested_capacity,
                                        const cg_message_file *messages,
                                        size_t *capacity, size_t *created);
/* Generates an already claimed ID without reading or changing the worker queue. */
/* Caller synchronizes shared map resources independently of the queue lock. */
cg_map_result cg_map_data_generate_config(cg_dungeon_generation_job *job, int config_id);
/* Returns queue consumption status; job records generation and registration results separately. */
/* Caller synchronizes the complete operation and supplies an idle current_config_id (-1). */
/* Reusing a workspace detaches its previous borrowed map without accessing or freeing it. */
int cg_map_data_generate_queued(cg_dungeon_generation_job *job, int *queue, size_t count,
                                  size_t *cursor, int *current_config_id, int other_config_id);
/* Call after ordinary floors; out is populated before the BOSS NPC hook for argument creation. */
/* Returns 1 on completion, -1 on fatal failure; published earlier floors remain owned by tables. */
int cg_map_data_generate_specials(cg_map_data *data, int *slots, size_t slot_count,
                                    cg_dungeon_runtime_entry *entries, size_t count,
                                    int32_t *counter, const cg_dungeon_config *config,
                                    const cg_dungeon_workspace *workspace,
                                    const unsigned char base_name[64], int condition_item,
                                    const cg_message_file *messages,
                                    const cg_dungeon_fixed_npc_hooks *fixed_hooks,
                                    const cg_dungeon_template_npc_hooks *template_hooks,
                                    void *user, int32_t now, cg_dungeon_special_floors *out);
/* Workspace and specials remain alive through callbacks; tables retain published maps. */
/* generated is 1 after ordinary and special floors complete; registration is independent. */
/* Caller synchronizes the shared counter and runtime; preparation failure consumes a sequence. */
cg_map_result cg_map_data_generate_ordinary(cg_map_data *data, int *slots, size_t slot_count,
                                             cg_dungeon_runtime_entry *entries, size_t count,
                                             cg_item_box_runtime *boxes,
                                             const cg_dungeon_config *config, int32_t *counter,
                                             cg_dungeon_workspace *workspace,
                                             const unsigned char base_name[64], int debug,
                                             const cg_dungeon_generation_hooks *hooks,
                                             void *user, int32_t now, int *generated,
                                             int *registered, int *box_registered);
/* The caller controls check timing and synchronizes runtime and queue state. */
cg_map_result cg_map_data_schedule(const cg_map_data *data, const struct tm *local_time,
                                    const cg_dungeon_runtime_table *runtime,
                                    int *queue, size_t queue_count, size_t *enqueued);
/* Generation returns 1/0/-1; registered reports registration independently. */
/* Published warp/NPC failures are registered for expiration; the caller synchronizes state. */
/* sequence is an output; counter is shared with ordinary generation. */
/* Template family labels use message IDs 854..856, preserving their encoded bytes. */
int cg_map_data_generate_template(cg_map_data *data, int *slots, size_t slot_count,
                                    cg_dungeon_runtime_entry *entries, size_t count,
                                    const cg_dungeon_config *config,
                                    cg_dungeon_random *random, int32_t *counter, int *sequence,
                                    int outside_x, int outside_y, const cg_message_file *messages,
                                    int32_t now, const cg_dungeon_template_npc_hooks *hooks,
                                    void *user, cg_dungeon_template *selected,
                                    size_t *index, int *registered);
/* Call after ordinary generation, not preparation failure; locks map then encounter state. */
/* Registration failure does not skip encounter cleanup; cleanup errors retain registration. */
cg_map_result cg_map_data_finish_dungeon(cg_map_data *data,
                                          cg_dungeon_runtime_entry *entries, size_t count,
                                          cg_item_box_runtime *boxes,
                                          const cg_dungeon_config *config,
                                          const cg_dungeon_plan *plan, int sequence,
                                          int32_t now, int failed, int *registered,
                                          int *box_registered);
/* Remove live entities and account for box removals first; locks map then encounter state. */
cg_map_result cg_map_data_release_dungeon(cg_map_data *data, int *slots, size_t slot_count,
                                           cg_item_box_runtime *boxes,
                                           cg_dungeon_runtime_entry *entry, size_t *removed);
/* Hooks run under map and encounter locks and leave map tables/runtime entries unchanged. */
/* Close one active group-1 dungeon by config and sequence under the generation lock. */
cg_map_result cg_map_data_close_dungeon(cg_map_data *data, int *slots, size_t slot_count,
                                        cg_item_box_runtime *boxes, cg_dungeon_runtime_entry *entries,
                                        size_t count, int config, int sequence,
                                        const cg_dungeon_lifecycle_hooks *hooks, void *user);
/* released counts runtime entries; an error may follow earlier completed entries. */
cg_map_result cg_map_data_tick_dungeons(cg_map_data *data, int *slots, size_t slot_count,
                                         cg_item_box_runtime *boxes,
                                         cg_dungeon_runtime_entry *entries, size_t count,
                                         int32_t now, const cg_dungeon_lifecycle_hooks *hooks,
                                         void *user, size_t *released);

#endif
