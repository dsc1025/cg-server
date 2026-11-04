#ifndef CG_EXPERIENCE_DATA_H
#define CG_EXPERIENCE_DATA_H

#include "map_file.h"

typedef struct {
    int *values;
    size_t count;
} cg_experience_table;

typedef struct {
    int values[2];
} cg_party_experience;

typedef struct {
    cg_party_experience *entries;
    size_t count;
} cg_party_experience_table;

cg_map_result cg_experience_load(const char *path, cg_experience_table **out);
int cg_experience_get(const cg_experience_table *table, size_t index, int *value);
int cg_level_experience_get(const cg_experience_table *table, int use_custom,
                             int maximum_level, int level, int *value);
void cg_experience_free(cg_experience_table *table);
cg_map_result cg_party_experience_load(const char *path, cg_party_experience_table **out);
int cg_party_experience_get(const cg_party_experience_table *table, int member_count,
                             int leader, int *value);
int cg_party_experience_rate(const cg_party_experience_table *table, int use_custom,
                              int member_count, int leader, int *value);
void cg_party_experience_free(cg_party_experience_table *table);

#endif
