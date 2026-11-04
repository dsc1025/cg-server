#include "dungeon_random.h"

#include <stddef.h>

static uint32_t next_value(cg_dungeon_random *random)
{
    uint32_t quotient = random->state / 44488u;
    uint32_t value = (random->state % 44488u) * 48271u;
    uint32_t adjustment = quotient * 3399u;

    if (value < adjustment) {
        value += 2147483647u;
    }
    random->state = value - adjustment;
    return random->state;
}

static uint32_t random_offset(cg_dungeon_random *random, uint32_t span)
{
    uint32_t value;

    if (span < 2147483645u) {
        uint32_t bucket = 2147483645u / (span + 1u);
        uint32_t limit = (span + 1u) * bucket;

        do {
            value = next_value(random) - 1u;
        } while (value >= limit);
        return value / bucket;
    }
    if (span == 2147483645u) {
        return next_value(random) - 1u;
    }
    do {
        uint32_t high = random_offset(random, (span >> 1) / 1073741823u);
        uint32_t base = high * 2147483646u;

        value = base - 1u + next_value(random);
        if (value >= base && value <= span) {
            return value;
        }
    } while (1);
}

int cg_dungeon_random_seed(cg_dungeon_random *random, uint32_t seed)
{
    if (random == NULL || seed == 0 || seed >= 2147483647u) {
        return 0;
    }
    random->state = seed;
    return 1;
}

int cg_dungeon_random_range(cg_dungeon_random *random, int minimum, int maximum,
                            int *value)
{
    int lower;
    int upper;
    uint32_t span;

    if (random == NULL || value == NULL || random->state == 0 ||
        random->state >= 2147483647u) {
        return 0;
    }
    lower = minimum < maximum ? minimum : maximum;
    upper = minimum < maximum ? maximum : minimum;
    if (lower == upper) {
        *value = lower;
        return 1;
    }
    span = (uint32_t)((int64_t)upper - lower);
    *value = (int)((int64_t)lower + random_offset(random, span));
    return 1;
}
