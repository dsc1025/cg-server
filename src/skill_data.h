#ifndef CG_SKILL_DATA_H
#define CG_SKILL_DATA_H

#include "map_file.h"
#include "job_data.h"

typedef struct {
    int job_id;
    int value;
} cg_skill_job_value;

typedef struct {
    unsigned char name[64];
    int fields[18];
    cg_skill_job_value *jobs;
} cg_skill_record;

typedef struct {
    cg_skill_record *entries;
    size_t count;
    size_t job_capacity;
} cg_skill_table;

cg_map_result cg_skill_load(const char *path, size_t job_capacity, cg_skill_table **out);
cg_map_result cg_skill_load_job_values(const char *path, cg_skill_table *table);
int cg_skill_find_index(const cg_skill_table *table, int id);
int cg_skill_job_limit_at(const cg_skill_table *table, const cg_job_table *jobs,
                         size_t index, int job_id);
int cg_skill_job_limit(const cg_skill_table *table, const cg_job_table *jobs,
                        int skill_id, int job_id);
void cg_skill_free(cg_skill_table *table);

#endif
