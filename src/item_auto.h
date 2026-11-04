#ifndef CG_ITEM_AUTO_H
#define CG_ITEM_AUTO_H

#include "map_file.h"

typedef struct {
    int fields[15];
    char name[32];
} cg_item_auto_record;

typedef struct {
    cg_item_auto_record *entries;
    size_t count;
    size_t parsed_count;
} cg_item_auto_table;

cg_map_result cg_item_auto_load(const char *path, cg_item_auto_table **out);
const cg_item_auto_record *cg_item_auto_find(const cg_item_auto_table *table, int id);
void cg_item_auto_free(cg_item_auto_table *table);

#endif
