#ifndef CG_SKILL_GROUP_H
#define CG_SKILL_GROUP_H

#include "skill_data.h"

typedef struct {
    int id;
    int *skill_ids;
    size_t count;
} cg_skill_group;

typedef struct {
    cg_skill_group *entries;
    size_t count;
} cg_skill_group_table;

cg_map_result cg_skill_group_load(const char *path, const cg_skill_table *skills,
                                   cg_skill_group_table **out);
const cg_skill_group *cg_skill_group_find(const cg_skill_group_table *table, int id);
int cg_skill_group_contains(const cg_skill_group_table *table, int group_id, int skill_id);
void cg_skill_group_free(cg_skill_group_table *table);

#endif
