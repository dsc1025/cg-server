#ifndef CG_BATTLE_HIT_H
#define CG_BATTLE_HIT_H

#include "battle_effects.h"
#include "character_pool.h"
#include "battle_roster.h"
#include "battle_injury.h"

typedef struct {
    int number;
    int kind;
    int action;
    int type_state;
    int ranged;
    uint32_t weapon_flags;
    int32_t hp;
    int32_t maximum_hp;
    int32_t damage_count;
    int32_t overkill;
    uint32_t flags;
    cg_battle_effects *effects;
} cg_battle_hit_actor;

typedef struct {
    int (*barrier)(void *context, int attacker, int defender);
    int (*guard_rate)(void *context, int defender, int32_t *rate);
    void (*synchronize)(void *context, cg_battle_hit_actor *actor);
    void *context;
    int (*dummy_doll)(void *context, int defender, int32_t damage, int type);
    int32_t *physical_effect_parameter;
    int32_t *magic_effect_parameter;
} cg_battle_hit_context;

typedef struct {
    int outcome;
    int preserve_sleep;
    cg_battle_effects *original_effects;
    uint32_t status_flags;
    cg_battle_hit_actor *victim;
    const cg_battle_injury_context *injury;
} cg_battle_physical_resolution;

/* Native 0x1400d47d0 / 0x1400ec040, with Lua damage adjustments excluded. */
int cg_battle_hit_physical(cg_battle_hit_actor *attacker, cg_battle_hit_actor *defender,
                            int32_t *damage, int32_t *flags, int mode,
                            const cg_battle_hit_context *context);
int cg_battle_hit_life_drain_finish(cg_battle_hit_actor *actor, int32_t proposed, int32_t damage,
                                    const cg_battle_hit_context *context);
/* Action 78 shares both values across targets; initialize them to zero once. */
typedef struct {
    int severity;
    int32_t excess;
} cg_battle_sacrifice_hit_state;

int cg_battle_hit_sacrifice(cg_battle_hit_actor *actor, int32_t damage,
                              cg_battle_sacrifice_hit_state *state,
                              const cg_battle_hit_context *context, uint32_t *flags);

typedef struct {
    int32_t total;
    int32_t guard_rate;
    int severity;
    int32_t maximum_level;
} cg_battle_combination_hit_state;

typedef struct {
    int32_t amount;
    int32_t hit_flags;
    uint32_t effect;
    int wear;
    cg_battle_hit_actor *source;
    cg_battle_hit_actor *victim;
} cg_battle_combination_hit_result;

int cg_battle_hit_combination(cg_battle_hit_actor *attacker, cg_battle_hit_actor *defender,
                                 int32_t damage, int members, float member_rate, int last,
                                 cg_battle_combination_hit_state *state, const cg_battle_hit_context *context,
                                 cg_battle_combination_hit_result *result);
int cg_battle_hit_combination_status(int outcome, int last, int32_t source_level,
                                        cg_battle_effects *original_effects,
                                        cg_battle_combination_hit_state *state,
                                        const cg_battle_combination_hit_result *hit,
                                        const cg_battle_injury_context *injury, uint32_t *flags);
/* Includes the miss branch and status-result portion of native 0x1400d50d0.
   original_effects must refer to the target's effects before any cover substitution. */
int cg_battle_hit_physical_resolve(cg_battle_hit_actor *attacker, cg_battle_hit_actor *defender,
                                    int32_t *damage, int32_t *flags, int mode,
                                    cg_battle_physical_resolution *resolution,
                                    const cg_battle_hit_context *context);
/* Post-HP half of resolve, allowing concrete counter writes before injury/status.
   Returns 1 processed, -1 invalid/interrupted. */
int cg_battle_hit_physical_status(cg_battle_hit_actor *attacker, cg_battle_hit_actor *defender,
                                    int32_t damage, int32_t flags, cg_battle_physical_resolution *resolution);
int cg_battle_hit_magic(cg_battle_hit_actor *attacker, cg_battle_hit_actor *defender,
                        int32_t *damage, int32_t *flags, const cg_battle_hit_context *context);
int cg_battle_hit_magic_drain(cg_battle_hit_actor *attacker, cg_battle_hit_actor *defender,
                                int32_t *damage, int32_t *flags, int mode,
                                const cg_battle_hit_context *context);
int cg_battle_hit_character_read(cg_character_pool *pool, int number, int ranged, uint32_t weapon_flags,
                                    cg_battle_effects *effects, cg_battle_hit_actor *out);
int cg_battle_hit_character_write(cg_character_pool *pool, const cg_battle_hit_actor *actor);
/* Use pool as callback context; synchronizes HP before the hit counter and overkill calculation. */
void cg_battle_hit_character_synchronize(void *context, cg_battle_hit_actor *actor);

typedef struct {
    cg_character_pool *characters;
    const cg_battle_roster *roster;
    const cg_battle_character_access *access;
    int maximum_items;
    int32_t current_time;
    const cg_character_item_consumption_context *consumption;
} cg_battle_dummy_context;

/* Native 0x1400d2660, without CheckDummyDollEvent Lua overrides. */
int cg_battle_hit_dummy_doll(void *context, int defender, int32_t damage, int type);

#endif
