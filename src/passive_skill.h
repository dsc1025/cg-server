#ifndef CG_PASSIVE_SKILL_H
#define CG_PASSIVE_SKILL_H

#include "map_file.h"

typedef struct {
    int *ids;
    size_t count;
} cg_passive_skill_table;

cg_map_result cg_passive_skill_load(const char *path, const char *encoding,
                                     cg_passive_skill_table **out);
int cg_passive_skill_contains(const cg_passive_skill_table *table, int id);
void cg_passive_skill_free(cg_passive_skill_table *table);

#endif
