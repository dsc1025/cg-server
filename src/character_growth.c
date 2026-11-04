#include "character_growth.h"

#include <stdint.h>

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

static int32_t truncate_value(double value)
{
    if (!(value >= -2147483648.0 && value < 2147483648.0)) return INT32_MIN;
    return (int32_t)value;
}

static int gain_levels(int32_t *level, int32_t *experience, int32_t *player_value,
                        const cg_character_growth_context *context, int *levels)
{
    int32_t pending_level;
    int32_t pending_experience;
    uint32_t pending_value;
    int gained = 0;

    if (level == NULL || experience == NULL || context == NULL || levels == NULL ||
        *level < 0 || (context->use_custom == 1 && context->experience != NULL &&
        context->experience->count != 0 && context->experience->values == NULL)) return 0;
    pending_level = *level;
    pending_experience = *experience;
    pending_value = player_value == NULL ? 0 : (uint32_t)*player_value;
    while (pending_level < INT32_MAX) {
        int required;

        if (!cg_level_experience_get(context->experience, context->use_custom,
                                    context->maximum_level, pending_level + 1, &required)) return 0;
        if (required < 0 || pending_experience < required) break;
        pending_experience -= required;
        ++pending_level;
        ++gained;
        if (player_value != NULL) pending_value += (uint32_t)pending_level * 10u;
    }
    *level = pending_level;
    *experience = pending_experience;
    if (player_value != NULL) {
        *player_value = pending_value <= INT32_MAX ? (int32_t)pending_value :
                            -1 - (int32_t)(UINT32_MAX - pending_value);
    }
    *levels = gained;
    return 1;
}

int cg_character_gain_levels(cg_character_login_state *state,
                                const cg_character_growth_context *context, int *levels)
{
    if (state == NULL || state->integers[0] != 1) return 0;
    return gain_levels(state->integers + 8, state->integers + 41,
                        state->integers + 245, context, levels);
}

int cg_character_pet_gain_levels(cg_character_pet *pet,
                                    const cg_character_growth_context *context, int *levels)
{
    if (pet == NULL || pet->fields[0] != 3) return 0;
    return gain_levels(pet->fields + 8, pet->fields + 41, NULL, context, levels);
}

int cg_character_pet_grow(cg_character_pet *pet, int maximum_allocation,
                            int32_t points_per_level, cg_item_template_random random, void *context)
{
    static const unsigned shifts[5] = {24, 18, 12, 6, 0};
    static const int ranges[5] = {20, 30, 40, 50, 60};
    float increments[5];
    int range;
    size_t i;
    volatile double total;

    if (pet == NULL || pet->fields[0] != 3 || random == NULL) return 0;
    range = (uint32_t)pet->fields[68] < 5u ? ranges[pet->fields[68]] : 20;
    for (i = 0; i < 5; ++i) {
        int32_t allocation = maximum_allocation < 64 ?
                                (int32_t)(((uint32_t)pet->fields[45] >> shifts[i]) & 63u) :
                                pet->bonus[i];
        int roll = random(context, -range, range);
        volatile float base = (float)allocation;
        volatile float scaled = base * 4.2f;
        volatile double random_scaled = (double)roll * 0.01;
        volatile float adjustment = (float)random_scaled;
        volatile float increment = scaled + adjustment;

        increments[i] = increment;
    }
    for (i = 0; i < 5; ++i) {
        pet->fields[11 + i] = signed_value((uint32_t)pet->fields[11 + i] +
                                            (uint32_t)truncate_value(increments[i]));
    }
    total = (double)increments[0] * 1.2;
    {
        volatile double part = (double)increments[1] * 1.2;

        total = total + part;
        part = (double)increments[2] * 1.1;
        total = total + part;
        part = (double)increments[3] * 1.1;
        total = total + part;
    }
    total = total + (double)increments[4];
    total = total / 100.0;
    total = total + 6.0;
    total = total + (pet->fields[8] % 3 == 0 ? 1.0 : 0.0);
    total = total + (double)pet->work_894;
    pet->work_894 = truncate_value(total);
    pet->fields[42] = signed_value((uint32_t)pet->fields[42] + (uint32_t)points_per_level);
    return 1;
}

