#include "character_login_state.h"

#include <errno.h>
#include <iconv.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static void copy_text(char output[32], const unsigned char *value, size_t length)
{
    size_t position = 0;

    if (value == NULL) length = 0;
    while (position < length && value[position] != '\0' && position < 31) {
        size_t width = value[position] >= 0x80 ? 2 : 1;

        if (width > length - position || width > 31 - position) break;
        position += width;
    }
    if (position != 0) memcpy(output, value, position);
    output[position] = '\0';
}

static int convert_own_title(const char *text, const char *to, const char *from, int utf8_input, char **out)
{
    iconv_t converter;
    char *buffer;
    char *input = (char *)text;
    size_t remaining = strlen(text);
    size_t capacity = remaining + 1;
    size_t used = 0;
    int flushing = 0;

    if (capacity == 0) return 0;
    buffer = malloc(capacity);
    if (buffer == NULL) return 0;
    converter = iconv_open(to, from);
    if (converter == (iconv_t)-1) {
        if (errno == ENOMEM) {
            free(buffer);
            return 0;
        }
        buffer[0] = '\0';
        *out = buffer;
        return 1;
    }
    for (;;) {
        char *output = buffer + used;
        size_t available = capacity - used - 1;
        size_t result = iconv(converter, flushing ? NULL : &input,
                                flushing ? NULL : &remaining, &output, &available);

        used = capacity - available - 1;
        if (result != (size_t)-1) {
            if (flushing) break;
            flushing = 1;
        } else if (errno == E2BIG || (errno == EILSEQ && available == 0)) {
            char *grown;

            if (capacity > SIZE_MAX / 2) goto failed;
            grown = realloc(buffer, capacity * 2);
            if (grown == NULL) goto failed;
            buffer = grown;
            capacity *= 2;
        } else if (errno == EILSEQ && !flushing && remaining != 0) {
            size_t skip = 1;

            if (utf8_input) {
                unsigned char first = (unsigned char)*input;

                if (first >= 0xc2 && first <= 0xdf) skip = 2;
                else if (first >= 0xe0 && first <= 0xef) skip = 3;
                else if (first >= 0xf0 && first <= 0xf4) skip = 4;
            }
            if (skip > remaining) {
                used = 0;
                break;
            }
            input += skip;
            remaining -= skip;
            buffer[used++] = '*';
        } else {
            if (errno == ENOMEM) goto failed;
            used = 0;
            break;
        }
    }
    iconv_close(converter);
    buffer[used] = '\0';
    *out = buffer;
    return 1;

failed:
    iconv_close(converter);
    free(buffer);
    return 0;
}

int cg_character_login_set_own_title(cg_character_login_state *state, const char *text, const char *encoding)
{
    char *utf8;
    char *converted;

    if (state == NULL || state->integers[0] != 1 || text == NULL || (state->data_flags & 1u) != 0) return 0;
    if (encoding == NULL || encoding[0] == '\0') {
        encoding = getenv("GMSVLC");
        if (encoding == NULL || encoding[0] == '\0') encoding = "GBK";
    }
    if (!convert_own_title(text, "UTF-8", encoding, 0, &utf8)) return 0;
    if (!convert_own_title(utf8, encoding, "UTF-8", 1, &converted)) {
        free(utf8);
        return 0;
    }
    free(utf8);
    copy_text(state->own_title, (const unsigned char *)converted, strlen(converted));
    free(converted);
    return 1;
}

