#ifndef CG_GENE_BOX_RATE_H
#define CG_GENE_BOX_RATE_H

#include "map_file.h"

typedef struct {
    int threshold;
    int wait_seconds;
} cg_gene_box_rate;

typedef struct {
    cg_gene_box_rate *entries;
    size_t count;
} cg_gene_box_rate_table;

cg_map_result cg_gene_box_rate_load(const char *path, cg_gene_box_rate_table **out);
int cg_gene_box_rate_wait(const cg_gene_box_rate_table *table, int current, int capacity);
void cg_gene_box_rate_free(cg_gene_box_rate_table *table);

#endif
