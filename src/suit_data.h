#ifndef CG_SUIT_DATA_H
#define CG_SUIT_DATA_H

#include "item_template.h"

typedef struct {
    int fields[36];
    int item_ids[128];
    int item_count;
    char text[3][128];
} cg_suit_record;

typedef struct {
    cg_suit_record *entries;
    size_t count;
} cg_suit_table;

cg_map_result cg_suit_load(const char *path, const cg_item_template_table *items,
                            cg_suit_table **out);
const cg_suit_record *cg_suit_find(const cg_suit_table *table, int id);
void cg_suit_free(cg_suit_table *table);

#endif
