#ifndef CG_MAKE_TIME_H
#define CG_MAKE_TIME_H

#include "map_file.h"

#include <time.h>

typedef struct {
    int id;
    int months[12];
    int days[31];
    int hours[24];
    int minutes[60];
} cg_make_time;

typedef struct {
    cg_make_time *entries;
    size_t count;
} cg_make_times;

cg_map_result cg_make_times_load(const char *path, cg_make_times **out);
int cg_make_times_find_index(const cg_make_times *table, int id);
int cg_make_time_matches(const cg_make_time *record, const struct tm *local_time);
void cg_make_times_free(cg_make_times *table);

#endif

