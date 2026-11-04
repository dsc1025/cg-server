#ifndef CG_ITEM_MATERIAL_H
#define CG_ITEM_MATERIAL_H

#include "map_file.h"
#include "item_template.h"

typedef struct {
    int mode;
    int minimum;
    int maximum;
} cg_item_material_modifier;

typedef struct {
    int id;
    cg_item_material_modifier modifiers[24];
    char name[64];
} cg_item_material;

typedef struct {
    cg_item_material *entries;
    size_t count;
} cg_item_material_table;

typedef struct {
    int item_id;
    int item_type;
    int material_id;
} cg_item_material_mapping;

typedef struct {
    cg_item_material_mapping *entries;
    size_t count;
    size_t capacity;
} cg_item_material_mappings;

typedef int (*cg_item_material_random)(void *context, int minimum, int maximum);
typedef int (*cg_item_material_category)(void *context, int item_index);

cg_map_result cg_item_material_load(const char *path, cg_item_material_table **out);
void cg_item_material_free(cg_item_material_table *table);
const cg_item_material *cg_item_material_find(const cg_item_material_table *table, int id);
void cg_item_material_mappings_free(cg_item_material_mappings *mappings);
cg_map_result cg_item_material_mappings_load(const char *path, const char *encoding,
                                             const cg_item_template_table *items,
                                             const cg_item_material_table *materials,
                                             cg_item_material_mappings *mappings);
cg_map_result cg_item_material_mappings_set(cg_item_material_mappings *mappings,
                                            const cg_item_material_table *materials,
                                            int item_exists, int item_id, int item_type,
                                            int material_id);
int cg_item_material_mappings_find(const cg_item_material_mappings *mappings,
                                    int item_id, int item_type);
cg_map_result cg_item_material_select(int item_type, int mapped_id, int weapon_override,
                                      const int material_fields[79],
                                      cg_item_material_category category, void *context,
                                      int *selected_id);
cg_map_result cg_item_material_apply(const cg_item_material *material, int values[24],
                                     int scale_enabled, int scale_percent,
                                     cg_item_material_random random, void *context);
cg_map_result cg_item_material_apply_fields(const cg_item_material *material, int fields[79],
                                            int scale_enabled, int scale_percent,
                                            cg_item_material_random random, void *context);

#endif
