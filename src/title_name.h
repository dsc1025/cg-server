#ifndef CG_TITLE_NAME_H
#define CG_TITLE_NAME_H

#include "map_file.h"

typedef struct {
    int id;
    unsigned char name[32];
} cg_title_name;

typedef struct {
    cg_title_name *entries;
    size_t count;
} cg_title_names;

cg_map_result cg_title_names_load(const char *path, cg_title_names **out);
int cg_title_names_find_index(const cg_title_names *table, int id);
void cg_title_names_free(cg_title_names *table);

#endif
