#include "ship_data.h"
#include "resource_text.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void copy_field(char *destination, size_t capacity, const char *text, int delimited)
{
    size_t length = strlen(text);
    size_t position = 0;

    if (length < capacity && !delimited) {
        memcpy(destination, text, length + 1);
        return;
    }
    while (position < length && position < capacity - 1) {
        size_t width = (unsigned char)text[position] >= 0x80 ? 2 : 1;

        if (width > length - position || width > capacity - 1 - position) break;
        position += width;
    }
    memcpy(destination, text, position);
    destination[position] = '\0';
}

static int parse_record(char *line, char name[32], int *fields, size_t field_count)
{
    char value[64];
    char *field;
    size_t i;

    line[strcspn(line, "\r\n")] = '\0';
    field = strchr(line, '\t');
    if (field != NULL) {
        *field++ = '\0';
    }
    copy_field(value, sizeof(value), line, field != NULL);
    copy_field(name, 32, value, 0);
    for (i = 0; i < field_count && field != NULL; ++i) {
        char *next = strchr(field, '\t');

        if (next != NULL) {
            *next++ = '\0';
        }
        if (field[0] != '\0') {
            copy_field(value, sizeof(value), field, next != NULL);
            fields[i] = atoi(value);
        }
        field = next;
    }
    return field != NULL;
}

