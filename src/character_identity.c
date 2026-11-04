#include "character_identity.h"
#include "protocol_fields.h"

#include <string.h>

static int64_t signed_value(uint64_t value)
{
    return value <= INT64_MAX ? (int64_t)value : -1 - (int64_t)(UINT64_MAX - value);
}

static size_t encode(uint64_t value, char *output)
{
    static const char digits[] = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
    char reversed[11];
    size_t count = 0;
    size_t written = 0;
    uint64_t magnitude = value;

    if (value > INT64_MAX) {
        output[written++] = '-';
        magnitude = 0u - value;
    }
    do {
        reversed[count++] = digits[magnitude % 62u];
        magnitude /= 62u;
    } while (magnitude != 0);
    while (count != 0) output[written++] = reversed[--count];
    output[written] = '\0';
    return written;
}

static int milliseconds(cg_character_identity *identity, int64_t *out)
{
    int64_t now;
    int64_t elapsed;

    if (!identity->clock(identity->clock_context, 1, &now)) return 0;
    elapsed = signed_value((uint64_t)now - (uint64_t)identity->monotonic_origin) / 1000000;
    *out = signed_value((uint64_t)identity->epoch_milliseconds + (uint64_t)elapsed);
    return 1;
}

int cg_character_identity_init(cg_character_identity *identity, cg_dungeon_mt_random *random,
                                int (*clock)(void *context, int id, int64_t *value), void *context)
{
    cg_character_identity pending = {0};

    if (identity == NULL || random == NULL || random->index > 624 || clock == NULL) return 0;
    pending.random = random;
    pending.clock = clock;
    pending.clock_context = context;
    *identity = pending;
    return 1;
}

int cg_character_identity_generate(void *context, char output[64])
{
    cg_character_identity *identity = context;
    cg_character_identity pending;
    int64_t now;
    uint64_t value;
    uint32_t suffix;
    char text[64];
    size_t length;

    if (identity == NULL || output == NULL || identity->clock == NULL ||
        identity->random == NULL || identity->random->index > 624) return 0;
    pending = *identity;
    if (!pending.initialized) {
        int64_t epoch;

        if (!pending.clock(pending.clock_context, 1, &pending.monotonic_origin) ||
            !pending.clock(pending.clock_context, 0, &epoch)) return 0;
        pending.epoch_milliseconds = epoch / 1000000;
        pending.last_milliseconds = -1;
        pending.sequence = 0;
        pending.initialized = 1;
    }
    if (!milliseconds(&pending, &now)) return 0;
    if (now == pending.last_milliseconds) {
        pending.sequence = (pending.sequence + 1u) & 0xfffu;
        if (pending.sequence == 0) {
            do {
                if (!milliseconds(&pending, &now)) return 0;
            } while (now <= pending.last_milliseconds);
        }
    } else {
        pending.sequence = 0;
    }
    pending.last_milliseconds = now;
    value = (((uint64_t)now - UINT64_C(0x18b323925eb)) << 22) | pending.sequence;
    length = encode(value, text);
    if (!cg_dungeon_mt_next(pending.random, &suffix) ||
        !cg_protocol_integer_encode((int32_t)(suffix & 0xffffu), text + length,
                                    sizeof(text) - length)) return 0;
    memcpy(output, text, strlen(text) + 1);
    *identity = pending;
    return 1;
}
