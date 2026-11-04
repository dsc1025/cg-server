#ifndef CG_BATTLE_COVER_H
#define CG_BATTLE_COVER_H

#include "battle_target.h"
#include "battle_skill.h"

typedef struct {
    cg_battle_runtime *battle;
    const cg_battle_target_context *targets;
    const cg_battle_skill_context *skills;
    int (*equipment_flags)(void *context, int character, uint32_t *flags);
    void *context;
} cg_battle_cover_context;

/* Native 0x1400d3150. Returns position, -1 if none, -2 on invalid inputs.
   excluded is an absolute position; character receives the selected runtime number. */
int cg_battle_cover_select(const cg_battle_cover_context *context, int attacker, int defender,
                            int excluded, int *character);
/* Native 0x1400e9490; context is the character pool. */
int cg_battle_cover_equipment_flags(void *context, int character, uint32_t *flags);

#endif
