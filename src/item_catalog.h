#ifndef CG_ITEM_CATALOG_H
#define CG_ITEM_CATALOG_H

#include "item_material.h"
#include "item_recipe.h"
#include "item_auto.h"

typedef struct {
    const char *templates;
    const char *recipes;
    const char *materials;
    const char *mappings;
    const char *mappings_encoding;
    const char *auto_items;
} cg_item_catalog_paths;

typedef struct {
    int *item_ids;
    size_t count;
} cg_item_catalog_bucket;

typedef struct {
    cg_item_template_table *templates;
    cg_item_recipes *recipes;
    cg_item_material_table *materials;
    cg_item_material_mappings mappings;
    cg_item_auto_table *auto_items;
    cg_item_catalog_bucket groups[8][30];
} cg_item_catalog;

cg_map_result cg_item_catalog_load(const cg_item_catalog_paths *paths,
                                    const cg_skill_table *skills, cg_item_catalog **out);
cg_map_result cg_item_catalog_build_index(cg_item_catalog *catalog,
                                            const int *extended_types, size_t type_count);
cg_map_result cg_item_catalog_choose(const cg_item_catalog *catalog, int category,
                                       int maximum_rank, cg_item_template_random random,
                                       void *context, int *item_id);
/* Preserves native candidate order; -1 denotes a gold candidate. */
cg_map_result cg_item_catalog_box_loot(const cg_item_catalog *catalog, int box_id, int members, int rank,
                                        cg_item_template_random random, void *context, int item_ids[64], size_t *count);
cg_map_result cg_item_catalog_box_select(const int *item_ids, size_t count, int32_t rank,
                                            cg_item_template_random random, void *context,
                                            int *item_id, int32_t *gold);
void cg_item_catalog_free(cg_item_catalog *catalog);

#endif
