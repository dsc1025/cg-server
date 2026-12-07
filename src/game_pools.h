#ifndef CG_GAME_POOLS_H
#define CG_GAME_POOLS_H

#include "character_pool.h"
#include "setup_config.h"
#include "world_service.h"
#include "primary_config.h"
#include "battle_runtime.h"
#include "battle_enemy.h"

#include <pthread.h>

typedef struct {
    cg_map_objects *objects;
    cg_character_pool *characters;
    cg_item_pool *items;
    cg_world_map_service world;
    cg_character_world_display display;
    cg_character_lottery_weights lottery;
    cg_character_item_factory item_factory;
    cg_character_box_loot_context box_loot;
    cg_character_stat_tables stats;
    cg_character_suit_limits suit_limits;
    cg_character_login_calculation_context calculation;
    cg_character_pet_loyalty_context loyalty;
    cg_battle_fame_context fame;
    cg_character_skill_option_context skill_options;
    cg_character_login_position_context position;
    cg_dungeon_runtime_entry *dungeons;
    size_t dungeon_count;
    int *dungeon_slots;
    int *dungeon_queue;
    size_t dungeon_queue_count;
    pthread_mutex_t dungeon_queue_mutex;
    int dungeon_queue_mutex_initialized;
    pthread_cond_t dungeon_queue_changed;
    int dungeon_queue_changed_initialized;
    int dungeon_current_config_ids[2];
    size_t dungeon_queue_cursors[2];
    int32_t dungeon_counter;
    cg_item_box_runtime boxes;
    cg_battle_runtime *battles;
    size_t battle_count;
    size_t battle_cursor;
    int (*battle_items)[CG_BATTLE_POOLED_ITEM_SLOTS];
    cg_battle_character_access battle_characters;
    cg_battle_actor_access battle_actors;
    cg_battle_enemy_store battle_enemies;
    cg_character_pet_source_context enemy_source;
    cg_battle_enemy_generation_context enemy_generation;
    cg_battle_enemy_generation_access enemy_access;
    cg_battle_ai_context battle_ai;
} cg_game_pools;

/* Data remains borrowed; stop all users before freeing the pools, then free data. */
int cg_game_pools_prepare_dungeons(const cg_setup_config *config, cg_game_pools **out);
int cg_game_pools_initialize(cg_game_pools *pools, const cg_setup_config *config,
                             const cg_primary_config *primary, const cg_game_data *data,
                             cg_item_template_random random, void *random_context);
int cg_game_pools_create(const cg_setup_config *config, const cg_primary_config *primary,
                            const cg_game_data *data, cg_item_template_random random, void *random_context,
                            cg_game_pools **out);
void cg_game_pools_free(cg_game_pools *pools);
/* Allocate fresh storage before binding battle contexts or starting users; pooled_items is 0 or 1. */
int cg_game_pools_create_battles(cg_game_pools *pools, const cg_setup_config *config, int pooled_items);
/* Copies generation/source contexts; their tables, shuffle and callback state stay borrowed.
   Zero count uses the shared NPC/monster partition; nonzero must match its capacity. */
int cg_game_pools_create_enemies(cg_game_pools *pools, size_t count,
                                   const cg_battle_enemy_generation_context *generation,
                                   uint32_t (*type_mask)(void *context, int type), void *context);
/* Job callbacks and workspace remain caller-owned; synchronize shared generation state. */
int cg_game_pools_bind_generation(cg_game_pools *pools, cg_map_data *data, cg_dungeon_generation_job *job);

#endif
