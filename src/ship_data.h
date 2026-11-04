#ifndef CG_SHIP_DATA_H
#define CG_SHIP_DATA_H

#include "map_file.h"

typedef struct {
    char name[32];
    int fields[34];
} cg_ship;

typedef struct {
    cg_ship *entries;
    size_t count;
} cg_ship_table;

typedef struct {
    int harbor_id;
    int dwell_time;
    int travel_time;
} cg_ship_stop;

typedef struct {
    cg_ship_stop stops[5];
    size_t count;
} cg_ship_route;

typedef struct {
    size_t current_stop;
    int state;
    int current_harbor;
    int64_t deadline;
} cg_ship_runtime;

typedef struct {
    char name[32];
    int fields[7];
} cg_harbor;

typedef struct {
    cg_harbor *entries;
    size_t count;
} cg_harbor_table;

cg_map_result cg_ship_load(const char *path, cg_ship_table **out);
void cg_ship_free(cg_ship_table *table);
const cg_ship *cg_ship_find(const cg_ship_table *table, int id);
void cg_ship_route_init(const cg_ship *ship, cg_ship_route *route);
int cg_ship_runtime_start(const cg_ship *ship, cg_ship_runtime *runtime);
int cg_ship_advance(const cg_ship_route *route, cg_ship_runtime *runtime,
                    int now);
int cg_ship_time_to_harbor(const cg_ship_route *route, size_t current_stop,
                           int state, int current_harbor, int deadline,
                           int now, int harbor_id, int64_t *seconds);

cg_map_result cg_harbor_load(const char *path, cg_harbor_table **out);
void cg_harbor_free(cg_harbor_table *table);
const cg_harbor *cg_harbor_find(const cg_harbor_table *table, int id);

#endif
