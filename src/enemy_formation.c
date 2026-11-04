#include "enemy_formation.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

static int signed_value(uint32_t value)
{
    return value <= INT_MAX ? (int)value : -1 - (int)(UINT32_MAX - value);
}

cg_map_result cg_enemy_formation_prepare(const cg_enemy_group *group,
                                         const cg_enemy_table *enemies, int maximum_count,
                                         cg_enemy_formation_plan *plan)
{
    cg_enemy_formation_plan pending;
    int total_weight = 0;
    int minimum = 0;
    int maximum = 0;
    size_t i;

    if (group == NULL || enemies == NULL || plan == NULL) return CG_MAP_INVALID_ARGUMENT;
    memset(&pending, 0, sizeof(pending));
    for (i = 0; i < 10; ++i) {
        int index = group->enemy_indexes[i];
        cg_enemy_formation_candidate *candidate;
        const cg_enemy *enemy;

        if (index == -1) continue;
        if (index < 0 || (size_t)index >= enemies->count) return CG_MAP_INVALID_FORMAT;
        enemy = &enemies->entries[index];
        candidate = &pending.candidates[pending.count++];
        candidate->enemy_index = index;
        candidate->weight = group->fields[13 + i];
        candidate->once = enemy->fields[41] == 1;
        if (candidate->once || group->fields[23 + i] == 1) {
            candidate->mandatory_count = enemy->fields[4];
            minimum = signed_value((uint32_t)minimum + (uint32_t)enemy->fields[4]);
        }
        candidate->maximum = enemy->fields[5];
        maximum = signed_value((uint32_t)maximum + (uint32_t)enemy->fields[5]);
        total_weight = signed_value((uint32_t)total_weight + (uint32_t)candidate->weight);
    }
    pending.total_weight = total_weight;
    pending.minimum_count = minimum > 0 ? minimum : 1;
    pending.maximum_count = maximum < maximum_count ? maximum : maximum_count;
    *plan = pending;
    return CG_MAP_OK;
}

static int formation_random(cg_enemy_group_random random, void *context,
                             int first, int second, int *value)
{
    int lower = first < second ? first : second;
    int upper = first < second ? second : first;

    *value = lower == upper ? lower : random(context, lower, upper);
    return *value >= lower && *value <= upper;
}

static int formation_row(const cg_enemy_table *enemies,
                          const cg_enemy_base_table *bases, int index, int *row)
{
    int base;

    if (index < 0 || (size_t)index >= enemies->count) return 0;
    base = enemies->entries[index].base_index;
    if (base < 0 || (size_t)base >= bases->count) return 0;
    *row = bases->entries[base].fields[31];
    return 1;
}

