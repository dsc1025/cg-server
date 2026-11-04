#ifndef CG_CHARACTER_AREA_H
#define CG_CHARACTER_AREA_H

#include "character_login_state.h"
#include "encounter_file.h"

typedef struct {
    int32_t values[2];
    int32_t previous;
    int32_t transition;
    int32_t override_89c;
    int32_t override_8a0;
    int32_t override_8a4;
} cg_character_area_state;

int cg_character_area_update(const cg_character_login_state *character,
                                const cg_map_registry *maps, const cg_encounter_file *encounters,
                                cg_character_area_state *area);

#endif
