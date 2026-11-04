#ifndef CG_ENEMY_CATALOG_H
#define CG_ENEMY_CATALOG_H

#include "enemy_ai.h"
#include "enemy_group.h"
#include "enemy_talk.h"

typedef struct {
    const char *bases;
    const char *styles;
    const char *styles_encoding;
    const char *enemies;
    const char *groups;
    const char *ai;
    const char *talks;
} cg_enemy_catalog_paths;

typedef struct {
    cg_enemy_base_table *bases;
    cg_enemy_table *enemies;
    cg_enemy_group_table *groups;
    cg_enemy_ai_table *ai;
    cg_enemy_talk_table *talks;
} cg_enemy_catalog;

typedef struct {
    const cg_enemy *enemy;
    const cg_enemy_base *base;
    const cg_enemy_ai *ai;
} cg_enemy_binding;

cg_map_result cg_enemy_catalog_load(const cg_enemy_catalog_paths *paths,
                                     cg_enemy_catalog **out);
cg_map_result cg_enemy_catalog_resolve(const cg_enemy_catalog *catalog, int enemy_index,
                                        cg_enemy_binding *out);
void cg_enemy_catalog_free(cg_enemy_catalog *catalog);

#endif