cg_map_result cg_enemy_formation_sample(const cg_enemy_formation_plan *plan,
                                        const cg_enemy_table *enemies,
                                        const cg_enemy_base_table *bases,
                                        cg_enemy_group_random random, void *context,
                                        cg_enemy_formation *formation)
{
    cg_enemy_formation pending;
    int once[10];
    int mandatory[10];
    int positive_minimum = 0;
    int desired;
    int constrained = 0;
    int attempt;
    size_t i;

    if (plan == NULL || enemies == NULL || bases == NULL || random == NULL ||
        formation == NULL || (enemies->count != 0 && enemies->entries == NULL) ||
        (bases->count != 0 && bases->entries == NULL)) return CG_MAP_INVALID_ARGUMENT;
    if (plan->count == 0 || plan->count > 10) {
        return CG_MAP_INVALID_FORMAT;
    }
    for (i = 0; i < 16; ++i) pending.enemy_indexes[i] = -1;
    pending.count = 0;
    pending.available = 1;
    for (i = 0; i < plan->count; ++i) {
        once[i] = plan->candidates[i].once;
        mandatory[i] = plan->candidates[i].mandatory_count;
        if (mandatory[i] > 0) {
            positive_minimum = signed_value((uint32_t)positive_minimum + (uint32_t)mandatory[i]);
        }
    }
    if (!formation_random(random, context, plan->minimum_count, plan->maximum_count,
                          &desired)) return CG_MAP_INVALID_ARGUMENT;
    if (desired > 16) return CG_MAP_INVALID_FORMAT;
    for (attempt = 0; desired > 0 && pending.count < (size_t)desired && attempt < 100;
         ++attempt) {
        size_t selected = plan->count;
        int index;
        int occurrences = 0;
        int matches = 0;
        int row;
        int limit;

        /* The native loop consumes priority entries before checking placement. */
        for (i = 0; i < plan->count; ++i) {
            if (once[i] == 1) {
                once[i] = 0;
                selected = i;
                break;
            }
        }
        if (selected == plan->count && positive_minimum != 0) {
            for (i = 0; i < plan->count; ++i) {
                if (mandatory[i] > 0) {
                    --mandatory[i];
                    positive_minimum = signed_value((uint32_t)positive_minimum - 1u);
                    selected = i;
                    break;
                }
            }
        }
        if (selected == plan->count) {
            int position;
            int cumulative = 0;

            if (!formation_random(random, context, 0,
                                  signed_value((uint32_t)plan->total_weight - 1u),
                                  &position)) return CG_MAP_INVALID_ARGUMENT;
            selected = plan->count - 1;
            for (i = 0; i + 1 < plan->count; ++i) {
                cumulative = signed_value((uint32_t)cumulative +
                                            (uint32_t)plan->candidates[i].weight);
                if (plan->candidates[i].weight != 0 && position < cumulative) {
                    selected = i;
                    break;
                }
            }
        }
        index = plan->candidates[selected].enemy_index;
        for (i = 0; i < pending.count; ++i) {
            if (pending.enemy_indexes[i] == index) ++occurrences;
        }
        for (i = 0; i < plan->count; ++i) {
            if (plan->candidates[i].enemy_index == index) ++matches;
        }
        if (index < 0 || (size_t)index >= enemies->count) continue;
        limit = signed_value((uint32_t)matches * (uint32_t)enemies->entries[index].fields[5]);
        if (occurrences >= limit || !formation_row(enemies, bases, index, &row)) continue;
        if (row == 1) {
            if (constrained >= 5) {
                --desired;
                continue;
            }
            if (pending.count >= 5) {
                for (i = 0; i < 5; ++i) {
                    int previous_row;

                    if (!formation_row(enemies, bases, pending.enemy_indexes[i],
                                       &previous_row)) break;
                    if (previous_row == 0) break;
                }
                if (i == 5 || !formation_row(enemies, bases, pending.enemy_indexes[i],
                                              &row) || row != 0) continue;
                pending.enemy_indexes[pending.count++] = pending.enemy_indexes[i];
                pending.enemy_indexes[i] = index;
                ++constrained;
                continue;
            }
            ++constrained;
        }
        pending.enemy_indexes[pending.count++] = index;
    }
    *formation = pending;
    return CG_MAP_OK;
}

cg_map_result cg_enemy_formation_positions(int positions[10], cg_enemy_group_random random, void *context)
{
    static const int defaults[3][10] = {
        { 0, 5, 1, 2, 6, 7, 3, 4, 8, 9 },
        { 5, 1, 2, 9, 8, 3, 4, 7, 6, 0 },
        { 9, 8, 7, 6, 5, 4, 3, 2, 1, 0 }
    };
    int pattern;
    size_t i;

    if (positions == NULL || random == NULL) return CG_MAP_INVALID_ARGUMENT;
    /* c4860 draws a pattern even when the first position is not -1. */
    if (!formation_random(random, context, 0, 2, &pattern)) return CG_MAP_INVALID_ARGUMENT;
    if (positions[0] == -1) {
        memcpy(positions, defaults[pattern], sizeof(defaults[pattern]));
        for (i = 0; i < 10; ++i) {
            int first;
            int second;
            int value;

            if (!formation_random(random, context, 0, 9, &first) ||
                !formation_random(random, context, 0, 9, &second)) return CG_MAP_INVALID_ARGUMENT;
            value = positions[first];
            positions[first] = positions[second];
            positions[second] = value;
        }
    }
    return CG_MAP_OK;
}

cg_map_result cg_enemy_formation_arrange(const cg_enemy_formation *formation,
                                         int positions[10], cg_enemy_group_random random,
                                         void *context, int enemy_indexes[10])
{
    int order[10];
    int pending[10];
    int valid = 0;
    size_t i;

    if (formation == NULL || positions == NULL || random == NULL ||
        enemy_indexes == NULL || formation->count > 16) return CG_MAP_INVALID_ARGUMENT;
    memcpy(order, positions, sizeof(order));
    for (i = 0; i < 10; ++i) {
        pending[i] = formation->enemy_indexes[i];
        if (order[i] >= 0 && order[i] < 10) ++valid;
    }
    if (valid == 0 && cg_enemy_formation_positions(order, random, context) != CG_MAP_OK)
        return CG_MAP_INVALID_ARGUMENT;
    /* Without VSEnemyCreateEvent, sampled enemies and preferred slots stay separate. */
    memcpy(positions, order, sizeof(order));
    memcpy(enemy_indexes, pending, sizeof(pending));
    return CG_MAP_OK;
}

