#ifndef CG_EFFECT_FILE_H
#define CG_EFFECT_FILE_H

#include "map_file.h"

#include <time.h>

typedef struct {
    int group;
    int floor;
    uint32_t mask;
    int enabled;
    unsigned char schedule[5][256];
} cg_effect_record;

typedef struct {
    cg_effect_record *entries;
    size_t count;
} cg_effect_table;

cg_map_result cg_effect_load(const char *path, cg_effect_table **out);
int cg_effect_schedule_matches(const cg_effect_record *record,
                                const struct tm *local_time, time_t timestamp);
uint32_t cg_effect_map_mask(const cg_effect_table *table, int group, int floor,
                             const struct tm *local_time, time_t timestamp);
void cg_effect_free(cg_effect_table *table);

#endif