int cg_character_login_state_read(const cg_character_snapshot *snapshot,
                                    cg_character_login_state *state)
{
    cg_character_login_state pending = {0};
    size_t i;

    if (snapshot == NULL || snapshot->count != 431 || snapshot->values == NULL ||
        snapshot->lengths == NULL || state == NULL) return 0;
    for (i = 0; i < 263; ++i) {
        if (snapshot->values[i] != NULL) pending.integers[i] = atoi((const char *)snapshot->values[i]);
    }
    copy_text(pending.name, snapshot->values[263], snapshot->lengths[263]);
    copy_text(pending.own_title, snapshot->values[264], snapshot->lengths[264]);
    copy_text(pending.cdkey, snapshot->values[265], snapshot->lengths[265]);
    if (snapshot->values[266] != NULL) pending.data_flags = (uint32_t)atoi((const char *)snapshot->values[266]);
    if (snapshot->values[320] != NULL) pending.guild_id = atoi((const char *)snapshot->values[320]);
    if (snapshot->values[321] != NULL) pending.guild_title_id = atoi((const char *)snapshot->values[321]);
    if (snapshot->values[322] != NULL) pending.guild_sequence = atoi((const char *)snapshot->values[322]);
    for (i = 0; i < 3; ++i) {
        if (snapshot->values[323 + i] != NULL) pending.guild_closeness[i] = atoi((const char *)snapshot->values[323 + i]);
    }
    if (snapshot->values[326] != NULL) pending.guild_sort = atoi((const char *)snapshot->values[326]);
    for (i = 0; i < 16; ++i) {
        if (snapshot->values[327 + i] != NULL) {
            pending.global_flags[i] = (uint32_t)strtoul((const char *)snapshot->values[327 + i], NULL, 10);
        }
    }
    for (i = 0; i < 8; ++i) {
        if (snapshot->values[423 + i] != NULL) {
            pending.temporary_global_flags[i] = (uint32_t)strtoul((const char *)snapshot->values[423 + i], NULL, 10);
        }
    }
    *state = pending;
    return 1;
}

void cg_character_login_clear_guild(cg_character_login_state *state)
{
    if (state == NULL) return;
    state->guild_id = -1;
    state->guild_title_id = -1;
    state->guild_sequence = -1;
    memset(state->guild_closeness, 0, sizeof(state->guild_closeness));
    state->guild_sort = 0;
}

void cg_character_login_restore_appearance(cg_character_login_state *state)
{
    int32_t image;

    if (state == NULL) return;
    image = state->integers[262];
    if (image < 1) {
        image = state->integers[2];
        state->integers[262] = image;
    } else {
        state->integers[2] = image;
    }
    if (state->integers[82] == 0 && image >= 105000 && image < 105500) image -= 5000;
    else if (state->integers[82] == 1 && image >= 100000 && image < 100500) image += 5000;
    state->integers[2] = image;
    state->integers[262] = image;
}

void cg_character_login_restore_position(cg_character_login_state *state, int blocked)
{
    if (state == NULL) return;
    if (blocked > 0) {
        state->integers[3] = 0;
        state->integers[4] = 900;
        state->integers[5] = 1;
        state->integers[6] = 1;
    }
    if (state->integers[9] < 1) state->integers[9] = 1;
    if (state->integers[5] < 0 || state->integers[6] < 0) {
        state->integers[5] = 1;
        state->integers[6] = 1;
    }
}

int cg_character_login_entry_flags(cg_character_login_state *state, int32_t *out)
{
    uint32_t flags;

    if (state == NULL || out == NULL || state->integers[0] != 1) return 0;
    state->data_flags &= ~((1u << 1) | (1u << 4) | (1u << 6) | (1u << 7));
    flags = state->data_flags;
    *out = (int32_t)(((flags >> 3) & 1u) | ((flags >> 2) & 8u) | ((flags >> 4) & 0x40u));
    return 1;
}

int cg_character_login_set_client_flags(cg_character_login_state *state, uint32_t flags)
{
    uint32_t mapped;

    if (state == NULL || state->integers[0] != 1) return 0;
    mapped = ((flags & 1u) << 3) | ((flags & 0x3cu) << 2) | ((flags & 0x40u) << 4);
    state->data_flags = (state->data_flags & ~UINT32_C(0x4f8)) | mapped;
    return 1;
}

