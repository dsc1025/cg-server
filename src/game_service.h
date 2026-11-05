#ifndef CG_GAME_SERVICE_H
#define CG_GAME_SERVICE_H

#include "login_network.h"
#include "login_workers.h"
#include "setup_config.h"
#include "game_pools.h"
#include "dungeon_worker.h"

typedef struct cg_game_service cg_game_service;

typedef struct {
    cg_game_pools *pools;
    cg_login_dungeon_npc_context *npcs;
    cg_dungeon_lifecycle_hooks lifecycle;
    void *user;
    /* NULL with zero count selects the pool-owned mapjobnum queue. */
    int *queue;
    size_t queue_count;
    pthread_mutex_t *queue_mutex;
    pthread_cond_t *queue_changed;
    /* Two jobs from bind_generation_pair; npcs then points to its two bindings.
       NULL leaves queue consumption with the caller. Uses the pool-owned queue. */
    cg_dungeon_generation_job *jobs;
} cg_game_dungeon_context;

typedef struct {
    cg_login_network *network;
    cg_character_pool *characters;
    const cg_game_data *data;
    cg_login_worker *workers;
    size_t worker_count;
    unsigned idle_milliseconds;
    uint16_t port;
    int reuse_address;
    int no_delay;
    const cg_game_dungeon_context *dungeons;
    const cg_setup_config *setup;
    const cg_primary_config *primary;
} cg_game_service_context;

typedef struct {
    cg_login_network *network;
    cg_character_pool *characters;
    const cg_login_entry_context *configuration;
    const cg_title_rules *title_rules;
    const cg_setup_config *setup;
    const cg_game_data *data;
    cg_login_entry_tail_context tail;
    const cg_primary_config *primary;
    cg_character_login_daily_context daily;
} cg_game_entry_binding;

typedef struct {
    cg_login_entry_state_context state;
    cg_login_character_status_context status;
    cg_character_skill_view_context skills;
    cg_character_skill_display_context skill_display;
    cg_login_inventory_context inventory;
    cg_login_pet_skill_context pet_skills;
    cg_character_item_effects_context effects;
} cg_game_entry_state_binding;

typedef struct {
    cg_character_pool *characters;
    const cg_character_login_position_context *position;
    const cg_character_logout_context *configuration;
    int (*cleanup)(void *context, const cg_character_runtime *character, uint32_t current_time);
    void *cleanup_context;
    cg_login_logout_binding network_binding;
    const cg_setup_config *setup;
    const cg_primary_config *primary;
    cg_login_network *network;
} cg_game_logout_binding;

int cg_game_service_bind_entry(const cg_game_service_context *context, cg_game_pools *pools,
                                  cg_game_entry_binding *binding,
                                  const cg_login_entry_context *configuration);
/* Copies caller modes/limits/callbacks and binds loaded tables. Status is required; other NULL
   subcontexts use loaded tables/default display. The binding must outlive actions. */
int cg_game_service_bind_entry_state(const cg_game_service_context *context,
                                        cg_game_entry_state_binding *binding,
                                        cg_login_inventory_action_context *actions,
                                        const cg_login_entry_state_context *configuration);
/* Optional cleanup runs after battle exit and dismount, before the logout snapshot. */
int cg_game_service_bind_logout(const cg_game_service_context *context, cg_game_pools *pools,
                                   cg_game_logout_binding *binding,
                                   const cg_character_logout_context *configuration,
                                   int (*cleanup)(void *, const cg_character_runtime *, uint32_t),
                                   void *cleanup_context);

int cg_game_service_configure(cg_game_service_context *context, const cg_setup_config *config);
/* Selection and action contexts remain borrowed and must outlive the service. */
int cg_game_service_bind_inventory(cg_game_service_context *context, cg_game_pools *pools,
                                    const cg_setup_config *config, const cg_primary_config *primary,
                                    cg_login_selection_context *selection,
                                    cg_login_inventory_action_context *actions);
int cg_game_service_bind_generation(const cg_game_service_context *context, cg_game_pools *pools,
                                       cg_dungeon_generation_job *job,
                                       cg_login_dungeon_npc_context *npcs);
/* Bind two unwrapped jobs before starting threads; failure leaves both jobs/bindings unchanged.
   Workspaces, random state and specials must be independent; callback state remains caller-owned. */
int cg_game_service_bind_generation_pair(const cg_game_service_context *context, cg_game_pools *pools,
                                            cg_dungeon_generation_job jobs[2],
                                            cg_login_dungeon_npc_context npcs[2]);
/* NULL lifecycle callbacks use native warning and evacuation; failed cleanup retains the maps. */
cg_map_result cg_game_service_tick_dungeons(const cg_game_service_context *context, cg_game_pools *pools,
                                             cg_login_dungeon_npc_context *npcs,
                                             const cg_dungeon_lifecycle_hooks *hooks, void *user,
                                             int32_t now, size_t *released);
/* Referenced resources remain caller-owned and must outlive the service.
   On start failure, a non-NULL output must be closed before releasing resources. */
int cg_game_service_start(const cg_game_service_context *context, size_t *spawned,
                            cg_game_service **out);
int cg_game_service_step(cg_game_service *service);
/* Returns 1 closed, 0 saving, -1 failed; retains the service until saving finishes. */
int cg_game_service_close(cg_game_service **service);

#endif
