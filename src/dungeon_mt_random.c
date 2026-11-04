#include "dungeon_mt_random.h"

#include <limits.h>

static uint32_t next_value(cg_dungeon_mt_random *random)
{
    uint32_t value;
    size_t i;

    if (random->index >= 624) {
        for (i = 0; i < 624; ++i) {
            uint32_t bits = (random->state[i] & 0x80000000u) |
                            (random->state[(i + 1) % 624] & 0x7fffffffu);

            random->state[i] = random->state[(i + 397) % 624] ^ (bits >> 1) ^
                               ((bits & 1u) ? 0x9908b0dfu : 0u);
        }
        random->index = 0;
    }
    value = random->state[random->index++];
    value ^= value >> 11;
    value ^= (value << 7) & 0x9d2c5680u;
    value ^= (value << 15) & 0xefc60000u;
    return value ^ (value >> 18);
}

void cg_dungeon_mt_seed(cg_dungeon_mt_random *random, uint32_t seed)
{
    size_t i;

    if (random == NULL) {
        return;
    }
    random->state[0] = seed;
    for (i = 1; i < 624; ++i) {
        uint32_t previous = random->state[i - 1];

        random->state[i] = 1812433253u * (previous ^ (previous >> 30)) + (uint32_t)i;
    }
    random->index = 624;
}

int cg_dungeon_mt_next(cg_dungeon_mt_random *random, uint32_t *value)
{
    if (random == NULL || value == NULL || random->index > 624) return 0;
    *value = next_value(random);
    return 1;
}

int cg_dungeon_mt_range_between(cg_dungeon_mt_random *random, int minimum, int maximum,
                                int *value)
{
    int lower;
    int upper;
    uint32_t span;
    uint32_t range;
    uint32_t low;
    uint32_t threshold;
    uint64_t product;

    if (random == NULL || value == NULL || random->index > 624) {
        return 0;
    }
    lower = minimum < maximum ? minimum : maximum;
    upper = minimum < maximum ? maximum : minimum;
    if (lower == upper) {
        *value = lower;
        return 1;
    }
    span = (uint32_t)((int64_t)upper - lower);
    if (span == UINT32_MAX) {
        *value = (int)((int64_t)lower + next_value(random));
        return 1;
    }
    range = span + 1u;
    threshold = (0u - range) % range;
    do {
        product = (uint64_t)next_value(random) * range;
        low = (uint32_t)product;
    } while (low < threshold);
    *value = (int)((int64_t)lower + (int64_t)(product >> 32));
    return 1;
}

int cg_dungeon_mt_range(cg_dungeon_mt_random *random, int maximum, int *value)
{
    if (maximum < 0) {
        return 0;
    }
    return cg_dungeon_mt_range_between(random, 0, maximum, value);
}

int cg_dungeon_mt_shuffle(cg_dungeon_mt_random *random, int *values,
                          size_t count, size_t iterations)
{
    size_t i;

    if (random == NULL || values == NULL || count == 0 || count > INT_MAX ||
        random->index > 624) {
        return 0;
    }
    for (i = 0; i < iterations; ++i) {
        int first;
        int second;
        int value;

        cg_dungeon_mt_range(random, (int)count - 1, &first);
        cg_dungeon_mt_range(random, (int)count - 1, &second);
        value = values[first];
        values[first] = values[second];
        values[second] = value;
    }
    return 1;
}