int cg_character_login_choose_point(cg_character_login_state *state,
                                    const cg_login_point_table *points,
                                    cg_login_point_random random, void *context)
{
    cg_login_point point;
    int use_saved;

    if (state == NULL || state->integers[0] != 1) return 0;
    use_saved = (state->integers[83] & 1) != 0;
    if (!cg_login_points_select(points, use_saved, state->integers[255],
                                state->integers[67] >= 1, random, context, &point)) return 0;
    state->integers[3] = point.map_group;
    state->integers[4] = point.floor;
    state->integers[5] = point.x;
    state->integers[6] = point.y;
    return 1;
}

static int saved_position_valid(cg_character_login_state *state,
                                const cg_character_login_position_context *context, int *result)
{
    const cg_map_file *map;
    unsigned penalty;

    *result = 0;
    if ((state->data_flags & (1u << 9)) == 0 ||
        context->save_timeout + (uint32_t)state->integers[252] < context->current_time) return 0;
    if (state->integers[261] != context->server_number) {
        *result = 2;
        return 0;
    }
    *result = 4;
    if (state->integers[3] == 3) return 0;
    map = cg_map_registry_find(context->maps, (unsigned)state->integers[3], state->integers[4]);
    if (state->integers[3] == 1) {
        if (state->integers[260] < 1) {
            *result = 0;
            return 0;
        }
        if (map == NULL || cg_dungeon_config_find(context->dungeons, map->dungeon_config_id) == NULL ||
            state->integers[260] != map->sequence) {
            *result = 3;
            return 0;
        }
    }
    if (!cg_map_cell_walkable(map, context->tiles, state->integers[5], state->integers[6], -1)) return 0;
    penalty = (state->data_flags >> 16) & 255;
    if (penalty != 0) {
        int value;

        if (context->random == NULL) return -1;
        value = context->random(context->random_context, 5, 8);
        if (value < 5 || value > 8) return -1;
        if ((unsigned)value <= penalty) return 0;
    }
    state->data_flags &= ~(1u << 9);
    *result = 1;
    return 1;
}

int cg_character_login_resolve_position(cg_character_login_state *state,
                                        const cg_character_login_position_context *context,
                                        int blocked)
{
    int result;

    return cg_character_login_resolve_position_result(state, context, blocked, &result);
}

int cg_character_login_resolve_position_result(cg_character_login_state *state,
                                        const cg_character_login_position_context *context,
                                        int blocked, int *result)
{
    cg_character_login_state pending;
    int valid;
    int resolved;

    if (state == NULL || context == NULL || context->maps == NULL || result == NULL) return 0;
    pending = *state;
    valid = saved_position_valid(&pending, context, &resolved);
    if (valid < 0) return 0;
    if (!valid) {
        pending.data_flags &= ~(1u << 9);
        if (!cg_character_login_choose_point(&pending, context->points,
                                                context->random, context->random_context)) return 0;
        pending.data_flags &= 0xffff;
    }
    cg_character_login_restore_position(&pending, blocked);
    pending.data_flags &= ~1u;
    *state = pending;
    *result = resolved;
    return 1;
}

int cg_character_logout_position(cg_character_login_state *state,
                                    const cg_character_login_position_context *context,
                                    uint32_t login_time, uint32_t retry_window)
{
    int sequence = 0;

    if (state == NULL || context == NULL) return 0;
    if ((state->data_flags & (1u << 9)) == 0) return 1;
    if (state->integers[3] == 1) {
        const cg_map_file *map = cg_map_registry_find(context->maps, 1, state->integers[4]);

        sequence = map != NULL && cg_dungeon_config_find(context->dungeons, map->dungeon_config_id) != NULL ?
                        map->sequence : -1;
    }
    state->integers[261] = context->server_number;
    state->integers[260] = sequence;
    if (context->current_time - login_time < retry_window) {
        uint32_t count = ((state->data_flags >> 16) & 255u) + 1;

        state->data_flags = (state->data_flags & 0xffffu) | (count << 16);
    } else {
        state->data_flags &= 0xffffu;
    }
    return 1;
}

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

