#ifndef CG_ITEM_BOX_RUNTIME_H
#define CG_ITEM_BOX_RUNTIME_H

#include "dungeon_mt_random.h"
#include "map_tiles.h"
#include "dungeon_config.h"
#include "gene_box_rate.h"

#include <stddef.h>
#include <stdint.h>

typedef struct {
    int active;
    int32_t target;
    int32_t current;
    int group;
    int filled;
    int sequence;
} cg_item_box_runtime_entry;

/* The caller zero-initializes storage and synchronizes all operations. */
typedef struct {
    cg_item_box_runtime_entry *entries;
    size_t count;
    int32_t target_total;
    int32_t current_total;
} cg_item_box_runtime;

typedef struct {
    int item_id;
    int level;
} cg_item_box_spec;

typedef struct {
    size_t index;
    const cg_map_file *map;
    int x;
    int y;
    cg_item_box_spec spec;
} cg_item_box_pending;

int cg_item_box_runtime_register(cg_item_box_runtime *runtime, int32_t target,
                                   int sequence);
/* Returns 1 selected, 0 none, -1 invalid; target_total must fit the record storage. */
/* A nonzero initial_fill selects records not yet filled; zero selects replenishment. */
int cg_item_box_runtime_select(cg_item_box_runtime *runtime, int initial_fill,
                                 cg_dungeon_mt_random *random, size_t *index);
/* Call after placement; this record update does not change current_total. */
int cg_item_box_runtime_placed(cg_item_box_runtime *runtime, size_t index);
int cg_item_box_runtime_remove(cg_item_box_runtime *runtime, int group, int sequence);
int cg_item_box_runtime_remove_floor(cg_item_box_runtime *runtime, const cg_map_registry *maps,
                                        const cg_dungeon_config_table *configs, int group, int floor);
/* Remove live boxes first; release preserves the other inactive record fields. */
int cg_item_box_runtime_release(cg_item_box_runtime *runtime, int group, int sequence);
/* Returns 1 found, 0 after ten failed attempts, -1 invalid; outputs change on success. */
int cg_item_box_position(const cg_map_file *map, const cg_map_tiles *tiles,
                           cg_dungeon_mt_random *random, int *x, int *y);
int cg_item_box_default_spec(int map_level, cg_dungeon_mt_random *random,
                               cg_item_box_spec *out);
/* Returns 1 prepared, 0 skipped, -1 invalid; no entity or current count is created. */
/* out borrows its map; keep registry/runtime synchronized through placement. */
int cg_item_box_prepare(cg_item_box_runtime *runtime, const cg_map_registry *registry,
                          const cg_map_tiles *tiles, const cg_dungeon_config_table *configs,
                          int initial_fill, cg_dungeon_random *map_random,
                          cg_dungeon_mt_random *random, cg_item_box_pending *out);
/* generate returns nonzero after placement and record update; tick updates current_total. */
/* Caller controls cadence and synchronizes state; returns creations (0..2), or -1 invalid. */
int cg_item_box_tick(cg_item_box_runtime *runtime, const cg_gene_box_rate_table *rates,
                       int32_t now, int32_t *next, int (*generate)(void *user, int initial_fill),
                       void *user);

#endif
