#ifndef CG_BATTLE_RUNTIME_H
#define CG_BATTLE_RUNTIME_H

#include "battle_turn.h"
#include "battle_barrier.h"
#include "guild_runtime.h"

struct cg_battle_enemy_command_context;
struct cg_battle_dispatch_execution_context;
struct cg_battle_command_cycle_context;
struct cg_battle_level_average_context;
struct cg_battle_position_context;
struct cg_battle_initialization_context;
struct cg_battle_next_wave_context;

typedef struct {
    int stage;
    int character;
    int companion;
    int complete;
    cg_battle_exit_resources resources;
} cg_battle_exit_progress;

typedef struct {
    cg_guild *guild;
    int32_t values[4];
} cg_battle_guild_entry;

typedef struct {
    int owner;
    int32_t original;
    int32_t credited;
    int32_t total;
} cg_battle_reward_credit;

typedef struct {
    cg_battle_reward_credit credit;
    int levels;
    int recalculate_pending;
} cg_battle_reward_player_result;

typedef struct {
    cg_battle_reward_credit credit;
    int processed;
    int levels;
    int recalculate_pending;
} cg_battle_reward_pet_result;

typedef struct {
    cg_battle_reward_player_result player;
    cg_battle_reward_pet_result pets[5];
} cg_battle_reward_grant_result;

typedef struct {
    int active;
    int number;
    int initiator;
    int phase;
    int type;
    int accounting_mode;
    int32_t experience_total;
    int *pooled_items;
    int32_t loot_count;
    int32_t work_18;
    uint32_t magic_flags;
    int32_t magic_duration;
    int32_t work_3c;
    uint32_t skill_flags;
    uint32_t resource;
    int32_t counters[2];
    int32_t enemy_level_total;
    int32_t work_60;
    int32_t side_markers[2];
    int32_t round;
    int32_t command_time;
    int32_t created_time;
    int32_t created_microseconds;
    int winner;
    int next_wave;
    int32_t enemy_level;
    int32_t enemy_level_range;
    int wave_event;
    int32_t before_turn_round;
    int32_t last_poll;
    int32_t work_1e38;
    int watcher;
    int watcher_previous;
    int32_t work_70;
    int side_kind[2];
    uint32_t side_flags[2];
    int32_t side_bonus[2];
    cg_battle_barrier barriers[2];
    cg_battle_roster roster;
    cg_battle_guild_entry guild_entries[2][5];
    int command_players[2][5];
    int initial_command_players[2][5];
    int32_t work_1e6c;
    int32_t work_1e58;
    int32_t work_1e60;
    int32_t work_1e70;
    void (*completion)(int battle, void *context);
    void *completion_context;
    int32_t event_win_destination[4];
    int event_npc_number;
    int event_npc_object;
    int32_t event_npc_image;
    int32_t event_respawn_minutes;
    int event_encounter_mode;
    int event_mine;
    int32_t event_dungeon_sequence;
    int32_t event_mine_mark_floor;
    int32_t event_win_notification;
    char event_owner_name[32];
    int observed_battle;
    cg_battle_output *action_death_talk;
    int settlement_prepared;
    uint32_t settled_positions;
    uint32_t settlement_fame_positions;
    uint32_t settlement_passive_skills[2][10];
    uint32_t settlement_reward_fame_positions;
    uint8_t settlement_reward_progress[2][10];
    cg_battle_reward_grant_result settlement_rewards[2][10];
    cg_battle_exit_progress exits[2][10];
    int abort_pending;
} cg_battle_runtime;

typedef struct cg_battle_runtime_context {
    cg_battle_runtime *battles;
    size_t count;
    const cg_battle_character_access *characters;
    const cg_battle_actor_access *actors;
    const cg_character_party_leave_context *party;
    void (*leave)(void *context, int battle, int character);
    void (*timed_out)(void *context, int character);
    int (*initialize)(void *context, int battle);
    int (*enemy_commands)(void *context, int battle);
    const struct cg_battle_enemy_command_context *enemy_ai;
    int (*execute)(void *context, int battle);
    int (*next_wave)(void *context, int battle);
    int (*level_averages)(void *context, int battle);
    int (*commands)(void *context, int battle);
    int (*settle)(void *context, int battle);
    int (*watcher_commands)(void *context, int battle, int watcher);
    void *context;
    /* Optional array of count entries, indexed by battle number. */
    struct cg_battle_dispatch_execution_context *executions;
    struct cg_battle_command_cycle_context *command_cycles;
    struct cg_battle_level_average_context *level_average_contexts;
    struct cg_battle_initialization_context *initializations;
    struct cg_battle_next_wave_context *next_waves;
    const struct cg_battle_finish_context *finishes;
    void (*timeout_notice)(void *context, int battle);
    const struct cg_battle_enemy_generation_access *enemy_pool;
} cg_battle_runtime_context;