int cg_character_login_update_luck(cg_character_login_state *state, uint32_t current_time,
                                    uint32_t (*random)(void *context), void *context)
{
    uint32_t previous;
    uint32_t current;
    uint64_t product;
    uint32_t value;

    if (state == NULL) return 0;
    previous = (uint32_t)state->integers[37] + UINT32_C(0xc517fa19);
    current = current_time + UINT32_C(0xc517fa19);
    if ((previous % 0x278d00u) % 0x34bc0u / 0x1c20u ==
            (current % 0x278d00u) % 0x34bc0u / 0x1c20u &&
        previous / 0x278d00u == current / 0x278d00u) return 1;
    if (random == NULL) return 0;
    do {
        product = (uint64_t)random(context) * 100u;
    } while ((uint32_t)product < 96u);
    value = (uint32_t)(product >> 32);
    state->integers[16] = value >= 60 ? 1 : value >= 30 ? 2 : value >= 10 ? 3 : value >= 3 ? 4 : 5;
    state->integers[37] = signed_value(current_time);
    return 1;
}

void cg_character_login_initialize_fame(cg_character_login_state *state, uint32_t current_time)
{
    if (state == NULL || ((uint32_t)state->integers[77] & 1u) != 0) return;
    state->integers[77] = signed_value((uint32_t)state->integers[77] | 1u);
    if (state->integers[79] != 0) state->integers[78] = 800;
    state->integers[79] = signed_value(current_time);
}

void cg_character_login_update_fame(cg_character_login_state *state, uint32_t current_time)
{
    uint32_t deadline;
    uint32_t periods;

    if (state == NULL) return;
    deadline = (uint32_t)state->integers[80];
    if (deadline == 0) {
        state->integers[80] = signed_value(current_time + 7200u);
    } else if (signed_value(deadline) < signed_value(current_time)) {
        periods = (current_time - deadline) / 7200u;
        if (state->integers[61] > 99999) {
            state->integers[61] = signed_value((uint32_t)state->integers[61] - periods * 2u);
        }
        state->integers[80] = signed_value(deadline + 7200u + periods * 7200u);
    }
}

int cg_character_login_daily(cg_character_login_state *state, uint32_t current_time,
                                int seconds_since_midnight,
                                const cg_character_login_daily_context *context, int *days)
{
    int32_t boundary;
    int32_t elapsed;
    int32_t remaining;
    int32_t limit;
    int count = 0;

    if (state == NULL || state->integers[0] != 1 || context == NULL || days == NULL ||
        seconds_since_midnight < 0 || seconds_since_midnight >= 86400) return 0;
    if (state->integers[256] < 1) state->integers[256] = signed_value(current_time - 86401u);
    boundary = signed_value(current_time - (uint32_t)seconds_since_midnight + 21600u);
    if (signed_value(current_time) < boundary) {
        boundary = signed_value(current_time - (uint32_t)seconds_since_midnight - 64800u);
    }
    elapsed = signed_value((uint32_t)boundary - (uint32_t)state->integers[256]);
    remaining = state->integers[257];
    if (elapsed > 0) {
        count = elapsed / 86400 + 1;
        remaining = signed_value((uint32_t)remaining + (uint32_t)context->daily_fever_hours *
                                    (uint32_t)count * 3600u);
        state->integers[256] = signed_value(current_time);
        state->integers[257] = remaining;
        limit = signed_value((uint32_t)context->maximum_fame_days *
                                (uint32_t)context->daily_fame_value);
        if (state->integers[78] < limit) {
            int32_t points = signed_value((uint32_t)state->integers[78] +
                                (uint32_t)context->daily_fame_value * (uint32_t)count);

            state->integers[78] = points > limit ? limit : points;
        }
        state->integers[77] = signed_value((uint32_t)state->integers[77] & ~UINT32_C(4));
    }
    limit = signed_value((uint32_t)context->maximum_fever_hours * 3600u);
    if (remaining > limit) state->integers[257] = limit;
    *days = count;
    return 1;
}

