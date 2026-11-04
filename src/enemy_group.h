#ifndef CG_ENEMY_GROUP_H
#define CG_ENEMY_GROUP_H

#include "encounter_file.h"
#include "enemy_data.h"

typedef struct {
    char names[2][32];
    int fields[33];
    int enemy_indexes[10];
} cg_enemy_group;

typedef struct {
    cg_enemy_group *entries;
    size_t count;
} cg_enemy_group_table;

typedef int (*cg_enemy_group_lookup)(void *context, int enemy_id);
typedef int (*cg_enemy_group_has_item)(void *context, int item_id);
typedef int (*cg_enemy_group_random)(void *context, int minimum, int maximum);

cg_map_result cg_enemy_group_load(const char *path, cg_enemy_group_lookup lookup,
                                  void *context, cg_enemy_group_table **out);
cg_map_result cg_enemy_group_load_enemies(const char *path, cg_enemy_table *enemies,
                                          cg_enemy_group_table **out);
void cg_enemy_group_free(cg_enemy_group_table *table);
const cg_enemy_group *cg_enemy_group_select(const cg_enemy_group_table *table,
                                             const cg_encounter_record *encounter,
                                             cg_enemy_group_has_item has_item,
                                             void *item_context,
                                             cg_enemy_group_random random,
                                             void *random_context);

#endif
