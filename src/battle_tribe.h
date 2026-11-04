#ifndef CG_BATTLE_TRIBE_H
#define CG_BATTLE_TRIBE_H

#include "battle_strike.h"

typedef struct {
    cg_character_pool *characters;
    const cg_enemy_base_table *bases;
    const cg_job_table *jobs;
    const cg_battle_tribe_relation *extended;
    size_t count;
    int (*category)(void *context, int type);
    int (*shield)(void *context, int type);
    int (*rank)(void *context, int job_index, int type);
    void *context;
} cg_battle_tribe_context;

/* tribe_rate callback; includes native 0x1400d1db0 equipment adjustments. */
int cg_battle_strike_tribe_rate(void *context, const cg_battle_strike_actor *attacker,
                                const cg_battle_strike_actor *defender, int32_t *rate);
/* Native 0x1400d1db0 alone, without the base tribe table. */
int cg_battle_equipment_tribe_rate(const cg_battle_tribe_context *context,
                                    const cg_battle_strike_actor *attacker,
                                    const cg_battle_strike_actor *defender, int32_t *rate);

#endif