enum { CG_BATTLE_POOLED_ITEM_SLOTS = 40 };

/* 0xc2940 fresh storage plus C slot identifiers for binding before reservation.
   Both arrays have count entries; every battle remains inactive. */
int cg_battle_runtime_initialize_pool(cg_battle_runtime *battles, size_t count,
                                        int (*pooled_items)[CG_BATTLE_POOLED_ITEM_SLOTS]);

/* 2e8090 resource phase after actor exits; special roster slots are retained. */
int cg_battle_runtime_release(int number, cg_battle_runtime *battles, size_t count,
                                  cg_item_pool *items, int pooled_items);
/* c2b60 round-robin reservation. Enabled pooled_items buffers contain 40 integers.
   Returns the reserved index or -1; the cursor changes only on success. */
int cg_battle_runtime_reserve(cg_battle_runtime *battles, size_t count, size_t *cursor,
                                  int pooled_items, int32_t now, int32_t microseconds);
/* 2e8a20 after reserving the watcher: copy round/resource and insert at the
   observed battle's watcher-chain head. Party entry and notification follow. */
int cg_battle_runtime_watch_link(cg_battle_runtime *battles, size_t count,
                                    int watcher, int observed, int initiator);

/* Native 0x1400c6a40; returns 1 once the timeout has elapsed, 0 while waiting, -1 on error. */
int cg_battle_runtime_timeout(cg_battle_runtime *battle, int32_t now,
                                const cg_battle_runtime_context *context);
int cg_battle_runtime_command_players(cg_battle_runtime *battle,
                                         const cg_battle_character_access *characters,
                                         const cg_battle_actor_access *actors);
typedef struct {
    const cg_battle_character_access *characters;
    const cg_battle_actor_access *actors;
    struct cg_battle_enemy_store *enemies;
    int (*ready)(void *context, int battle, uint32_t mask);
    void *ready_context;
    int (*recalculate)(void *context, int number);
    void *recalculate_context;
} cg_battle_command_finish_context;

int cg_battle_runtime_commands_finish(cg_battle_runtime *battle, int32_t now,
                                         const cg_battle_command_finish_context *context);
int cg_battle_runtime_scene_prepare(cg_battle_runtime *battle, uint32_t flags, cg_battle_output *output);
int cg_battle_runtime_level_averages(cg_battle_runtime *battle, const cg_battle_character_access *characters,
                                        int ignore_level_one,
                                        int (*encounter)(void *context, int character, int position), void *context);
int cg_battle_runtime_initial_experience(cg_battle_runtime *battle,
                                           const cg_battle_character_access *characters, int messages_enabled,
                                           int (*locked)(void *context, int character), void *context);
int cg_battle_runtime_apply_surprise(cg_battle_runtime *battle, int result,
                                        const struct cg_battle_position_context *position);

typedef struct {
    cg_battle_runtime *battles;
    size_t count;
    const cg_battle_actor_access *actors;
} cg_battle_player_effects_context;

int cg_battle_runtime_player_effects(void *context, int character, cg_battle_effects *effects);
int cg_battle_runtime_bind_command_effects(const cg_battle_runtime_context *runtime,
                                             struct cg_battle_command_cycle_context *cycle,
                                             cg_battle_player_effects_context *storage);
/* Native main-loop phase dispatch and 0x1402e10f0, without Lua turn/wave events. */
int cg_battle_runtime_poll(int number, int32_t now, const cg_battle_runtime_context *context);
int cg_battle_runtime_poll_ready(const cg_battle_runtime_context *context);
int cg_battle_runtime_poll_all(int32_t now, const cg_battle_runtime_context *context);

#endif
