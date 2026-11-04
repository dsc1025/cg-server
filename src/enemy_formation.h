#ifndef CG_ENEMY_FORMATION_H
#define CG_ENEMY_FORMATION_H

#include "enemy_data.h"
#include "enemy_group.h"

typedef struct {
    int enemy_index;
    int weight;
    int mandatory_count;
    int once;
    int maximum;
} cg_enemy_formation_candidate;

typedef struct {
    cg_enemy_formation_candidate candidates[10];
    size_t count;
    int total_weight;
    int minimum_count;
    int maximum_count;
} cg_enemy_formation_plan;

typedef struct {
    int enemy_indexes[16];
    size_t count;
    int available; /* The native sampler can return an empty formation. */
} cg_enemy_formation;

typedef struct {
    int next_encounter;
    int32_t level;
    int32_t level_range;
    cg_enemy_formation formation;
    int enemy_indexes[10];
} cg_enemy_encounter_formation;

cg_map_result cg_enemy_formation_prepare(const cg_enemy_group *group,
                                         const cg_enemy_table *enemies, int maximum_count,
                                         cg_enemy_formation_plan *plan);
cg_map_result cg_enemy_formation_sample(const cg_enemy_formation_plan *plan,
                                        const cg_enemy_table *enemies,
                                        const cg_enemy_base_table *bases,
                                        cg_enemy_group_random random, void *context,
                                        cg_enemy_formation *formation);
cg_map_result cg_enemy_formation_arrange(const cg_enemy_formation *formation,
                                         int positions[10], cg_enemy_group_random random,
                                         void *context, int enemy_indexes[10]);
cg_map_result cg_enemy_formation_positions(int positions[10], cg_enemy_group_random random, void *context);
/* ff4c0: kind 1 selects 611/613 (99/1), other kinds 612/613 (90/10).
   Returns 1 found, 0 absent, -1 invalid; the draw precedes table lookup. */
int cg_enemy_formation_special_encounter(int kind, const cg_encounter_file *encounters,
                                            cg_enemy_group_random random, void *context, size_t *index);
/* affb0 metadata and formation selection, excluding VSEnemyCreateEvent. */
cg_map_result cg_enemy_formation_encounter(const cg_enemy_group_table *groups,
                                           const cg_encounter_file *encounters, size_t index,
                                           const cg_enemy_table *enemies, const cg_enemy_base_table *bases,
                                           cg_enemy_group_has_item has_item, void *item_context,
                                           cg_enemy_group_random random, void *random_context,
                                           int positions[10], cg_enemy_encounter_formation *out);
cg_map_result cg_enemy_formation_generate(const cg_enemy_group_table *groups,
                                          const cg_encounter_record *encounter,
                                          const cg_enemy_table *enemies,
                                          const cg_enemy_base_table *bases,
                                          cg_enemy_group_has_item has_item,
                                          void *item_context,
                                          cg_enemy_group_random random,
                                          void *random_context, int positions[10],
                                          cg_enemy_formation *formation,
                                          int enemy_indexes[10]);

#endif