int cg_character_bank_gold(cg_character_login_state *state, int deposit, int32_t amount,
                            int32_t carried_limit, int32_t bank_limit)
{
    size_t source;
    size_t destination;
    int32_t limit;

    if (state == NULL || state->integers[0] != 1 || (deposit != 0 && deposit != 1)) return -1;
    source = deposit ? 54 : 56;
    destination = deposit ? 56 : 54;
    limit = signed_value((uint32_t)(deposit ? bank_limit : carried_limit) * 10000u);
    if (amount < 1 || state->integers[source] < amount ||
        (int64_t)state->integers[destination] + amount > limit) return 0;
    state->integers[source] = signed_value((uint32_t)state->integers[source] - (uint32_t)amount);
    state->integers[destination] = signed_value((uint32_t)state->integers[destination] + (uint32_t)amount);
    return 1;
}

int cg_character_login_fever(cg_character_login_state *state, uint32_t current_time,
                                int32_t maximum_hours, int resume, int32_t *deadline, int *active)
{
    int32_t limit = signed_value((uint32_t)maximum_hours * 3600u);
    int pass;

    if (state == NULL || state->integers[0] != 1 || deadline == NULL || active == NULL) return 0;
    *active = 0;
    for (pass = 0; pass < 2; ++pass) {
        if (signed_value(current_time) < *deadline) {
            state->integers[257] = signed_value((uint32_t)*deadline - current_time);
            *active = 1;
            return 1;
        }
        if (*deadline != 0) {
            int32_t remaining = signed_value((uint32_t)*deadline - current_time);

            *deadline = 0;
            if (remaining > limit) remaining = limit;
            state->integers[257] = remaining < 0 ? 0 : remaining;
            state->data_flags &= ~(1u << 8);
        }
        if (!resume || pass != 0 || state->integers[257] <= 0) break;
        state->data_flags |= 1u << 8;
        if (state->integers[257] > limit) state->integers[257] = limit;
        *deadline = signed_value(current_time + (uint32_t)state->integers[257]);
    }
    return 1;
}

int cg_character_logout_timers(cg_character_login_state *state, uint32_t current_time,
                                int32_t eat_deadline, int32_t *fever_deadline,
                                int32_t fever_hours)
{
    int32_t remaining = 0;

    if (state == NULL || fever_deadline == NULL) return 0;
    cg_character_login_update_fame(state, current_time);
    if (eat_deadline > 0) {
        remaining = signed_value((uint32_t)eat_deadline - current_time);
        if (remaining < 0) remaining = 0;
    }
    state->integers[46] = remaining;
    if (*fever_deadline != 0) {
        int32_t limit = signed_value((uint32_t)fever_hours * 3600u);

        remaining = signed_value((uint32_t)*fever_deadline - current_time);
        *fever_deadline = 0;
        if (remaining > limit) remaining = limit;
        if (remaining < 0) remaining = 0;
        state->integers[257] = remaining;
    }
    return 1;
}

