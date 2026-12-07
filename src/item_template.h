#ifndef CG_ITEM_TEMPLATE_H
#define CG_ITEM_TEMPLATE_H

#include "map_file.h"

typedef struct {
    int fields[79];
    int ranges[79];
    char strings[13][32];
} cg_item_template;

typedef struct {
    cg_item_template *entries;
    size_t count;
    /* Zero permits unbounded lookup; positive values are exclusive native index bounds. */
    int id_limit;
} cg_item_template_table;

extern const int cg_item_default_fields[79];

typedef int (*cg_item_template_random)(void *context, int minimum, int maximum);

cg_map_result cg_item_template_load(const char *path, cg_item_template_table **out);
void cg_item_template_free(cg_item_template_table *table);
const cg_item_template *cg_item_template_find(const cg_item_template_table *table, int id);
int cg_item_template_category(const cg_item_template *item, int extended_type_registered);
cg_map_result cg_item_template_pilot_item(const cg_item_template_table *table,
                                           cg_item_template_random random, void *context,
                                           int *item_id);
cg_map_result cg_item_template_randomize_fields(const cg_item_template *item, int fields[79],
                                                cg_item_template_random random, void *context);

#endif
