#include "npc_pilot.h"
#include "utf8.h"

#include <stdlib.h>
#include <string.h>

static void read_field(const char *argument, int index, int32_t *out)
{
    const char *end;
    const char *comma;
    char token[128];
    size_t length;
    size_t copied = 0;
    long long value;

    for (int i = 0; i < index; ++i) {
        argument = strchr(argument, '|');
        if (argument == NULL) return;
        ++argument;
    }
    end = strchr(argument, '|');
    length = end == NULL ? strlen(argument) : (size_t)(end - argument);
    if (length > 4095) length = 4095;
    comma = memchr(argument, ',', length);
    if (comma != NULL) length = (size_t)(comma - argument);
    while (copied < length && copied < sizeof(token) - 1) {
        size_t width = cg_utf8_width(argument[copied]);

        if (width == 0 || width > length - copied || width > sizeof(token) - 1 - copied) break;
        copied += width;
    }
    memcpy(token, argument, copied);
    token[copied] = '\0';
    value = strtoll(token, NULL, 10);
    *out = value > INT32_MAX ? INT32_MAX : value < INT32_MIN ? INT32_MIN : (int32_t)value;
}

int cg_npc_pilot_parse(const char *argument, cg_npc_pilot_config *out)
{
    cg_npc_pilot_config pending = {0, 0, 0, -1, -1};

    if (argument == NULL || out == NULL) return 0;
    read_field(argument, 1, &pending.reward_message);
    read_field(argument, 2, &pending.complete_message);
    read_field(argument, 0, &pending.request_message);
    read_field(argument, 3, &pending.exchange_item);
    read_field(argument, 4, &pending.reward_item);
    *out = pending;
    return 1;
}
