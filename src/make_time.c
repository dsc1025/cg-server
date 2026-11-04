#include "make_time.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void initialize_record(cg_make_time *record)
{
    size_t i;

    record->id = -1;
    for (i = 0; i < 12; ++i) record->months[i] = -1;
    for (i = 0; i < 31; ++i) record->days[i] = -1;
    for (i = 0; i < 24; ++i) record->hours[i] = -1;
    for (i = 0; i < 60; ++i) record->minutes[i] = -1;
}

static void read_list(char *field, int *values, size_t capacity)
{
    size_t i;

    if (field[0] == '*' && field[1] == '\0') {
        values[0] = 9999;
        return;
    }
    for (i = 0; i < capacity && field != NULL; ++i) {
        char *next = strchr(field, ',');

        if (next != NULL) *next++ = '\0';
        values[i] = atoi(field);
        field = next;
    }
}

cg_map_result cg_make_times_load(const char *path, cg_make_times **out)
{
    char line[256];
    cg_make_time pending;
    cg_make_times *table;
    size_t capacity = 0;
    FILE *file;

    if (path == NULL || out == NULL) return CG_MAP_INVALID_ARGUMENT;
    file = fopen(path, "rb");
    if (file == NULL) return CG_MAP_IO_ERROR;
    table = calloc(1, sizeof(*table));
    if (table == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    initialize_record(&pending);
    while (fgets(line, sizeof(line), file) != NULL) {
        char *field = line;
        size_t i;

        if (line[0] == '#' || line[0] == '\n') continue;
        line[strcspn(line, "\r\n")] = '\0';
        for (i = 0; i < 5 && field != NULL; ++i) {
            char *next = strchr(field, '\t');

            if (next != NULL) *next++ = '\0';
            if (i == 0) pending.id = atoi(field);
            else if (i == 1) read_list(field, pending.months, 12);
            else if (i == 2) read_list(field, pending.days, 31);
            else if (i == 3) read_list(field, pending.hours, 24);
            else read_list(field, pending.minutes, 60);
            field = next;
        }
        if (i != 5) continue;
        if (table->count == capacity) {
            cg_make_time *entries;
            size_t next_capacity;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) goto no_memory;
            next_capacity = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(table->entries, next_capacity * sizeof(*entries));
            if (entries == NULL) goto no_memory;
            table->entries = entries;
            capacity = next_capacity;
        }
        table->entries[table->count++] = pending;
        initialize_record(&pending);
    }
    if (ferror(file)) {
        fclose(file);
        cg_make_times_free(table);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    *out = table;
    return CG_MAP_OK;

no_memory:
    fclose(file);
    cg_make_times_free(table);
    return CG_MAP_NO_MEMORY;
}

int cg_make_times_find_index(const cg_make_times *table, int id)
{
    size_t i;

    if (table == NULL) return -1;
    for (i = 0; i < table->count && i <= INT_MAX; ++i) {
        if (table->entries[i].id == id) return (int)i;
    }
    return -1;
}

static int list_matches(const int *values, size_t count, int value)
{
    size_t i;

    if (values[0] == 9999) return 1;
    for (i = 0; i < count && values[i] != -1; ++i) {
        if (values[i] == value) return 1;
    }
    return 0;
}

int cg_make_time_matches(const cg_make_time *record, const struct tm *local_time)
{
    if (record == NULL || local_time == NULL) return 0;
    return list_matches(record->months, 12, local_time->tm_mon + 1) &&
           list_matches(record->days, 31, local_time->tm_mday) &&
           list_matches(record->hours, 24, local_time->tm_hour) &&
           /* The native scheduler scans only the first 24 of the 60 loaded slots. */
           list_matches(record->minutes, 24, local_time->tm_min);
}

void cg_make_times_free(cg_make_times *table)
{
    if (table != NULL) {
        free(table->entries);
        free(table);
    }
}

