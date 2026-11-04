#include "enemy_catalog.h"

#include <stdlib.h>

cg_map_result cg_enemy_catalog_load(const cg_enemy_catalog_paths *paths,
                                     cg_enemy_catalog **out)
{
    cg_enemy_catalog *catalog;
    cg_map_result result;

    if (paths == NULL || out == NULL || paths->bases == NULL || paths->styles == NULL ||
        paths->enemies == NULL || paths->groups == NULL ||
        paths->ai == NULL || paths->talks == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    catalog = calloc(1, sizeof(*catalog));
    if (catalog == NULL) return CG_MAP_NO_MEMORY;
    result = cg_enemy_base_load(paths->bases, &catalog->bases);
    if (result != CG_MAP_OK) goto fail;
    result = cg_enemy_base_load_styles(paths->styles, paths->styles_encoding,
                                         catalog->bases);
    if (result != CG_MAP_OK) goto fail;
    result = cg_enemy_load(paths->enemies, catalog->bases, &catalog->enemies);
    if (result != CG_MAP_OK) goto fail;
    result = cg_enemy_group_load_enemies(paths->groups, catalog->enemies,
                                           &catalog->groups);
    if (result != CG_MAP_OK) goto fail;
    result = cg_enemy_ai_load(paths->ai, &catalog->ai);
    if (result != CG_MAP_OK) goto fail;
    result = cg_enemy_talk_load(paths->talks, &catalog->talks);
    if (result != CG_MAP_OK) goto fail;
    *out = catalog;
    return CG_MAP_OK;

fail:
    cg_enemy_catalog_free(catalog);
    return result;
}

cg_map_result cg_enemy_catalog_resolve(const cg_enemy_catalog *catalog, int enemy_index,
                                        cg_enemy_binding *out)
{
    cg_enemy_binding binding;
    int ai_index;

    if (catalog == NULL || out == NULL || catalog->enemies == NULL ||
        catalog->bases == NULL || catalog->ai == NULL || enemy_index < 0 ||
        (size_t)enemy_index >= catalog->enemies->count ||
        catalog->enemies->entries == NULL ||
        (catalog->bases->count != 0 && catalog->bases->entries == NULL) ||
        (catalog->ai->count != 0 && catalog->ai->entries == NULL)) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    binding.enemy = &catalog->enemies->entries[enemy_index];
    if (binding.enemy->base_index < 0 ||
        (size_t)binding.enemy->base_index >= catalog->bases->count) {
        return CG_MAP_INVALID_FORMAT;
    }
    binding.base = &catalog->bases->entries[binding.enemy->base_index];
    ai_index = cg_enemy_ai_find_index(catalog->ai, binding.enemy->fields[6]);
    binding.ai = ai_index < 0 ? NULL : &catalog->ai->entries[ai_index];
    *out = binding;
    return CG_MAP_OK;
}

void cg_enemy_catalog_free(cg_enemy_catalog *catalog)
{
    if (catalog == NULL) return;
    cg_enemy_talk_free(catalog->talks);
    cg_enemy_ai_free(catalog->ai);
    cg_enemy_group_free(catalog->groups);
    cg_enemy_free(catalog->enemies);
    cg_enemy_base_free(catalog->bases);
    free(catalog);
}
