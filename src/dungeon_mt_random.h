#ifndef CG_DUNGEON_MT_RANDOM_H
#define CG_DUNGEON_MT_RANDOM_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t state[624];
    size_t index;
} cg_dungeon_mt_random;

void cg_dungeon_mt_seed(cg_dungeon_mt_random *random, uint32_t seed);
int cg_dungeon_mt_next(cg_dungeon_mt_random *random, uint32_t *value);
int cg_dungeon_mt_range(cg_dungeon_mt_random *random, int maximum, int *value);
int cg_dungeon_mt_range_between(cg_dungeon_mt_random *random, int minimum, int maximum,
                                int *value);
int cg_dungeon_mt_shuffle(cg_dungeon_mt_random *random, int *values,
                          size_t count, size_t iterations);

#endif
