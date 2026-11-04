#ifndef CG_ITEM_LIMIT_H
#define CG_ITEM_LIMIT_H

#include "map_file.h"

typedef struct {
    int item_id;
    int minutes;
} cg_item_limit;

typedef struct {
    cg_item_limit *entries;
    size_t count;
} cg_item_limit_table;

cg_map_result cg_item_limit_load(const char *path, cg_item_limit_table **out);
void cg_item_limit_free(cg_item_limit_table *table);
const cg_item_limit *cg_item_limit_find(const cg_item_limit_table *table, int item_id);
int cg_item_limit_minutes(const cg_item_limit_table *table, int item_id);

#endif
