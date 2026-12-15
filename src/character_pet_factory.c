#include "character_pets.h"
#include "utf8.h"

#include <string.h>

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

static void copy_text(char *output, size_t capacity, const char *source, size_t size)
{
    size_t position = 0;

    while (position < size && source[position] != '\0' && position < capacity - 1) {
        size_t width = cg_utf8_width(source[position]);

        if (width == 0 || width > size - position || width > capacity - position - 1) break;
        position += width;
    }
    if (position != 0) memcpy(output, source, position);
    output[position] = '\0';
}

int cg_character_pet_generate_source(int enemy_index, int32_t level, int32_t level_range,
                                        const cg_character_pet_source_context *context,
                                        cg_character_login_state *state, cg_character_pet_source *source)
{
    cg_character_login_state pending_state = {0};
    cg_character_pet_source pending = {0};
    cg_enemy_initial_attributes initial;
    const cg_enemy *enemy;
    const cg_enemy_base *base;
    int32_t steps;
    int32_t effective[5];
    int32_t values[7];
    uint32_t allocation;
    int growth;
    int bonus[10];
    int32_t sequence = 0;
    size_t i;

    if (context == NULL || state == NULL || source == NULL || context->random == NULL ||
        (context->identity == NULL && context->identity_generator == NULL) ||
        context->stats == NULL || context->enemies == NULL ||
        context->bases == NULL || context->enemies->entries == NULL || context->bases->entries == NULL ||
        enemy_index < 0 || (size_t)enemy_index >= context->enemies->count) return 0;
    enemy = context->enemies->entries + enemy_index;
    if (enemy->base_index < 0 || (size_t)enemy->base_index >= context->bases->count ||
        memchr(enemy->names[0], '\0', sizeof(enemy->names[0])) == NULL) return 0;
    base = context->bases->entries + enemy->base_index;
    if (level < 1) {
        level = context->random(context->random_context, enemy->fields[2], enemy->fields[3]);
        steps = signed_value((uint32_t)level - 1u);
    } else if (enemy->fields[41] == 0) {
        int32_t lower = signed_value((uint32_t)level - (uint32_t)level_range);
        int32_t upper = signed_value((uint32_t)level + (uint32_t)level_range);

        if (lower < 1) lower = 1;
        level = context->random(context->random_context, lower, upper);
        steps = signed_value((uint32_t)level - 1u);
    } else {
        steps = signed_value((uint32_t)level + (uint32_t)level_range);
        level = signed_value((uint32_t)steps + 1u);
    }
    growth = context->random(context->random_context, 5, 10);
    if (!cg_enemy_generate_allocation(context->maximum_drop, context->shuffle,
                                        context->random, context->random_context, &allocation)) return 0;
    if (context->identity != NULL) {
        if (!context->identity(context->identity_context, pending.extra)) return 0;
    } else if (!cg_character_identity_generate(context->identity_generator, pending.extra)) return 0;
    if (memchr(pending.extra, '\0', sizeof(pending.extra)) == NULL) return 0;
    for (i = 0; i < 10; ++i) bonus[i] = context->random(context->random_context, 0, 4);
    if (!cg_enemy_calculate_initial_attributes(base, steps, growth, allocation, bonus,
                                                context->maximum_allocation, &initial)) return 0;
    pending_state.integers[0] = 2;
    pending_state.integers[1] = base->fields[29];
    pending_state.integers[2] = base->fields[29];
    pending_state.integers[7] = 5;
    pending_state.integers[8] = level;
    for (i = 0; i < 5; ++i) pending_state.integers[11 + i] = initial.attributes[i];
    pending_state.integers[17] = base->fields[3];
    for (i = 0; i < 10; ++i) pending_state.integers[18 + i] = base->fields[14 + i];
    pending_state.integers[28] = base->fields[26];
    pending_state.integers[29] = base->fields[27];
    pending_state.integers[30] = base->fields[12];
    pending_state.integers[31] = base->fields[13];
    pending_state.integers[45] = initial.packed_allocation;
    pending_state.integers[50] = base->fields[9];
    pending_state.integers[52] = base->fields[28];
    pending_state.integers[54] = base->fields[24];
    pending_state.integers[56] = initial.rank;
    pending_state.integers[58] = base->fields[0];
    memcpy(pending.allocation, initial.allocation, sizeof(pending.allocation));
    for (i = 0; i < 10; ++i) {
        pending.skills[i] = base->fields[35 + i];
        pending.skill_sequences[i] = pending.skills[i] == -1 ? 0 : sequence++;
    }
    if (enemy->fields[8] <= 0 && enemy->fields[7] == -1 && steps >= 0) {
        /* The temporary enemy's discarded experience still consumes this shared random draw. */
        context->random(context->random_context, 90, 110);
    }
    copy_text(pending_state.name, sizeof(pending_state.name), base->name, sizeof(base->name));
    if (!cg_character_login_calculate_base(&pending_state, &pending_state, 0, 0,
                                            context->stats, effective, values)) return 0;
    pending_state.integers[9] = values[0];
    pending_state.integers[10] = values[1];
    if (strchr(enemy->names[0], '|') != NULL) {
        pending_state.integers[9] = signed_value((uint32_t)pending_state.integers[9] * 2u);
    }
    *state = pending_state;
    pending.state = state;
    *source = pending;
    return 1;
}

int cg_character_pet_create(const cg_character_pet_source *source,
                            const cg_character_pet_creation_context *context, cg_character_pet *out)
{
    cg_character_pet pending = {0};
    const cg_character_login_state *state;
    uint32_t attributes = 0;
    int experience;
    size_t i;

    if (source == NULL || source->state == NULL || context == NULL || out == NULL ||
        context->random == NULL) return 0;
    state = source->state;
    if (!cg_level_experience_get(context->experience, context->use_custom_experience,
                                context->maximum_level, state->integers[8], &experience)) return 0;
    pending.fields[0] = 3;
    pending.fields[1] = state->integers[1];
    pending.fields[2] = state->integers[1];
    pending.fields[7] = 5;
    memcpy(pending.fields + 8, state->integers + 8, 24 * sizeof(*pending.fields));
    pending.fields[32] = 5;
    pending.fields[33] = context->skill_limit;
    pending.fields[39] = context->walk_interval;
    pending.fields[41] = experience;
    pending.fields[45] = state->integers[45];
    pending.fields[50] = state->integers[50];
    pending.fields[52] = state->integers[52];
    pending.fields[54] = state->integers[54];
    pending.fields[67] = state->integers[56];
    pending.fields[69] = state->integers[58];
    pending.work_894 = 2000;
    if (pending.fields[8] > 1) {
        for (i = 0; i < 5; ++i) attributes += (uint32_t)pending.fields[11 + i];
        pending.work_894 = signed_value((uint32_t)(signed_value(attributes) / 100) + 2000u +
                                        (uint32_t)pending.fields[8] * 8u);
    }
    pending.fields[63] = context->random(context->random_context, 0, 4);
    memcpy(pending.skills, source->skills, sizeof(pending.skills));
    memcpy(pending.skill_sequences, source->skill_sequences, sizeof(pending.skill_sequences));
    memcpy(pending.bonus, source->allocation, sizeof(pending.bonus));
    copy_text(pending.strings[0], sizeof(pending.strings[0]), state->name, sizeof(state->name));
    copy_text(pending.extra, sizeof(pending.extra), source->extra, sizeof(source->extra));
    *out = pending;
    return 1;
}
