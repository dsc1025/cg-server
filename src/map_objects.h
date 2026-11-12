#ifndef CG_MAP_OBJECTS_H
#define CG_MAP_OBJECTS_H

#include "map_registry.h"

typedef struct {
    int fields[12];
    size_t next;
    int number;
} cg_map_object;

typedef struct cg_map_objects cg_map_objects;

int cg_map_objects_create(const cg_map_registry *maps, size_t capacity, cg_map_objects **out);
void cg_map_objects_free(cg_map_objects *objects);
size_t cg_map_objects_capacity(const cg_map_objects *objects);
size_t cg_map_objects_used(const cg_map_objects *objects);
int cg_map_objects_add(cg_map_objects *objects, const int fields[12]);
int cg_map_objects_remove(cg_map_objects *objects, int number);
/* Preserves the object number and appends it to the destination cell, including same-cell moves. */
int cg_map_objects_move(cg_map_objects *objects, int number, unsigned group, int floor, int x, int y);
int cg_map_objects_set_time(cg_map_objects *objects, int number, int32_t current_time);
int cg_map_objects_set_gold(cg_map_objects *objects, int number, int32_t amount);
const cg_map_object *cg_map_objects_get(const cg_map_objects *objects, int number);
const cg_map_object *cg_map_objects_first(const cg_map_objects *objects,
                                        unsigned group, int floor, int x, int y);
/* Coordinates are the new position; diagonal strips retain their shared corner. */
int cg_map_objects_visit_departed(const cg_map_objects *objects, unsigned group, int floor,
                                    int x, int y, int x_step, int y_step,
                                    int (*visit)(void *context, const cg_map_object *object), void *context);
int cg_map_objects_visit_entered(const cg_map_objects *objects, unsigned group, int floor,
                                    int x, int y, int x_step, int y_step,
                                    int (*visit)(void *context, const cg_map_object *object), void *context);
int cg_map_objects_visit_visible(const cg_map_objects *objects, unsigned group, int floor, int x, int y,
                                    int (*visit)(void *context, const cg_map_object *object), void *context);

#endif
