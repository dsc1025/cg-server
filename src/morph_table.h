#ifndef CG_MORPH_TABLE_H
#define CG_MORPH_TABLE_H

#include "map_file.h"

typedef struct {
    int fields[3];
} cg_morph_record;

typedef struct {
    cg_morph_record *entries;
    size_t count;
} cg_morph_table;

typedef int (*cg_morph_random)(void *context, int minimum, int maximum);

cg_map_result cg_morph_table_load(const char *path, cg_morph_table **out);
cg_map_result cg_morph_puk2_load(const char *path, cg_morph_table **out);
cg_map_result cg_guise_load(const char *path, cg_morph_table **out);
void cg_morph_table_free(cg_morph_table *table);
int cg_morph_puk2_allowed(const cg_morph_table *table, int id);
size_t cg_morph_candidates(const cg_morph_table *table, int threshold,
                           int *out, size_t capacity);
int cg_morph_choose(const cg_morph_table *table, int threshold, cg_morph_random random,
                     void *context, int *image_id);

#endif
