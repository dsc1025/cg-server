#ifndef CG_HEAD_COVER_H
#define CG_HEAD_COVER_H

#include "map_file.h"

typedef struct {
    int item_id;
    int image_id;
} cg_head_cover;

typedef struct {
    cg_head_cover *entries;
    size_t count;
} cg_head_cover_table;

typedef struct {
    int id;
    int category;
} cg_head_gear;

typedef struct {
    cg_head_gear *entries;
    size_t count;
} cg_head_gear_table;

cg_map_result cg_head_cover_load(const char *path, cg_head_cover_table **out);
int cg_head_cover_find(const cg_head_cover_table *table, int item_id, int *image_id);
int cg_head_cover_default(int item_id, int *image_id);
cg_map_result cg_head_gear_load(const char *path, cg_head_gear_table **out);
int cg_head_gear_category(const cg_head_gear_table *table, int id);
/* A null covers table selects the native built-in mapping. */
int cg_head_cover_select(const cg_head_cover_table *covers, const cg_head_gear_table *gear,
                            int mode, const int32_t *item_ids, const int *enabled,
                            size_t count, int32_t effects[3]);
void cg_head_gear_free(cg_head_gear_table *table);
void cg_head_cover_free(cg_head_cover_table *table);

#endif
