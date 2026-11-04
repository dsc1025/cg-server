#ifndef CG_REBIRTH_DATA_H
#define CG_REBIRTH_DATA_H

#include "map_file.h"

typedef struct {
    int fields[8];
} cg_rebirth_record;

typedef struct {
    cg_rebirth_record entries[4][30];
    size_t level_count;
} cg_rebirth_table;

typedef struct {
    int fields[20];
} cg_battle_rebirth_record;

typedef struct {
    cg_battle_rebirth_record entries[30];
    size_t level_count;
} cg_battle_rebirth_table;

cg_map_result cg_rebirth_load(const char *path, size_t level_count, cg_rebirth_table **out);
cg_map_result cg_battle_rebirth_load(const char *path, size_t level_count,
                                     cg_battle_rebirth_table **out);
int cg_rebirth_value(const cg_rebirth_table *table, int category, int level, int field,
                        int (*random)(void *context, int minimum, int maximum), void *context, int32_t *out);
void cg_rebirth_free(cg_rebirth_table *table);
void cg_battle_rebirth_free(cg_battle_rebirth_table *table);

#endif

