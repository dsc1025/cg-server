#ifndef CG_NPC_DATA_H
#define CG_NPC_DATA_H

#include "encounter_file.h"

typedef struct {
    int type;
    unsigned char name[64];
    int fields[22];
    unsigned char *argument;
} cg_npc_record;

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
void cg_npc_free(cg_npc_table *table);

#endif
