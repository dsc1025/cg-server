#ifndef CG_CHARACTER_STATS_H
#define CG_CHARACTER_STATS_H

#include "map_file.h"
#include "suit_data.h"

#include <stdint.h>

typedef struct {
    float values[5][7];
} cg_character_stat_coefficients;

typedef struct {
    cg_character_stat_coefficients player;
    cg_character_stat_coefficients pet;
    cg_character_stat_coefficients enemy;
} cg_character_stat_tables;

typedef struct {
    int32_t flat[7];
    int32_t percent[7];
} cg_character_stat_adjustment;

typedef struct {
    int32_t values[7];
    int32_t attributes[5];
    int32_t elements[4];
    int32_t power;
    int32_t dex;
    int32_t intelligence;
    int32_t charm;
    int32_t fame;
    int32_t luck;
    int32_t base_recovery;
} cg_character_status_values;

void cg_character_stat_tables_init(cg_character_stat_tables *tables);
cg_map_result cg_character_stat_tables_load(const char *path, cg_character_stat_tables *tables);
const cg_character_stat_coefficients *cg_character_stat_tables_select(
                                        const cg_character_stat_tables *tables, int kind);

/* Seven results follow native runtime fields 0x6d4 through 0x6ec. */
int cg_character_base_stats(const int32_t own_attributes[5],
                            const int32_t effective_attributes[5],
                            const cg_character_stat_coefficients *coefficients,
                            int32_t output[7]);
int cg_character_base_apply(const int32_t values[7],
                            const cg_character_stat_adjustment *adjustment,
                            int32_t output[7]);
/* Apply in active suit order after equipment; excludes extended fields and their caps. */
int cg_character_suit_base_stats(const cg_suit_table *suits, const int32_t *active,
                                    size_t count, const int32_t values[7], int32_t output[7]);

#endif
