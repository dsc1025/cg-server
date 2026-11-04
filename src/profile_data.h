#ifndef CG_PROFILE_DATA_H
#define CG_PROFILE_DATA_H

#include "map_file.h"

typedef struct {
    int fields[2];
    char text[256];
    int32_t counts[3];
} cg_profile_record;

typedef struct {
    cg_profile_record *entries;
    size_t count;
    int version;
} cg_profile_table;

cg_map_result cg_profile_load(const char *path, int version, cg_profile_table **out);
cg_map_result cg_about_load(const char *path, int version, cg_profile_table **out);
const cg_profile_record *cg_profile_find(const cg_profile_table *table, int id);
int cg_profile_adjust_count(cg_profile_table *table, int id, unsigned column, int add);
void cg_profile_free(cg_profile_table *table);

#endif
