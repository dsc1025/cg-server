#ifndef CG_BATTLE_TARGET_H
#define CG_BATTLE_TARGET_H

#include "battle_actor.h"
#include "battle_roster.h"

typedef struct {
    const cg_battle_roster *roster;
    const cg_battle_character_access *characters;
    const cg_battle_actor_access *actors;
    const cg_tech_table *techs;
    cg_enemy_ai_random random;
    void *random_context;
    int (*ranged)(void *context, int character);
    void *context;
    uint32_t (*random_u32)(void *context);
    const struct cg_battle_ai_context *weapons;
} cg_battle_target_context;

int cg_battle_target_ranged(const cg_battle_target_context *context, int actor);
int cg_battle_target_reachable(const cg_battle_target_context *context, int actor, int target);
/* Returns the replacement position, -1 if none, -2 for invalid context/random output. */
int cg_battle_target_retarget(const cg_battle_target_context *context, int actor, int target);
/* 2d2d00: position, -1 no target, -2 invalid; retains the empty-list random call. */
int cg_battle_target_random_effect(const cg_battle_target_context *context, int side, int effect);
int cg_battle_target_random_effect_mode(const cg_battle_target_context *context, int actor, int mode, int effect);
/* Native 0x1402edf10; writes up to 20 positions followed by -1. */
int cg_battle_target_select(const cg_battle_target_context *context, int actor, int target,
                            int retarget, int positions[21]);
/* 2edbd0 retains dead actors. Target 42 preserves unwritten caller slots and
   the native sparse writes through index 38; slot 20 terminates the result. */
int cg_battle_target_revive(const cg_battle_target_context *context, int actor, int target, int positions[41]);
/* Native 0x1402e4880 / 0x1400e2230 row expansion, including action 4002.
   Returns the count, or -1 for invalid context/random output. */
int cg_battle_target_magic(const cg_battle_target_context *context, int actor, int target,
                            int positions[21]);
/* c5350 action 24 target generation, before native 2fd1f0 postprocessing.
   Keeps the first target and draws later targets from its side's non-dead
   roster. Up to 40 positions plus -1; returns count, -1 invalid/interrupted. */
int cg_battle_target_combo(const cg_battle_target_context *context, int actor, int target,
                            int count, int positions[41]);
int cg_battle_target_repeat(const cg_battle_target_context *context, int target, int count,
                            int randomize, int positions[41]);
/* 2fd1f0 after combo damage-factor selection. Redraws adjacent equal targets
   from side 0/1, with the native 1000-attempt limit. Returns 1 or -1 invalid/
   interrupted; earlier replacements remain after interruption. */
int cg_battle_target_combo_spread(const cg_battle_target_context *context, int side,
                                    int count, int positions[41]);
/* daa60 weather-5 column expansion. Reads positions[0], clears only the first
   eleven slots and excludes actor. Native result 1 may have no targets;
   -1 requests retarget/retry, -2 indicates invalid arguments. */
int cg_battle_target_column(const cg_battle_target_context *context, int actor, int positions[41]);
/* 2f9e00. attack_count is the cafd0 result, read only for weather 4.
   Returns native 1 expanded, 2 unchanged, -1 no target, -2 invalid/interrupted. */
int cg_battle_target_weather(const cg_battle_target_context *context, int actor, int weather,
                                int attack_count, int positions[41]);
/* c5350 action 18/4000 table traversal, after AN/AM selection. Consumes one
   raw engine draw; random_u32 uses random_context. arc selects action 4000's
   six-position minimum. Returns selected count or -1 invalid. */
int cg_battle_target_sweep(const cg_battle_target_context *context, int actor, int target,
                            int limit, int arc, int positions[41]);
/* 2e3b20 action-4002 collateral row. Call for indices 0..4 immediately before
   each hit so prior HP changes are visible. side is the source's raw side.
   Returns a position, -1 skipped (self/dead/absent), -2 invalid. */
int cg_battle_target_collateral(const cg_battle_target_context *context, int actor, int side, int index);

#endif
