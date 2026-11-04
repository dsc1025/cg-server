#ifndef CG_RIDE_PET_H
#define CG_RIDE_PET_H

#include "map_file.h"

typedef struct {
    int image_id;
    int speed_start;
    int speed_end;
} cg_ride_pet;

typedef struct {
    cg_ride_pet *entries;
    size_t count;
} cg_ride_pet_table;

cg_map_result cg_ride_pet_load(const char *path, cg_ride_pet_table **out);
const cg_ride_pet *cg_ride_pet_find(const cg_ride_pet_table *table, int image_id);
int cg_ride_pet_speed(const cg_ride_pet_table *table, int image_id, int skill_level);
void cg_ride_pet_free(cg_ride_pet_table *table);

#endif
