#ifndef CG_LOGIN_POINTS_H
#define CG_LOGIN_POINTS_H

#include "map_file.h"

typedef struct {
    int map_group;
    int floor;
    int x;
    int y;
} cg_login_point;

typedef struct {
    int id;
    cg_login_point *points;
    size_t count;
} cg_login_point_group;

typedef struct {
    cg_login_point_group *entries;
    size_t count;
} cg_login_point_table;

typedef int (*cg_login_point_random)(void *context, int minimum, int maximum);

cg_map_result cg_login_points_load(const char *path, const char *encoding,
                                    cg_login_point_table **out);
const cg_login_point_group *cg_login_points_find(const cg_login_point_table *table, int id);
int cg_login_points_select(const cg_login_point_table *table, int use_saved_point,
                            int group_id, int initial_first_only,
                            cg_login_point_random random, void *context,
                            cg_login_point *point);
void cg_login_points_free(cg_login_point_table *table);

#endif
