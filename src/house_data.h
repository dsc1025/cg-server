#ifndef CG_HOUSE_DATA_H
#define CG_HOUSE_DATA_H

#include "map_file.h"
#include "map_registry.h"

typedef struct {
    int fields[38];
} cg_house_room;

typedef struct {
    cg_house_room *entries;
    size_t count;
} cg_house_rooms;

cg_map_result cg_house_rooms_load(const char *path, cg_house_rooms **out);
int cg_house_rooms_find_index(const cg_house_rooms *table, int id);
void cg_house_rooms_free(cg_house_rooms *table);
/* Initialize once on an empty house group; the registry owns all published maps. */
/* Errors may follow earlier published maps; created counts those maps. */
cg_map_result cg_house_maps_create(cg_house_rooms *rooms, cg_map_registry *registry,
                                    uint16_t fdnum, size_t requested_capacity,
                                    const unsigned char *name, size_t *capacity,
                                    size_t *created);

#endif