int cg_character_login_state_write(const cg_character_login_state *state,
                                    const cg_character_snapshot *retained,
                                    uint32_t current_time, cg_character_snapshot **out)
{
    cg_character_snapshot *pending;
    const char *texts[3];
    size_t text_lengths[3];
    size_t i;

    if (state == NULL || retained == NULL || out == NULL || retained->count != 431 ||
        retained->values == NULL || retained->lengths == NULL) return 0;
    texts[0] = state->name;
    texts[1] = state->own_title;
    texts[2] = state->cdkey;
    for (i = 0; i < 3; ++i) {
        const char *end = memchr(texts[i], '\0', 32);

        if (end == NULL) return 0;
        text_lengths[i] = (size_t)(end - texts[i]);
    }
    pending = calloc(1, sizeof(*pending));
    if (pending == NULL) return 0;
    pending->values = calloc(431, sizeof(*pending->values));
    pending->lengths = calloc(431, sizeof(*pending->lengths));
    if (pending->values == NULL || pending->lengths == NULL) goto failed;
    pending->count = 431;
    for (i = 0; i < 431; ++i) {
        const unsigned char *value;
        size_t length;
        char number[16];

        if (i < 263 || i == 266 ||
            (i >= 423 && state->temporary_global_flags[i - 423] !=
                (retained->values[i] == NULL ? 0u : (uint32_t)strtoul((const char *)retained->values[i], NULL, 10))) ||
            (i >= 327 && i < 343 && state->global_flags[i - 327] !=
                (retained->values[i] == NULL ? 0u : (uint32_t)strtoul((const char *)retained->values[i], NULL, 10))) ||
            (i == 320 && state->guild_id != (retained->values[320] == NULL ? 0 : atoi((const char *)retained->values[320]))) ||
            (i == 321 && state->guild_title_id != (retained->values[321] == NULL ? 0 : atoi((const char *)retained->values[321]))) ||
            (i == 322 && state->guild_sequence != (retained->values[322] == NULL ? 0 : atoi((const char *)retained->values[322]))) ||
            (i >= 323 && i <= 325 && state->guild_closeness[i - 323] !=
                (retained->values[i] == NULL ? 0 : atoi((const char *)retained->values[i]))) ||
            (i == 326 && state->guild_sort !=
                (retained->values[326] == NULL ? 0 : atoi((const char *)retained->values[326])))) {
            int32_t integer = i == 320 ? state->guild_id : i == 321 ? state->guild_title_id : i == 322 ? state->guild_sequence :
                                i >= 323 && i <= 325 ? state->guild_closeness[i - 323] :
                                i == 326 ? state->guild_sort : i == 266 ? signed_value(state->data_flags) :
                                i >= 327 && i < 343 ? signed_value(state->global_flags[i - 327]) :
                                i >= 423 ? signed_value(state->temporary_global_flags[i - 423]) :
                                i == 252 ? signed_value(current_time) : state->integers[i];
            int size = snprintf(number, sizeof(number), "%d", (int)integer);

            if (size < 0 || (size_t)size >= sizeof(number)) goto failed;
            value = (const unsigned char *)number;
            length = (size_t)size;
        } else if (i < 266) {
            value = (const unsigned char *)texts[i - 263];
            length = text_lengths[i - 263];
        } else {
            value = retained->values[i];
            length = retained->lengths[i];
        }
        if (value == NULL) continue;
        if (length == SIZE_MAX) goto failed;
        pending->values[i] = malloc(length + 1);
        if (pending->values[i] == NULL) goto failed;
        memcpy(pending->values[i], value, length);
        pending->values[i][length] = '\0';
        pending->lengths[i] = length;
    }
    *out = pending;
    return 1;

failed:
    cg_character_snapshot_free(pending);
    return 0;
}

int cg_character_login_effective_attributes(cg_character_login_state *state,
                                            const cg_character_login_state *source,
                                            int32_t level_limit, int32_t attributes[5])
{
    static const int factors[6] = {10, 9, 8, 6, 4, 3};
    int factor = 10;
    int32_t numerator = 1;
    int32_t denominator = 10;
    int32_t pending[5];
    int clear_penalty = 0;
    size_t i;

    if (state == NULL || source == NULL || attributes == NULL) return 0;
    if (state->integers[0] == 1) {
        int32_t penalty = state->integers[254];

        if (state->integers[8] < 10) clear_penalty = 1;
        else {
            if (penalty < 0 || penalty >= 6) return 0;
            factor = factors[penalty];
        }
        if (level_limit < source->integers[8]) {
            numerator = signed_value((uint32_t)level_limit * 4u + 26u);
            denominator = signed_value(((uint32_t)source->integers[8] * 4u + 26u) * 10u);
        }
    }
    if (denominator == 0) return 0;
    for (i = 0; i < 5; ++i) {
        int32_t value = signed_value((uint32_t)source->integers[11 + i] *
                                        (uint32_t)factor * (uint32_t)numerator);

        if (value == INT32_MIN && denominator == -1) return 0;
        pending[i] = value / denominator;
    }
    if (clear_penalty) state->integers[254] = 0;
    memcpy(attributes, pending, sizeof(pending));
    return 1;
}

