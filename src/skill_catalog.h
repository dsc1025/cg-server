#ifndef CG_SKILL_CATALOG_H
#define CG_SKILL_CATALOG_H

#include "tech_data.h"
#include "skill_exp.h"
#include "skill_group.h"
#include "passive_skill.h"
#include "job_data.h"

typedef struct {
    const char *jobs;
    const char *ancestry;
    const char *skills;
    const char *experience;
    const char *job_values;
    const char *techs;
    const char *groups;
    const char *passive;
    const char *passive_encoding;
} cg_skill_catalog_paths;

typedef struct {
    cg_job_table *jobs;
    cg_job_ancestry_table *ancestry;
    cg_skill_table *skills;
    cg_skill_exp_table *experience;
    cg_tech_table *techs;
    cg_skill_group_table *groups;
    cg_passive_skill_table *passive;
} cg_skill_catalog;

cg_map_result cg_skill_catalog_load(const cg_skill_catalog_paths *paths,
                                     size_t level_count,
                                     cg_skill_catalog **out);
void cg_skill_catalog_free(cg_skill_catalog *catalog);

#endif
