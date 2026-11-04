#ifndef CG_TECH_DATA_H
#define CG_TECH_DATA_H

#include "skill_data.h"

typedef struct {
    unsigned char text[3][256];
    int fields[12];
    int parameters[10];
    int skill_index;
    int handler_index;
    int handler_type;
} cg_tech_record;

typedef struct {
    cg_tech_record *entries;
    size_t count;
} cg_tech_table;

cg_map_result cg_tech_load(const char *path, const cg_skill_table *skills,
                           cg_tech_table **out);
int cg_tech_find_index(const cg_tech_table *table, int id);
void cg_tech_free(cg_tech_table *table);

#endif