cg_map_result cg_ship_load(const char *path, cg_ship_table **out)
{
    char line[256];
    cg_ship_table *table;
    char converted[sizeof(line)];
    size_t capacity = 0;
    size_t line_number = 0;
    cg_map_result result;
    iconv_t converter;
    size_t max_group = 0;
    size_t i;
    FILE *file;

    if (path == NULL || out == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    file = fopen(path, "rb");
    if (file == NULL) {
        return CG_MAP_IO_ERROR;
    }
    table = calloc(1, sizeof(*table));
    if (table == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    result = cg_resource_text_open(file, &converter);
    if (result != CG_MAP_OK) goto failed;
    while (fgets(line, sizeof(line), file) != NULL) {
        char *row;
        cg_ship entry = {0};
        size_t group;
        int extra;

        ++line_number;
        if (line[0] == '#' || line[0] == '\n') {
            continue;
        }
        if (converter != (iconv_t)-1 &&
            !cg_resource_text_convert(converter, line, converted, sizeof(converted))) {
            fprintf(stderr, "%s:%zu: ship row cannot be converted to CP950\n", path, line_number);
            result = CG_MAP_INVALID_FORMAT;
            goto failed;
        }
        row = converter == (iconv_t)-1 ? line : converted;
        extra = parse_record(row, entry.name, entry.fields, 34);
        if (entry.fields[0] < 0) {
            result = CG_MAP_INVALID_FORMAT;
            goto failed;
        }
        group = (size_t)entry.fields[0] / 1000;
        if (group > max_group) {
            max_group = group;
        }
        if (extra) {
            break;
        }
        if (table->count == capacity) {
            cg_ship *entries;
            size_t new_capacity;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) {
                result = CG_MAP_NO_MEMORY;
                goto failed;
            }
            new_capacity = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(table->entries, new_capacity * sizeof(*entries));
            if (entries == NULL) {
                result = CG_MAP_NO_MEMORY;
                goto failed;
            }
            table->entries = entries;
            capacity = new_capacity;
        }
        table->entries[table->count++] = entry;
    }
    if (ferror(file)) {
        result = CG_MAP_IO_ERROR;
        goto failed;
    }
    if (converter != (iconv_t)-1) iconv_close(converter);
    fclose(file);
    if (table->count == 0 || max_group >= table->count) {
        cg_ship_free(table);
        return CG_MAP_INVALID_FORMAT;
    }
    for (i = 0; i <= max_group; ++i) {
        size_t j;

        for (j = 0; j < table->count; ++j) {
            if ((size_t)table->entries[j].fields[0] / 1000 == i) {
                break;
            }
        }
        if (j == table->count) {
            cg_ship_free(table);
            return CG_MAP_INVALID_FORMAT;
        }
    }
    *out = table;
    return CG_MAP_OK;

failed:
    if (converter != (iconv_t)-1) iconv_close(converter);
    fclose(file);
    cg_ship_free(table);
    return result;
}

void cg_ship_free(cg_ship_table *table)
{
    if (table != NULL) {
        free(table->entries);
        free(table);
    }
}

const cg_ship *cg_ship_find(const cg_ship_table *table, int id)
{
    size_t i;

    if (table == NULL || id < 0) {
        return NULL;
    }
    for (i = table->count; i > 0; --i) {
        if (table->entries[i - 1].fields[0] == id) {
            return &table->entries[i - 1];
        }
    }
    return NULL;
}

void cg_ship_route_init(const cg_ship *ship, cg_ship_route *route)
{
    size_t i;

    if (route == NULL) {
        return;
    }
    memset(route, 0, sizeof(*route));
    if (ship == NULL) {
        return;
    }
    for (i = 0; i < 5; ++i) {
        const int *fields = &ship->fields[19 + i * 3];

        if (fields[0] != 0 && fields[1] != 0 && fields[2] != 0) {
            cg_ship_stop *stop = &route->stops[route->count++];

            stop->harbor_id = fields[0];
            stop->dwell_time = fields[1];
            stop->travel_time = fields[2];
        }
    }
}

int cg_ship_runtime_start(const cg_ship *ship, cg_ship_runtime *runtime)
{
    if (ship == NULL || runtime == NULL) {
        return 0;
    }
    runtime->current_stop = 0;
    runtime->state = 1;
    runtime->current_harbor = ship->fields[18];
    runtime->deadline = 0;
    return 1;
}

int cg_ship_advance(const cg_ship_route *route, cg_ship_runtime *runtime,
                    int now)
{
    const cg_ship_stop *stop;

    if (route == NULL || runtime == NULL || route->count == 0 ||
        route->count > 5 || runtime->current_stop >= route->count) {
        return -1;
    }
    if (runtime->state < 1 || runtime->state > 3) {
        return -1;
    }
    if (runtime->deadline > now) {
        return 0;
    }
    stop = &route->stops[runtime->current_stop];
    if (runtime->state == 1) {
        runtime->state = 2;
        runtime->deadline = (int64_t)now + stop->travel_time;
    } else if (runtime->state == 2) {
        runtime->state = 3;
        runtime->deadline = (int64_t)now + 15;
    } else {
        runtime->current_harbor = stop->harbor_id;
        runtime->current_stop = (runtime->current_stop + 1) % route->count;
        runtime->state = 1;
        runtime->deadline = (int64_t)now + route->stops[runtime->current_stop].dwell_time;
    }
    return runtime->state;
}

int cg_ship_time_to_harbor(const cg_ship_route *route, size_t current_stop,
                           int state, int current_harbor, int deadline,
                           int now, int harbor_id, int64_t *seconds)
{
    size_t next;
    int64_t time;
    int i;

    if (route == NULL || seconds == NULL || route->count == 0 ||
        route->count > 5 || current_stop >= route->count) {
        return 0;
    }
    if (state == 1 && current_harbor == harbor_id) {
        *seconds = 0;
        return 1;
    }
    if (state == 1) {
        time = (int64_t)deadline - now + route->stops[current_stop].travel_time + 15;
    } else if (state == 2) {
        time = (int64_t)deadline - now + 15;
    } else if (state == 3) {
        time = (int64_t)deadline - now;
    } else {
        time = 0;
    }
    if (route->stops[current_stop].harbor_id == harbor_id) {
        *seconds = time;
        return 1;
    }
    next = (current_stop + 1) % route->count;
    for (i = 0; i < 100; ++i) {
        const cg_ship_stop *stop = &route->stops[next];

        time += (int64_t)stop->dwell_time + stop->travel_time + 15;
        next = (next + 1) % route->count;
        if (stop->harbor_id == harbor_id) {
            break;
        }
    }
    *seconds = time;
    return 1;
}

cg_map_result cg_harbor_load(const char *path, cg_harbor_table **out)
{
    char line[256];
    cg_harbor_table *table;
    size_t capacity = 0;
    int max_id = 0;
    FILE *file;

    if (path == NULL || out == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    file = fopen(path, "rb");
    if (file == NULL) {
        return CG_MAP_IO_ERROR;
    }
    table = calloc(1, sizeof(*table));
    if (table == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        cg_harbor entry = {0};

        if (line[0] == '#' || line[0] == '\n') {
            continue;
        }
        parse_record(line, entry.name, entry.fields, 7);
        if (entry.fields[0] < 0) {
            fclose(file);
            cg_harbor_free(table);
            return CG_MAP_INVALID_FORMAT;
        }
        if (entry.fields[0] > max_id) {
            max_id = entry.fields[0];
        }
        if (table->count == capacity) {
            cg_harbor *entries;
            size_t new_capacity;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) {
                fclose(file);
                cg_harbor_free(table);
                return CG_MAP_NO_MEMORY;
            }
            new_capacity = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(table->entries, new_capacity * sizeof(*entries));
            if (entries == NULL) {
                fclose(file);
                cg_harbor_free(table);
                return CG_MAP_NO_MEMORY;
            }
            table->entries = entries;
            capacity = new_capacity;
        }
        table->entries[table->count++] = entry;
    }
    if (ferror(file)) {
        fclose(file);
        cg_harbor_free(table);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    if (max_id < 1) {
        cg_harbor_free(table);
        return CG_MAP_INVALID_FORMAT;
    }
    *out = table;
    return CG_MAP_OK;
}

void cg_harbor_free(cg_harbor_table *table)
{
    if (table != NULL) {
        free(table->entries);
        free(table);
    }
}

const cg_harbor *cg_harbor_find(const cg_harbor_table *table, int id)
{
    size_t i;

    if (table == NULL || id < 0) {
        return NULL;
    }
    for (i = table->count; i > 0; --i) {
        if (table->entries[i - 1].fields[0] == id) {
            return &table->entries[i - 1];
        }
    }
    return NULL;
}
