#ifndef CG_NPC_WARP_H
#define CG_NPC_WARP_H

#include "map_registry.h"
#include "character_pool.h"

typedef struct {
    int maximum_items;
    int (*move)(void *context, cg_character_runtime *character, const int32_t destination[4]);
    void (*consumed)(void *context, cg_character_runtime *character, int slot,
                        const cg_character_inventory_entry *item);
    void (*sound)(void *context, cg_character_runtime *character, int id);
    void (*finished)(void *context, cg_character_runtime *character);
    void *context;
} cg_npc_warp_execution_context;

int cg_npc_warp_parse(const char *argument, cg_npc_warp_config *out);
int cg_npc_warp_validate(const cg_npc_warp_config *config, const cg_map_registry *maps);
int cg_npc_warp_enabled(const cg_npc_warp_config *config, uint32_t current_time);
int cg_npc_warp_expired(const cg_npc_warp_config *config, int32_t current_time);
int cg_npc_warp_can_enter(const cg_npc_warp_config *config, cg_character_pool *pool,
                            int number, int maximum_items);
/* Returns 1 consumed, 0 no matching item/consumption disabled, -1 failed. No rollback. */
int cg_npc_warp_consume(const cg_npc_warp_config *config, cg_character_pool *pool,
                        int number, int maximum_items, int *slot, cg_character_inventory_entry *removed);
/* Returns 1 processed, 0 invalid, -1 failed after possible earlier changes. */
int cg_npc_warp_execute(const cg_npc_warp_config *config, cg_character_pool *pool,
                        int number, const cg_npc_warp_execution_context *context);

#endif
