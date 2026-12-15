#include "npc_boss_box.h"
#include "utf8.h"

#include <stdlib.h>
#include <string.h>

static void copy_token(char *out, size_t capacity, const char *text, size_t length)
{
    size_t copied = 0;

    while (copied < length && copied < capacity - 1) {
        size_t width = cg_utf8_width(text[copied]);

        if (width == 0 || width > length - copied || width > capacity - 1 - copied) break;
        copied += width;
    }
    memcpy(out, text, copied);
    out[copied] = '\0';
}

static int read_field(const char *argument, int index, int32_t *out, int count)
{
    char field[4096];
    const char *end;
    const char *value;

    for (int i = 0; i < index; ++i) {
        argument = strchr(argument, '|');
        if (argument == NULL) return 0;
        ++argument;
    }
    end = strchr(argument, '|');
    copy_token(field, sizeof(field), argument, end == NULL ? strlen(argument) : (size_t)(end - argument));
    value = field;
    for (int i = 0; i < count; ++i) {
        const char *comma = strchr(value, ',');
        char token[128];
        long long number;

        copy_token(token, sizeof(token), value, comma == NULL ? strlen(value) : (size_t)(comma - value));
        number = strtoll(token, NULL, 10);
        out[i] = number > INT32_MAX ? INT32_MAX : number < INT32_MIN ? INT32_MIN : (int32_t)number;
        if (comma == NULL) break;
        value = comma + 1;
    }
    return 1;
}

int cg_npc_boss_box_parse(const char *argument, cg_npc_boss_box_config *out)
{
    cg_npc_boss_box_config pending = {0};

    if (argument == NULL || out == NULL) return 0;
    read_field(argument, 1, pending.fields + 2, 4);
    read_field(argument, 0, pending.fields, 4);
    read_field(argument, 2, pending.fields + 1, 1);
    if (pending.fields[0] < 1) pending.fields[0] = 1;
    if (pending.fields[0] > 30) pending.fields[0] = 30;
    *out = pending;
    return 1;
}
