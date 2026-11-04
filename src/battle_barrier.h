#ifndef CG_BATTLE_BARRIER_H
#define CG_BATTLE_BARRIER_H

#include "battle_actor.h"
#include "battle_roster.h"

typedef struct {
    int32_t tech;
    int32_t duration;
} cg_battle_barrier;

typedef struct {
    cg_battle_barrier *sides;
    const cg_battle_character_access *characters;
    const cg_battle_actor_access *actors;
    const cg_tech_table *techs;
} cg_battle_barrier_context;

/* Native 0x1400e7490; compatible with the hit context's barrier callback. */
int cg_battle_barrier_check(void *context, int attacker, int defender);

#endif