int cg_character_position_in_front(const cg_character_login_state *source,
                                    const cg_character_login_state *target, int distance)
{
    static const int offsets[8][2] = {
        {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}
    };
    uint32_t x;
    uint32_t y;
    unsigned direction;
    int64_t step;

    if (source == NULL || target == NULL || distance <= 0 ||
        source->integers[3] != target->integers[3] || source->integers[4] != target->integers[4] ||
        (source->integers[5] == target->integers[5] && source->integers[6] == target->integers[6])) return 0;
    x = (uint32_t)source->integers[5];
    y = (uint32_t)source->integers[6];
    direction = (uint32_t)source->integers[7] & 7u;
    for (step = 0; step < distance; ++step) {
        x += (uint32_t)offsets[direction][0];
        y += (uint32_t)offsets[direction][1];
        if (x == (uint32_t)target->integers[5] && y == (uint32_t)target->integers[6]) return 1;
    }
    return 0;
}

int cg_character_login_calculate_base(cg_character_login_state *state,
                                        const cg_character_login_state *source,
                                        int32_t own_limit, int32_t source_limit,
                                        const cg_character_stat_tables *tables,
                                        int32_t attributes[5], int32_t values[7])
{
    cg_character_login_state pending;
    int32_t own[5];
    int32_t effective[5];
    int32_t calculated[7];

    if (state == NULL || source == NULL || attributes == NULL || values == NULL) return 0;
    pending = *state;
    if (!cg_character_login_effective_attributes(&pending, &pending, own_limit, own) ||
        !cg_character_login_effective_attributes(&pending, source, source_limit, effective) ||
        !cg_character_base_stats(own, effective,
            cg_character_stat_tables_select(tables, pending.integers[0]), calculated)) return 0;
    *state = pending;
    memcpy(attributes, effective, sizeof(effective));
    memcpy(values, calculated, sizeof(calculated));
    return 1;
}

int cg_character_login_learn_recipe(cg_character_login_state *state, int recipe_id)
{
    unsigned id = (unsigned)recipe_id;
    uint32_t value;

    if (state == NULL || id >= 2048u) return 0;
    value = (uint32_t)state->integers[147 + (id >> 5)] | (UINT32_C(1) << (id & 31u));
    state->integers[147 + (id >> 5)] = signed_value(value);
    return 1;
}

int cg_character_login_has_recipe(const cg_character_login_state *state, int recipe_id)
{
    unsigned id = (unsigned)recipe_id;

    if (state == NULL || id >= 2048u) return 0;
    return ((uint32_t)state->integers[147 + (id >> 5)] >> (id & 31u) & 1u) != 0;
}

int cg_character_login_consume_fever(cg_character_login_state *state, uint32_t current_time,
                                        int32_t maximum_hours, int32_t amount,
                                        int32_t *deadline, int *active)
{
    int32_t remaining;

    if (state == NULL || state->integers[0] != 1 || deadline == NULL || active == NULL || amount < 0) return 0;
    if (!cg_character_login_fever(state, current_time, maximum_hours, 0, deadline, active)) return 0;
    remaining = signed_value((uint32_t)state->integers[257] - (uint32_t)amount);
    state->integers[257] = remaining;
    if (remaining < 1) {
        state->integers[257] = 0;
        *deadline = 0;
        state->data_flags &= ~(1u << 8);
        *active = 0;
    } else if (*deadline != 0) {
        *deadline = signed_value(current_time + (uint32_t)remaining);
        *active = 1;
    }
    return 1;
}

int cg_character_login_stop_fever(cg_character_login_state *state, uint32_t current_time,
                                    int32_t maximum_hours, int32_t *deadline, int *changed)
{
    int32_t remaining;
    int32_t limit;

    if (state == NULL || state->integers[0] != 1 || deadline == NULL || changed == NULL) return 0;
    *changed = *deadline != 0;
    if (!*changed) return 1;
    remaining = signed_value((uint32_t)*deadline - current_time);
    limit = signed_value((uint32_t)maximum_hours * 3600u);
    if (remaining > limit) remaining = limit;
    if (remaining < 0) remaining = 0;
    *deadline = 0;
    state->integers[257] = remaining;
    state->data_flags &= ~(1u << 8);
    return 1;
}
