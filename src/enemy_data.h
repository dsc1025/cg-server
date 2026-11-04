#ifndef CG_ENEMY_DATA_H
#define CG_ENEMY_DATA_H

#include "map_file.h"
#include "dungeon_random.h"

#include <stdint.h>

typedef struct {
    int fields[45];
    char name[32];
    int style;
} cg_enemy_base;

typedef struct {
    cg_enemy_base *entries;
    size_t count;
} cg_enemy_base_table;

typedef struct {
    int fields[46];
    char names[2][64];
    int base_index;
} cg_enemy;

typedef struct {
    cg_enemy *entries;
    size_t count;
} cg_enemy_table;

typedef struct {
    int32_t attributes[5];
    int32_t allocation[5];
    int32_t packed_allocation;
    int32_t rank;
} cg_enemy_initial_attributes;

typedef int (*cg_enemy_attribute_random)(void *context, int minimum, int maximum);

/* shuffle retains the native independent minstd state; random supplies the shared range source. */
int cg_enemy_generate_allocation(int maximum_drop, cg_dungeon_random *shuffle,
                                    cg_enemy_attribute_random random, void *context, uint32_t *out);

/* Rolls are supplied in native order; level_steps is the native level multiplier, not the display level. */
int cg_enemy_calculate_initial_attributes(const cg_enemy_base *base, int32_t level_steps,
                                            int growth_roll, uint32_t allocation_roll,
                                            const int bonus_rolls[10], int32_t maximum_allocation,
                                            cg_enemy_initial_attributes *out);
/* f1090 keeps negative allocation values before packing and bonus distribution. */
int cg_enemy_calculate_guardian_attributes(const cg_enemy_base *base, int32_t level_steps,
                                             int growth_roll, uint32_t allocation_roll,
                                             const int bonus_rolls[10], int32_t maximum_allocation,
                                             cg_enemy_initial_attributes *out);

cg_map_result cg_enemy_base_load(const char *path, cg_enemy_base_table **out);
cg_map_result cg_enemy_base_load_styles(const char *path, const char *encoding,
                                         cg_enemy_base_table *table);
void cg_enemy_base_free(cg_enemy_base_table *table);
int cg_enemy_base_find_index(const cg_enemy_base_table *table, int id);
cg_map_result cg_enemy_load(const char *path, const cg_enemy_base_table *bases,
                            cg_enemy_table **out);
void cg_enemy_free(cg_enemy_table *table);
int cg_enemy_find_index(void *context, int id);
int cg_enemy_find_first_index(void *context, int id);

#endif
