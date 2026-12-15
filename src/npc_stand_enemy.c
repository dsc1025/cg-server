#include "npc_stand_enemy.h"
#include "utf8.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

int cg_npc_stand_enemy_dungeon_argument(const char *argument, const int32_t destination[4],
                                          int32_t template_floor, const int32_t template_position[2],
                                          int32_t notification, char *out, size_t capacity)
{
    char padding[19];
    char pending[512];
    const char *field;
    size_t fields = 1;
    size_t missing;
    int length;

    if (argument == NULL || destination == NULL || template_position == NULL || out == NULL) return 0;
    field = argument;
    while (fields < 19 && (field = strchr(field, '|')) != NULL) {
        ++fields;
        ++field;
    }
    missing = 19 - fields;
    memset(padding, '|', missing);
    padding[missing] = '\0';
    length = snprintf(pending, sizeof(pending), "%s%s%d,%d,%d,%d|%d|%d|%d,%d|%d|",
        argument, padding, (int)destination[0], (int)destination[1], (int)destination[2],
        (int)destination[3], 1, (int)template_floor, (int)template_position[0], (int)template_position[1],
        (int)notification);
    if (length < 0 || (size_t)length >= sizeof(pending) || (size_t)length >= capacity) return 0;
    memcpy(out, pending, (size_t)length + 1);
    return 1;
}

static int32_t option_number(const char *text, size_t length)
{
    char token[128];
    size_t copied = 0;
    long long value;

    while (copied < length && copied < sizeof(token) - 1) {
        size_t width = cg_utf8_width(text[copied]);

        if (width == 0 || width > length - copied || width > sizeof(token) - 1 - copied) break;
        copied += width;
    }
    memcpy(token, text, copied);
    token[copied] = '\0';
    value = strtoll(token, NULL, 10);
    if (value > INT32_MAX) return INT32_MAX;
    if (value < INT32_MIN) return INT32_MIN;
    return (int32_t)value;
}

int cg_npc_stand_enemy_parse_options(const char *argument, cg_npc_stand_enemy_options *out)
{
    cg_npc_stand_enemy_options pending = {0};
    int32_t values[7];
    const char *end;
    size_t length;

    if (argument == NULL || out == NULL) return 0;
    for (int i = 0; i < 23; ++i) {
        const char *separator = strchr(argument, '|');

        if (separator == NULL) {
            *out = pending;
            return 1;
        }
        argument = separator + 1;
    }
    end = strchr(argument, '|');
    length = end == NULL ? strlen(argument) : (size_t)(end - argument);
    if (length > 4095) length = 4095;
    end = argument + length;
    for (int i = 0; i < 7; ++i) {
        const char *separator = memchr(argument, ',', (size_t)(end - argument));

        values[i] = option_number(argument, separator == NULL ? (size_t)(end - argument) : (size_t)(separator - argument));
        if (i == 6) break;
        if (separator == NULL) {
            *out = pending;
            return 1;
        }
        argument = separator + 1;
    }
    if (values[1] < 0) values[1] = 0;
    if (values[1] > 255) values[1] = 255;
    if (values[2] < 0) values[2] = 0;
    if (values[2] > 65535) values[2] = 65535;
    pending.word_850 = ((uint32_t)values[0] & 255u) | ((uint32_t)values[1] << 8) | ((uint32_t)values[2] << 16);
    for (int i = 0; i < 4; ++i) {
        int32_t value = values[i + 3];

        if (value < 0) value = 0;
        if (value > 2048) value = 2048;
        pending.words_85c[i] = (uint16_t)value;
    }
    *out = pending;
    return 1;
}