cg_map_result cg_enemy_formation_generate(const cg_enemy_group_table *groups,
                                          const cg_encounter_record *encounter,
                                          const cg_enemy_table *enemies,
                                          const cg_enemy_base_table *bases,
                                          cg_enemy_group_has_item has_item,
                                          void *item_context,
                                          cg_enemy_group_random random,
                                          void *random_context, int positions[10],
                                          cg_enemy_formation *formation,
                                          int enemy_indexes[10])
{
    const cg_enemy_group *group;
    cg_enemy_formation_plan plan = {0};
    cg_enemy_formation pending;
    cg_map_result result;
    int order[10];
    int arranged[10];
    size_t i;

    if (groups == NULL || encounter == NULL || enemies == NULL || bases == NULL ||
        has_item == NULL || random == NULL || positions == NULL || formation == NULL ||
        enemy_indexes == NULL || (groups->count != 0 && groups->entries == NULL) ||
        (enemies->count != 0 && enemies->entries == NULL) ||
        (bases->count != 0 && bases->entries == NULL)) return CG_MAP_INVALID_ARGUMENT;
    if (encounter->fields[10] < 1 || encounter->fields[10] > 10) {
        return CG_MAP_INVALID_FORMAT;
    }
    group = cg_enemy_group_select(groups, encounter, has_item, item_context,
                                   random, random_context);
    if (group != NULL) {
        result = cg_enemy_formation_prepare(group, enemies, encounter->fields[10], &plan);
        if (result != CG_MAP_OK) return result;
    }
    if (plan.count == 0) {
        for (i = 0; i < 16; ++i) pending.enemy_indexes[i] = -1;
        pending.count = 0;
        pending.available = 0;
        for (i = 0; i < 10; ++i) enemy_indexes[i] = -1;
        *formation = pending;
        return CG_MAP_OK;
    }
    memcpy(order, positions, sizeof(order));
    if (group->names[1][0] == '\0') {
        order[0] = -1;
    } else {
        sscanf(group->names[1], "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d",
               &order[0], &order[1], &order[2], &order[3], &order[4],
               &order[5], &order[6], &order[7], &order[8], &order[9]);
    }
    result = cg_enemy_formation_sample(&plan, enemies, bases, random, random_context,
                                       &pending);
    if (result != CG_MAP_OK) return result;
    if (pending.count == 0) {
        for (i = 0; i < 10; ++i) arranged[i] = -1;
    } else {
        result = cg_enemy_formation_arrange(&pending, order, random, random_context,
                                            arranged);
        if (result != CG_MAP_OK) return result;
    }
    memcpy(positions, order, sizeof(order));
    memcpy(enemy_indexes, arranged, sizeof(arranged));
    *formation = pending;
    return CG_MAP_OK;
}

int cg_enemy_formation_special_encounter(int kind, const cg_encounter_file *encounters,
                                            cg_enemy_group_random random, void *context, size_t *index)
{
    int draw;
    int id;

    if (encounters == NULL || (encounters->count != 0 && encounters->entries == NULL) ||
        random == NULL || index == NULL) return -1;
    draw = random(context, 1, 100);
    if (draw < 1 || draw > 100) return -1;
    if (kind == 1) id = draw <= 99 ? 611 : 613;
    else id = draw <= 90 ? 612 : 613;
    return cg_encounter_file_find_id(encounters, id, index) ? 1 : 0;
}

cg_map_result cg_enemy_formation_encounter(const cg_enemy_group_table *groups,
                                           const cg_encounter_file *encounters, size_t index,
                                           const cg_enemy_table *enemies, const cg_enemy_base_table *bases,
                                           cg_enemy_group_has_item has_item, void *item_context,
                                           cg_enemy_group_random random, void *random_context,
                                           int positions[10], cg_enemy_encounter_formation *out)
{
    const cg_encounter_record *record;
    size_t next;
    int draw;

    if (encounters == NULL || encounters->entries == NULL || index >= encounters->count ||
        groups == NULL || enemies == NULL || bases == NULL || has_item == NULL || random == NULL ||
        positions == NULL || out == NULL) return CG_MAP_INVALID_ARGUMENT;
    if (encounters->active != NULL && !encounters->active[index]) return CG_MAP_INVALID_FORMAT;
    record = &encounters->entries[index];
    if (record->fields[10] < 1 || record->fields[10] > 10) return CG_MAP_INVALID_FORMAT;
    out->next_encounter = -1;
    draw = random(random_context, 1, 100);
    if (draw < 1 || draw > 100) return CG_MAP_INVALID_ARGUMENT;
    if (draw <= record->fields[13] && record->fields[12] != -1 &&
        cg_encounter_file_find_id(encounters, record->fields[12], &next)) {
        if (next > INT_MAX) return CG_MAP_INVALID_FORMAT;
        out->next_encounter = (int)next;
    }
    out->level = record->fields[34];
    out->level_range = record->fields[35];
    return cg_enemy_formation_generate(groups, record, enemies, bases, has_item, item_context,
        random, random_context, positions, &out->formation, out->enemy_indexes);
}
