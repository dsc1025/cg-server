#ifndef CG_BATTLE_POSITION_H
#define CG_BATTLE_POSITION_H

#include "battle_turn.h"
#include "battle_output.h"

typedef struct cg_battle_position_context {
    cg_battle_roster *roster;
    cg_battle_turn_order *order;
    const cg_battle_character_access *characters;
    int32_t *position_values;
    cg_battle_output *output;
    int (*message)(void *context, int character);
    void *context;
} cg_battle_position_context;

/* Native 0x1402e2770. silent skips queue changes and the POS fragment. */
int cg_battle_position_swap(int position, int silent, const cg_battle_position_context *context);
/* Action 66 effect 7 uses raw entry indices and leaves its position fragment to the caller. */
int cg_battle_position_random_swap(int position, const cg_battle_position_context *context, int *output_position);

typedef struct {
    int positions[10];
    int caster_positions[10];
} cg_battle_random_position_plan;

int cg_battle_position_random_plan(int caster_position, int battle_type, const int positions[21],
                                     const cg_battle_position_context *context, cg_battle_random_position_plan *result);

#endif
