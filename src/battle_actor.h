#ifndef CG_BATTLE_ACTOR_H
#define CG_BATTLE_ACTOR_H

#include "character_pool.h"
#include "battle_command.h"

typedef struct {
    int state;
    int battle;
    int side;
    int action[2];
    int target[2];
    int tech[2];
    uint32_t flags;
    int32_t pass_count;
    int32_t overkill;
    int32_t defeat_count;
    int32_t death_count;
    int32_t experience_credit;
    int pending_status;
    int32_t pending_status_rate;
    int last_target;
    uint32_t invocation_flags;
    int32_t command_count;
    int32_t fp_cost_cache;
} cg_battle_actor_state;

typedef struct {
    cg_character_pool *characters;
    int (*read)(void *context, int number, cg_battle_actor_state *out);
    int (*write)(void *context, int number, const cg_battle_actor_state *state);
    void *context;
} cg_battle_actor_access;

int cg_battle_actor_read(const cg_battle_actor_access *access, int number, cg_battle_actor_state *out);
int cg_battle_actor_write(const cg_battle_actor_access *access, int number, const cg_battle_actor_state *state);
/* Command/state portion of the native entry initialization. */
int cg_battle_actor_enter(const cg_battle_actor_access *access, int number, int battle, int side);
typedef struct {
    int battle_type;
    uint32_t current_time;
    int32_t maximum_fever_hours;
    int (*fever_updated)(void *context, int number, int active);
    int (*player_updated)(void *context, int number, uint32_t flags);
    int (*pet_updated)(void *context, int owner, int slot, uint32_t flags);
    void *context;
} cg_battle_duel_entry_context;

/* cb240 type-2 backup/resource phase, after roster insertion and before enter.
   Returns 1 prepared, 0 other branch, -1 invalid/interrupted. */
int cg_battle_actor_duel_backup(cg_character_pool *pool, int number,
                                const cg_battle_duel_entry_context *context);
int cg_battle_actor_bind_rider(cg_character_pool *pool, int pet_number, int rider_number);
/* Command/cache reset portion of 0x1400c8ed0, before the actor's next command request. */
int cg_battle_actor_clear_commands(const cg_battle_actor_access *access, int number);
/* d03e0 return-state phases. Title checks/updates occur between these calls;
   map/object notifications and party re-entry follow the pet phase. */
int cg_battle_actor_return_reset(cg_character_pool *pool, int number);
int cg_battle_actor_return_pet_states(cg_character_pool *pool, int number);
int cg_battle_actor_promote_secondary(const cg_battle_actor_access *access, int number);
int cg_battle_actor_promote_secondary_mode(const cg_battle_actor_access *access, int number, int clear_target);

typedef struct {
    int owner;
    int previous_pet;
} cg_battle_death_pet_change;

/* Native 0x1400d50d0 death fields, before defeat accounting; severe means the fly-away branch. */
int cg_battle_actor_death_prepare(cg_character_pool *pool, int number, int severe,
                                    cg_battle_death_pet_change *change);
/* After defeat accounting, before appearance refresh and injury. */
int cg_battle_actor_death_cleanup(cg_character_pool *pool, int number);

typedef struct {
    int mount;
    int dismount;
} cg_battle_exit_resources;

/* c34e0 player resource phase after experience removal. Clears death recovery/
   disguise state; outside battle type 3, splits the mount's saved HP/MP shares.
   The caller dismounts when requested, then restores/recalculates later state.
   Returns 1 processed, 0 other kind, -1 invalid. */
int cg_battle_actor_exit_resources(cg_character_pool *pool, int number, int battle_type,
                                    cg_battle_exit_resources *result);

typedef struct {
    const cg_tech_table *techs;
    const cg_suit_table *suits;
    int32_t threshold;
    float excess_rate;
    cg_enemy_ai_random random;
    void *random_context;
    int (*other)(void *context, int number, int secondary, int mode,
                    const cg_battle_effects *effects, int32_t *speed);
    void *context;
} cg_battle_actor_speed_context;

int cg_battle_actor_action_speed(const cg_battle_actor_access *access, int number, int secondary, int mode,
                                    const cg_battle_effects *effects,
                                    const cg_battle_actor_speed_context *context, int32_t *speed);
int cg_battle_actor_guard_rate(const cg_battle_actor_access *access, int number,
                                const cg_battle_actor_speed_context *context, int32_t *rate);

#endif
