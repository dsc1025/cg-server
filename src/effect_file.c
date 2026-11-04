#include "effect_file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void copy_schedule(unsigned char text[256], const char *field, int delimited)
{
    size_t length = strlen(field);
    size_t position = 0;

    if (!delimited) {
        memcpy(text, field, length + 1);
        return;
    }
    while (position < length) {
        size_t width = (unsigned char)field[position] >= 0x80 ? 2 : 1;

        if (width > length - position) break;
        position += width;
    }
    memcpy(text, field, position);
    text[position] = '\0';
}

cg_map_result cg_effect_load(const char *path, cg_effect_table **out)
{
    char line[256];
    cg_effect_record pending = {0};
    cg_effect_table *table;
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
    while (fgets(line, sizeof(line), file) != NULL) {
        char *field = line;
        size_t i;

        if (line[0] == '#' || line[0] == '\n') continue;
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == ' ') continue;
        for (i = 0; i < 9 && field != NULL; ++i) {
            char *next = strchr(field, '\t');

            if (next != NULL) *next++ = '\0';
            if (i == 0) pending.group = atoi(field);
            else if (i == 1) pending.floor = atoi(field);
            else if (i == 2) pending.mask = (uint32_t)atoi(field);
            else if (i == 3) pending.enabled = atoi(field);
            else copy_schedule(pending.schedule[i - 4], field, next != NULL);
            field = next;
        }
        if (i != 9) continue;
        if (table->count == capacity) {
            cg_effect_record *entries;
            size_t next_capacity;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) goto no_memory;
            next_capacity = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(table->entries, next_capacity * sizeof(*entries));
            if (entries == NULL) goto no_memory;
            table->entries = entries;
            capacity = next_capacity;
        }
        table->entries[table->count++] = pending;
        memset(&pending, 0, sizeof(pending));
    }
    if (ferror(file)) {
        fclose(file);
        cg_effect_free(table);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    *out = table;
    return CG_MAP_OK;

no_memory:
    fclose(file);
    cg_effect_free(table);
    return CG_MAP_NO_MEMORY;
}

static int schedule_value_matches(const unsigned char *text, int value)
{
    const char *field = (const char *)text;

    if (field[0] == '*' && field[1] == '\0') return 1;
    while (field != NULL) {
        const char *next;

        if (atoi(field) == value) return 1;
        next = strchr(field, ',');
        field = next == NULL ? NULL : next + 1;
    }
    return 0;
}

int cg_effect_schedule_matches(const cg_effect_record *record,
                                const struct tm *local_time, time_t timestamp)
{
    const char *minutes;
    const char *duration;
    int seconds;

    if (record == NULL || local_time == NULL) return 0;
    if (!schedule_value_matches(record->schedule[0], local_time->tm_mon + 1) ||
        !schedule_value_matches(record->schedule[1], local_time->tm_mday) ||
        !schedule_value_matches(record->schedule[2], local_time->tm_hour)) return 0;
    minutes = (const char *)record->schedule[3];
    duration = (const char *)record->schedule[4];
    if ((minutes[0] == '*' && minutes[1] == '\0') ||
        (duration[0] == '*' && duration[1] == '\0')) return 1;
    seconds = atoi(duration);
    while (minutes != NULL) {
        struct tm start = *local_time;
        const char *next;
        time_t start_time;
        double elapsed;

        start.tm_sec = 0;
        start.tm_min = atoi(minutes);
        start_time = mktime(&start);
        elapsed = difftime(timestamp, start_time);
        if (elapsed > 0 && elapsed < seconds) return 1;
        next = strchr(minutes, ',');
        minutes = next == NULL ? NULL : next + 1;
    }
    return 0;
}

uint32_t cg_effect_map_mask(const cg_effect_table *table, int group, int floor,
                             const struct tm *local_time, time_t timestamp)
{
    uint32_t mask = 0;
    size_t i;

    if (table == NULL || local_time == NULL) return 0;
    for (i = 0; i < table->count; ++i) {
        const cg_effect_record *record = &table->entries[i];

        if (record->group != group || record->floor != floor ||
            !cg_effect_schedule_matches(record, local_time, timestamp)) continue;
        if (record->enabled == 0) mask &= ~record->mask;
        else mask |= record->mask;
    }
    return mask;
}

void cg_effect_free(cg_effect_table *table)
{
    if (table != NULL) {
        free(table->entries);
        free(table);
    }
}
