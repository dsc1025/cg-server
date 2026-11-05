#ifndef CG_TECH_AREA_H
#define CG_TECH_AREA_H

#include "map_file.h"

typedef struct {
    int active;
    int fields[33];
    unsigned char name[64];
    int minimum_x;
    int minimum_y;
    uint32_t x_span;
    uint32_t y_span;
} cg_tech_area;

typedef struct {
    cg_tech_area *entries;
    size_t count;
} cg_tech_area_table;

typedef struct {
    int indices[16];
    size_t count;
    int preferred_index;
} cg_tech_area_matches;

cg_map_result cg_tech_area_load(const char *path, const char *stored_path,
                                size_t reserve_count, cg_tech_area_table **out);
cg_map_result cg_tech_area_save_dungeons(const char *path, const cg_tech_area_table *table);
/* Runtime access to shared areas requires the associated registry lock. */
int cg_tech_area_find_index(const cg_tech_area_table *table, int id);
void cg_tech_area_query(const cg_tech_area_table *table, int skill_id, int group,
                         int floor, int x, int y, cg_tech_area_matches *matches);
int cg_tech_area_clone_floor(cg_tech_area_table *table, int source_floor,
                              int sequence, int floor);
size_t cg_tech_area_release_floor(cg_tech_area_table *table, int sequence, int floor);
void cg_tech_area_free(cg_tech_area_table *table);

#endif
