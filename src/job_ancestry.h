#ifndef CG_JOB_ANCESTRY_H
#define CG_JOB_ANCESTRY_H

#include "map_file.h"

typedef struct {
    unsigned char name[64];
    int fields[16];
} cg_job_ancestry;

typedef struct {
    cg_job_ancestry *entries;
    size_t count;
} cg_job_ancestry_table;

cg_map_result cg_job_ancestry_load(const char *path, cg_job_ancestry_table **out);
void cg_job_ancestry_free(cg_job_ancestry_table *table);

#endif
