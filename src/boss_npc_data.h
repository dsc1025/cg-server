#ifndef CG_BOSS_NPC_DATA_H
#define CG_BOSS_NPC_DATA_H

#include "map_file.h"
#include "dungeon_mt_random.h"
#include "item_template.h"

typedef struct {
    int fields[7];
    int flag;
    unsigned char name[64];
} cg_boss_npc_record;

typedef struct {
    cg_boss_npc_record *entries;
    size_t count;
    size_t front_count;
    size_t capacity;
} cg_boss_npc_table;

cg_map_result cg_boss_npc_load(const char *path, cg_boss_npc_table **out);
int cg_boss_npc_find_index(const cg_boss_npc_table *table, int id);
const cg_boss_npc_record *cg_boss_npc_select(const cg_boss_npc_table *table, int id,
                                             cg_dungeon_mt_random *random);
/* The caller selects fallback_item from the native item pool when fields[6] is not positive. */
int cg_boss_npc_argument(const cg_boss_npc_record *record, int fallback_item,
                           char argument[128]);
cg_map_result cg_boss_npc_prepare_argument(const cg_boss_npc_table *table, int id,
                                            const cg_item_template_table *items,
                                            cg_dungeon_mt_random *random,
                                            const cg_boss_npc_record **selected,
                                            int *item_id, char argument[128]);
int cg_boss_npc_extend_argument(const char *template_argument, const int return_position[4],
                                  int template_floor, const int template_position[2],
                                  int return_flag, char argument[512]);
void cg_boss_npc_free(cg_boss_npc_table *table);

#endif
