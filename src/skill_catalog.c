#include "skill_catalog.h"

#include <stdlib.h>

cg_map_result cg_skill_catalog_load(const cg_skill_catalog_paths *paths,
                                     size_t level_count,
                                     cg_skill_catalog **out)
{
    cg_skill_catalog *catalog;
    cg_map_result result;

    if (paths == NULL || out == NULL || paths->jobs == NULL || paths->ancestry == NULL ||
        paths->skills == NULL ||
        paths->experience == NULL || paths->job_values == NULL || paths->techs == NULL ||
        paths->groups == NULL || paths->passive == NULL || level_count > 128) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    catalog = calloc(1, sizeof(*catalog));
    if (catalog == NULL) return CG_MAP_NO_MEMORY;
    result = cg_job_load(paths->jobs, &catalog->jobs);
    if (result != CG_MAP_OK) goto fail;
    result = cg_skill_load(paths->skills, catalog->jobs->count, &catalog->skills);
    if (result != CG_MAP_OK) goto fail;
    result = cg_skill_exp_load(paths->experience, level_count, &catalog->experience);
    if (result != CG_MAP_OK) goto fail;
    result = cg_job_ancestry_load(paths->ancestry, &catalog->ancestry);
    if (result != CG_MAP_OK) goto fail;
    result = cg_skill_load_job_values(paths->job_values, catalog->skills);
    if (result != CG_MAP_OK) goto fail;
    result = cg_tech_load(paths->techs, catalog->skills, &catalog->techs);
    if (result != CG_MAP_OK) goto fail;
    result = cg_skill_group_load(paths->groups, catalog->skills, &catalog->groups);
    if (result != CG_MAP_OK) goto fail;
    result = cg_passive_skill_load(paths->passive, paths->passive_encoding, &catalog->passive);
    if (result != CG_MAP_OK) goto fail;
    *out = catalog;
    return CG_MAP_OK;

fail:
    cg_skill_catalog_free(catalog);
    return result;
}

void cg_skill_catalog_free(cg_skill_catalog *catalog)
{
    if (catalog == NULL) return;
    cg_passive_skill_free(catalog->passive);
    cg_skill_group_free(catalog->groups);
    cg_tech_free(catalog->techs);
    cg_job_ancestry_free(catalog->ancestry);
    cg_skill_exp_free(catalog->experience);
    cg_skill_free(catalog->skills);
    cg_job_free(catalog->jobs);
    free(catalog);
}
