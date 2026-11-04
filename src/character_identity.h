#ifndef CG_CHARACTER_IDENTITY_H
#define CG_CHARACTER_IDENTITY_H

#include "dungeon_mt_random.h"

typedef struct {
    int initialized;
    int64_t monotonic_origin;
    int64_t epoch_milliseconds;
    int64_t last_milliseconds;
    uint32_t sequence;
    cg_dungeon_mt_random *random;
    /* Native clock IDs: 0 realtime, 1 monotonic; returns nanoseconds. */
    int (*clock)(void *context, int id, int64_t *value);
    void *clock_context;
} cg_character_identity;

/* Caller synchronizes this generator and its borrowed shared random source. */
int cg_character_identity_init(cg_character_identity *identity, cg_dungeon_mt_random *random,
                                int (*clock)(void *context, int id, int64_t *value), void *context);
int cg_character_identity_generate(void *context, char output[64]);

#endif
