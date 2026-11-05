#ifndef CG_DUNGEON_CONFIG_H
#define CG_DUNGEON_CONFIG_H

#include "dungeon_rooms.h"
#include "map_registry.h"
#include "make_time.h"

typedef int (*cg_dungeon_position_check)(void *context, unsigned int group,
                                         int floor, int x, int y);

typedef struct {
    char text[3][64];
    int fields[116];
} cg_dungeon_config;

typedef struct {
    cg_dungeon_config *entries;
    size_t count;
} cg_dungeon_config_table;

typedef struct {
    int family;
    int floor;
    int x;
    int y;
} cg_dungeon_template;

typedef struct {
    int floor_count;
    int positions[4];
    int special_floors[9];
    cg_dungeon_decoration decorations[10];
    cg_dungeon_decoration_group groups[10];
    int forced_remaining[10];
    size_t group_count;
} cg_dungeon_plan;

typedef struct {
    int active;
    int first;
    int second;
    int fields[7];
    char text[64];
} cg_dungeon_runtime_entry;

typedef struct {
    const cg_dungeon_runtime_entry *entries;
    size_t count;
} cg_dungeon_runtime_table;

enum {
    CG_DUNGEON_RUNTIME_WARNING = 1,
    CG_DUNGEON_RUNTIME_EXPIRED = 2
};

cg_map_result cg_dungeon_config_load(const char *path, const cg_map_tiles *tiles,
                                     cg_dungeon_config_table **out);
void cg_dungeon_config_free(cg_dungeon_config_table *table);
const cg_dungeon_config *cg_dungeon_config_find(const cg_dungeon_config_table *table,
                                                int id);
int cg_dungeon_template_choose(const cg_dungeon_config *config, cg_dungeon_random *random,
                                 cg_dungeon_template *out);
int cg_dungeon_template_argument(const cg_dungeon_template *selected, int floor,
                                   int outside_floor, int outside_x, int outside_y,
                                   char argument[128]);
int cg_dungeon_config_name(const cg_dungeon_config *config,
                             const unsigned char base_name[64], int floor_number,
                             size_t capacity, unsigned char name[64]);
int cg_dungeon_config_positions(const cg_dungeon_config *config, cg_dungeon_random *random,
                                  const cg_map_registry *registry,
                                  cg_dungeon_position_check check, void *context,
                                  int positions[4]);
int cg_dungeon_config_special_floors(const cg_dungeon_config *config,
                                      cg_dungeon_random *random, int floor_count,
                                      int floors[9]);
int cg_dungeon_config_prepare(const cg_dungeon_config *config, const cg_map_tiles *tiles,
                                cg_dungeon_random *random, const cg_map_registry *registry,
                                cg_dungeon_position_check check, void *context,
                                cg_dungeon_plan *out);
int cg_dungeon_config_floor(const cg_dungeon_config *config, cg_dungeon_random *random,
                             cg_dungeon_floor_context *context, int *width, int *height,
                             int *min_room_width, int *max_room_width,
                             int *min_room_height, int *max_room_height);
int cg_dungeon_config_encounter(const cg_dungeon_config *config, int floor_index,
                                 int floor_count, int *value1, int *value2);
int cg_dungeon_config_decorations(const cg_dungeon_config *config, const cg_map_tiles *tiles,
                                   cg_dungeon_decoration decorations[10],
                                   cg_dungeon_decoration_group groups[10],
                                   int forced_remaining[10], size_t *group_count);
int cg_dungeon_distribute_decorations(cg_dungeon_random *random,
                                      cg_dungeon_decoration_group *groups,
                                      int *forced_remaining, size_t group_count,
                                      int floor_index, int floor_count);
int cg_dungeon_runtime_contains(void *context, int first, int second);
/* Caller synchronizes shared counter/runtime; outputs change only on success. */
/* Returns 1 reserved, 0 collision, -1 invalid; rejects the native collision-loop hang. */
int cg_dungeon_sequence_reserve(const cg_dungeon_runtime_table *runtime,
                                  int32_t *counter, int *sequence);
int cg_dungeon_runtime_register(cg_dungeon_runtime_entry *entries, size_t count,
                                const cg_dungeon_runtime_entry *entry);
/* Preparation failures precede runtime registration; use this after ordinary generation. */
int cg_dungeon_runtime_register_result(cg_dungeon_runtime_entry *entries, size_t count,
                                         const cg_dungeon_config *config,
                                         const cg_dungeon_plan *plan, int sequence,
                                         int32_t now, int failed);
int cg_dungeon_runtime_register_template(cg_dungeon_runtime_entry *entries, size_t count,
                                           const cg_dungeon_config *config, int sequence,
                                           int outside_x, int outside_y, const char *name,
                                           int32_t now, int failed);
/* Marks the warning as issued; the caller handles returned warning and expiration bits. */
unsigned int cg_dungeon_runtime_tick(cg_dungeon_runtime_entry *entry, int32_t now);
/* Slots start at -1; callers synchronize selection, worker ownership and completion. */
int cg_dungeon_queue_enqueue(int *queue, size_t count, int config_id);
int cg_dungeon_queue_select(const int *queue, size_t count, size_t cursor,
                              int other_config_id, size_t *index);
int cg_dungeon_queue_finish(int *queue, size_t count, size_t index,
                              int config_id, size_t *cursor);
/* Hold the shared queue lock while claiming and finishing, not while generating. */
/* Returns 1 claimed, 0 idle, -1 invalid; current_config_id must initially be -1. */
int cg_dungeon_queue_claim(const int *queue, size_t count, size_t cursor,
                              int *current_config_id, int other_config_id, size_t *index);
int cg_dungeon_queue_complete(int *queue, size_t count, size_t index,
                                 int *current_config_id, size_t *cursor);
/* Caller synchronizes queue/worker state throughout; generate must leave that state unchanged. */
/* Returns 1 consumed, 0 idle, -1 invalid; generated preserves failure or -1 for a missing ID. */
int cg_dungeon_queue_process(int *queue, size_t count, size_t *cursor,
                               int *current_config_id, int other_config_id,
                               const cg_dungeon_config_table *configs,
                               int (*generate)(void *user, const cg_dungeon_config *config),
                               void *user, int *generated);
/* The caller supplies synchronized runtime and queue state for one scheduling check. */
int cg_dungeon_config_schedule(const cg_dungeon_config *config, const cg_make_times *times,
                                 const struct tm *local_time,
                                 const cg_dungeon_runtime_table *runtime,
                                 int *queue, size_t queue_count);

#endif
