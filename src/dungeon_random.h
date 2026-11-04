#ifndef CG_DUNGEON_RANDOM_H
#define CG_DUNGEON_RANDOM_H

#include <stdint.h>

typedef struct {
    uint32_t state;
} cg_dungeon_random;

int cg_dungeon_random_seed(cg_dungeon_random *random, uint32_t seed);
int cg_dungeon_random_range(cg_dungeon_random *random, int minimum, int maximum,
                            int *value);

#endif