int cg_character_advance_levels(cg_character_login_state *state,
                                const cg_character_growth_context *context, int *levels)
{
    int gained;

    if (levels == NULL || !cg_character_gain_levels(state, context, &gained)) return 0;
    if (gained > 0) {
        state->integers[42] = signed_value((uint32_t)state->integers[42] +
                                            (uint32_t)context->character_points * (uint32_t)gained);
    }
    *levels = gained;
    return 1;
}

int cg_character_pet_advance_levels(cg_character_pet *pet,
                                    const cg_character_login_state *owner,
                                    const cg_character_growth_context *context,
                                    const cg_character_pet_loyalty_context *loyalty, int *levels)
{
    cg_character_pet pending;
    int gained;
    int i;

    if (pet == NULL || context == NULL || levels == NULL) return 0;
    pending = *pet;
    if (!cg_character_pet_gain_levels(&pending, context, &gained)) return 0;
    for (i = 0; i < gained; ++i) {
        if (!cg_character_pet_grow(&pending, context->maximum_allocation,
                                    context->pet_points, context->random, context->random_context) ||
            !cg_character_pet_adjust_loyalty(&pending, owner, loyalty, 500)) return 0;
    }
    *pet = pending;
    *levels = gained;
    return 1;
}

static int allocate_point(int32_t fields[], int attribute, int player)
{
    uint32_t combined;
    int32_t total;
    int32_t limit;
    size_t i;

    if ((unsigned)attribute >= 5u || fields[42] <= 0) return 0;
    combined = (uint32_t)fields[42] * 100u;
    for (i = 0; i < 5; ++i) combined += (uint32_t)fields[11 + i];
    total = signed_value(combined);
    limit = total / 2;
    if (player && total < 0 && total % 2 != 0) --limit;
    if (signed_value((uint32_t)fields[11 + attribute] + 99u) >= limit) return 0;
    fields[11 + attribute] = signed_value((uint32_t)fields[11 + attribute] + 100u);
    --fields[42];
    return 1;
}

int cg_character_allocate_point(cg_character_login_state *state, int attribute)
{
    if (state == NULL || state->integers[0] != 1) return -1;
    if ((state->data_flags & 1u) != 0) return 0;
    return allocate_point(state->integers, attribute, 1);
}

int cg_character_pet_allocate_point(cg_character_pet *pet, int attribute)
{
    if (pet == NULL || pet->fields[0] != 3) return -1;
    return allocate_point(pet->fields, attribute, 0);
}

int cg_character_reset_points(cg_character_login_state *state)
{
    uint32_t points;
    size_t i;

    if (state == NULL || state->integers[0] != 1) return -1;
    points = (uint32_t)state->integers[42];
    for (i = 0; i < 5; ++i) points += (uint32_t)(state->integers[11 + i] / 100);
    for (i = 0; i < 5; ++i) state->integers[11 + i] = 0;
    state->integers[42] = signed_value(points);
    return 1;
}

int cg_character_adjust_attributes(int32_t attributes[5], const int32_t changes[5])
{
    int32_t pending[5];
    uint32_t total = 0;
    int32_t limit;
    size_t i;

    if (attributes == NULL || changes == NULL) return -1;
    for (i = 0; i < 5; ++i) {
        pending[i] = signed_value((uint32_t)attributes[i] + (uint32_t)changes[i] * 100u);
        total += (uint32_t)pending[i];
    }
    limit = signed_value(total) / 2;
    for (i = 0; i < 5; ++i) {
        if (pending[i] > limit) return 2;
    }
    for (i = 0; i < 5; ++i) {
        if (pending[i] < 0) return 3;
    }
    for (i = 0; i < 5; ++i) attributes[i] = pending[i];
    return 1;
}
