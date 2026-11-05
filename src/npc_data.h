#ifndef CG_NPC_DATA_H
#define CG_NPC_DATA_H

#include "encounter_file.h"
#include "map_warp.h"

typedef struct {
    int type;
    unsigned char name[64];
    int fields[22];
    unsigned char *argument;
    uint32_t created_count;
    uint32_t creation_time[2];
} cg_npc_record;

typedef struct {
    /* Native work area 0x864..0x898; destinations occupy 0..3 and 10..13. */
    int32_t fields[14];
} cg_npc_warp_config;

typedef struct {
    cg_npc_record *entries;
    size_t count;
    size_t capacity;
    size_t base_count;
} cg_npc_table;

const char *cg_npc_type_name(int type);
int cg_npc_fixed_runtime_kind(const cg_npc_record *definition);
cg_map_result cg_npc_load(const char *path, const char *stored_path, size_t reserve_count,
                            cg_encounter_dungeon_lookup lookup, void *context,
                            cg_npc_table **out);
cg_map_result cg_npc_save_dungeons(const char *path, const cg_npc_table *table);
/* Copies the argument; existing definition addresses remain stable. */
cg_map_result cg_npc_register_dungeon(cg_npc_table *table, const cg_npc_record *record, size_t *index);
cg_map_result cg_npc_clone_dungeon(cg_npc_table *table, int template_number, int number, int sequence,
                                    const cg_map_file *map, int x, int y, int direction, size_t *index);
cg_map_result cg_npc_register_dungeon_warp(cg_npc_table *table, const cg_map_warp *warp,
                                            int number, size_t *index);
/* Remove all entities referencing the definition before releasing its slot. */
int cg_npc_release_dungeon(cg_npc_table *table, size_t index);
void cg_npc_free(cg_npc_table *table);

#endif
