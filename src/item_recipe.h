#ifndef CG_ITEM_RECIPE_H
#define CG_ITEM_RECIPE_H

#include "item_template.h"
#include "skill_data.h"

typedef struct {
    int fields[14];
    unsigned char name[64];
} cg_item_recipe;

typedef struct {
    cg_item_recipe *entries;
    size_t count;
} cg_item_recipes;

cg_map_result cg_item_recipes_load(const char *path, const cg_skill_table *skills,
                                    const cg_item_template_table *items, cg_item_recipes **out);
int cg_item_recipes_find_index(const cg_item_recipes *table, int id);
int cg_item_recipes_find_for_skill(const cg_item_recipes *table, int skill_id, size_t start);
void cg_item_recipes_free(cg_item_recipes *table);

#endif

