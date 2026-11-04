#ifndef CG_JOB_DATA_H
#define CG_JOB_DATA_H

#include "job_ancestry.h"

typedef struct {
    unsigned char names[2][64];
    int fields[76];
} cg_job_record;

typedef struct {
    cg_job_record *entries;
    size_t count;
} cg_job_table;

cg_map_result cg_job_load(const char *path, cg_job_table **out);
void cg_job_free(cg_job_table *table);
int cg_job_find_index(const cg_job_table *table, int id);
size_t cg_job_ancestry_missing_jobs(const cg_job_ancestry_table *ancestry,
                                    const cg_job_table *jobs);

#endif
