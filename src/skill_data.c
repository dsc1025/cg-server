#include "skill_data.h"
#include "utf8.h"
#include "resource_text.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void initialize_record(cg_skill_record *record)
{
    size_t i;

    memset(record, 0, sizeof(*record));
    for (i = 0; i < 18; ++i) record->fields[i] = -1;
    for (i = 11; i <= 14; ++i) record->fields[i] = 0;
}

static void copy_name(unsigned char name[64], const char *text)
{
    size_t length = strlen(text);
    size_t position = 0;

    while (position < length && position < 63) {
        size_t width = cg_utf8_width(text[position]);

        if (width == 0 || width > length - position || width > 63 - position) break;
        position += width;
    }
    memcpy(name, text, position);
    name[position] = '\0';
}

cg_map_result cg_skill_load(const char *path, size_t job_capacity, cg_skill_table **out)
{
    char line[256];
    char converted[sizeof(line) * 2];
    cg_skill_record pending;
    cg_skill_table *table;
    cg_map_result result;
    iconv_t converter;
    size_t capacity = 0;
    FILE *file;

    if (path == NULL || out == NULL ||
        job_capacity > SIZE_MAX / sizeof(cg_skill_job_value)) return CG_MAP_INVALID_ARGUMENT;
    file = fopen(path, "rb");
    if (file == NULL) return CG_MAP_IO_ERROR;
    table = calloc(1, sizeof(*table));
    if (table == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    result = cg_resource_text_open(file, &converter);
    if (result != CG_MAP_OK) goto failed;
    table->job_capacity = job_capacity;
    initialize_record(&pending);
    while (fgets(line, sizeof(line), file) != NULL) {
        char *field;
        size_t i;

        if (line[0] == '#' || line[0] == '\n') continue;
        if (converter != (iconv_t)-1 &&
            !cg_resource_text_convert(converter, line, converted, sizeof(converted))) {
            result = CG_MAP_INVALID_FORMAT;
            goto failed;
        }
        field = converter == (iconv_t)-1 ? line : converted;
        field[strcspn(field, "\r\n")] = '\0';
        for (i = 0; i < 19 && field != NULL; ++i) {
            char *next = strchr(field, '\t');

            if (next != NULL) *next++ = '\0';
            if (i == 0) copy_name(pending.name, field);
            else if (*field != '\0') pending.fields[i - 1] = atoi(field);
            field = next;
        }
        if (i != 19) continue;
        if (table->count == capacity) {
            cg_skill_record *entries;
            size_t next_capacity;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) goto no_memory;
            next_capacity = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(table->entries, next_capacity * sizeof(*entries));
            if (entries == NULL) goto no_memory;
            table->entries = entries;
            capacity = next_capacity;
        }
        if (job_capacity != 0) {
            pending.jobs = malloc(job_capacity * sizeof(*pending.jobs));
            if (pending.jobs == NULL) goto no_memory;
            for (i = 0; i < job_capacity; ++i) {
                pending.jobs[i].job_id = -1;
                pending.jobs[i].value = -1;
            }
        }
        table->entries[table->count++] = pending;
        initialize_record(&pending);
    }
    if (ferror(file)) {
        result = CG_MAP_IO_ERROR;
        goto failed;
    }
    if (converter != (iconv_t)-1) iconv_close(converter);
    fclose(file);
    *out = table;
    return CG_MAP_OK;

no_memory:
    result = CG_MAP_NO_MEMORY;
failed:
    if (converter != (iconv_t)-1) iconv_close(converter);
    fclose(file);
    cg_skill_free(table);
    return result;
}

cg_map_result cg_skill_load_job_values(const char *path, cg_skill_table *table)
{
    char line[256];
    FILE *file;

    if (path == NULL || table == NULL) return CG_MAP_INVALID_ARGUMENT;
    file = fopen(path, "rb");
    if (file == NULL) return CG_MAP_IO_ERROR;
    while (fgets(line, sizeof(line), file) != NULL) {
        int values[4];
        char *field = line;
        size_t i;

        if (line[0] == '#' || line[0] == '\n') continue;
        line[strcspn(line, "\r\n")] = '\0';
        for (i = 0; i < 4 && field != NULL; ++i) {
            char *next = strchr(field, '\t');

            if (next != NULL) *next++ = '\0';
            values[i] = atoi(field);
            field = next;
        }
        if (i != 4) continue;
        for (i = 0; i < table->count; ++i) {
            cg_skill_record *record = &table->entries[i];
            size_t j;

            if (record->fields[0] != values[1]) continue;
            for (j = 0; j < table->job_capacity; ++j) {
                if (record->jobs[j].job_id == values[2]) break;
            }
            if (j != table->job_capacity) break;
            for (j = 0; j < table->job_capacity; ++j) {
                if (record->jobs[j].job_id == -1) {
                    record->jobs[j].job_id = values[2];
                    record->jobs[j].value = values[3];
                    break;
                }
            }
            break;
        }
    }
    if (ferror(file)) {
        fclose(file);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    return CG_MAP_OK;
}

int cg_skill_find_index(const cg_skill_table *table, int id)
{
    size_t i;

    if (table == NULL || id < 0) return -1;
    for (i = table->count; i != 0; --i) {
        if (i - 1 <= INT_MAX && table->entries[i - 1].fields[0] == id) return (int)(i - 1);
    }
    return -1;
}

void cg_skill_free(cg_skill_table *table)
{
    if (table != NULL) {
        size_t i;

        for (i = 0; i < table->count; ++i) free(table->entries[i].jobs);
        free(table->entries);
        free(table);
    }
}

int cg_skill_job_limit_at(const cg_skill_table *table, const cg_job_table *jobs,
                         size_t index, int job_id)
{
    const cg_skill_record *skill;
    size_t i;

    if (table == NULL || index >= table->count || cg_job_find_index(jobs, job_id) < 0) return 0;
    skill = table->entries + index;
    if (skill->jobs != NULL) {
        for (i = 0; i < table->job_capacity; ++i) {
            if (skill->jobs[i].job_id == job_id) return skill->jobs[i].value;
        }
    }
    return skill->fields[3];
}

int cg_skill_job_limit(const cg_skill_table *table, const cg_job_table *jobs,
                       int skill_id, int job_id)
{
    int index = cg_skill_find_index(table, skill_id);
    return index < 0 ? 0 : cg_skill_job_limit_at(table, jobs, (size_t)index, job_id);
}
