#ifndef CG_CHARACTER_GROWTH_H
#define CG_CHARACTER_GROWTH_H

#include "character_login_state.h"
#include "character_pets.h"

typedef struct {
    const cg_experience_table *experience;
    int use_custom;
    int maximum_level;
    int32_t character_points;
    int32_t pet_points;
    int maximum_allocation;
    cg_item_template_random random;
    void *random_context;
} cg_character_growth_context;

/* Native 0x14007f310: consumes experience; points and pet growth follow in the caller. */
int cg_character_gain_levels(cg_character_login_state *state,
                                const cg_character_growth_context *context, int *levels);
int cg_character_pet_gain_levels(cg_character_pet *pet,
                                    const cg_character_growth_context *context, int *levels);
int cg_character_advance_levels(cg_character_login_state *state,
                                const cg_character_growth_context *context, int *levels);
int cg_character_pet_advance_levels(cg_character_pet *pet,
                                    const cg_character_login_state *owner,
                                    const cg_character_growth_context *context,
                                    const cg_character_pet_loyalty_context *loyalty, int *levels);
/* Native 0x140306b60 applies one growth step at the pet's current level. */
int cg_character_pet_grow(cg_character_pet *pet, int maximum_allocation,
                            int32_t points_per_level, cg_item_template_random random, void *context);
/* Returns 1 applied, 2 over half the total, 3 negative, or -1 invalid; rejection retains attributes. */
int cg_character_adjust_attributes(int32_t attributes[5], const int32_t changes[5]);
int cg_character_reset_points(cg_character_login_state *state);
/* Returns 1 changed, 0 rejected, -1 invalid object; attribute uses native order 0..4. */
int cg_character_allocate_point(cg_character_login_state *state, int attribute);
int cg_character_pet_allocate_point(cg_character_pet *pet, int attribute);

#endif
