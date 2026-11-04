#ifndef CG_SKILL_EXP_H
#define CG_SKILL_EXP_H

#include "map_file.h"

typedef struct {
    int id;
    int values[128];
} cg_skill_exp_record;

typedef struct {
    cg_skill_exp_record *entries;
    size_t count;
    size_t level_count;
} cg_skill_exp_table;

cg_map_result cg_skill_exp_load(const char *path, size_t level_count,
                                cg_skill_exp_table **out);
int cg_skill_exp_find_index(const cg_skill_exp_table *table, int id);
void cg_skill_exp_free(cg_skill_exp_table *table);

#endif
