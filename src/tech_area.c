#include "tech_area.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static cg_map_result count_records(FILE *file, size_t *count)
{
    char line[256];

    while (fgets(line, sizeof(line), file) != NULL) {
        if (line[0] == '#' || line[0] == '\n') continue;
        if (*count == SIZE_MAX / sizeof(cg_tech_area)) return CG_MAP_NO_MEMORY;
        ++*count;
    }
    if (ferror(file) || fseek(file, 0, SEEK_SET) != 0) return CG_MAP_IO_ERROR;
    return CG_MAP_OK;
}

static void copy_name(unsigned char name[64], const char *text)
{
    size_t length = strlen(text);
    size_t position = 0;

    while (position < length && position < 63) {
        size_t width = (unsigned char)text[position] >= 0x80 ? 2 : 1;

        if (width > length - position || width > 63 - position) break;
        position += width;
    }
    memcpy(name, text, position);
    name[position] = '\0';
}

static cg_map_result read_records(FILE *file, cg_tech_area_table *table, size_t *position)
{
    char line[1024];

    while (fgets(line, sizeof(line), file) != NULL) {
        cg_tech_area *record;
        char *field = line;
        size_t i;
        int maximum_x;
        int maximum_y;

        if (line[0] == '#' || line[0] == '\n') continue;
        if (*position >= table->count) return CG_MAP_INVALID_FORMAT;
        record = &table->entries[*position];
        line[strcspn(line, "\r\n")] = '\0';
        for (i = 0; i < 34 && field != NULL; ++i) {
            char *next = strchr(field, '\t');

            if (next != NULL) *next++ = '\0';
            if (i == 0) copy_name(record->name, field);
            else if (*field != '\0') record->fields[i - 1] = atoi(field);
            field = next;
        }
        record->minimum_x = record->fields[6] < record->fields[8]
                                ? record->fields[6] : record->fields[8];
        maximum_x = record->fields[6] > record->fields[8]
                        ? record->fields[6] : record->fields[8];
        record->x_span = (uint32_t)maximum_x - (uint32_t)record->minimum_x;
        record->minimum_y = record->fields[7] < record->fields[9]
                                ? record->fields[7] : record->fields[9];
        maximum_y = record->fields[7] > record->fields[9]
                        ? record->fields[7] : record->fields[9];
        record->y_span = (uint32_t)maximum_y - (uint32_t)record->minimum_y;
        if (i == 34) {
            record->active = 1;
            ++*position;
        }
    }
    return ferror(file) ? CG_MAP_IO_ERROR : CG_MAP_OK;
}

cg_map_result cg_tech_area_load(const char *path, const char *stored_path,
                                size_t reserve_count, cg_tech_area_table **out)
{
    cg_tech_area_table *table;
    FILE *file;
    FILE *stored = NULL;
    cg_map_result result;
    size_t position = 0;
    size_t i;

    if (path == NULL || out == NULL ||
        reserve_count > SIZE_MAX / sizeof(cg_tech_area)) return CG_MAP_INVALID_ARGUMENT;
    file = fopen(path, "rb");
    if (file == NULL) return CG_MAP_IO_ERROR;
    table = calloc(1, sizeof(*table));
    if (table == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    table->count = reserve_count;
    result = count_records(file, &table->count);
    if (result != CG_MAP_OK) goto done;
    if (stored_path != NULL) stored = fopen(stored_path, "rb");
    if (stored != NULL) {
        result = count_records(stored, &table->count);
        if (result != CG_MAP_OK) goto done;
    }
    if (table->count != 0) {
        table->entries = calloc(table->count, sizeof(*table->entries));
        if (table->entries == NULL) {
            result = CG_MAP_NO_MEMORY;
            goto done;
        }
        for (i = 0; i < table->count; ++i) {
            size_t j;

            for (j = 0; j < 33; ++j) table->entries[i].fields[j] = -1;
        }
    }
    result = read_records(file, table, &position);
    if (result == CG_MAP_OK && stored != NULL) result = read_records(stored, table, &position);

done:
    fclose(file);
    if (stored != NULL) fclose(stored);
    if (result != CG_MAP_OK) {
        cg_tech_area_free(table);
        return result;
    }
    *out = table;
    return CG_MAP_OK;
}

cg_map_result cg_tech_area_save_dungeons(const char *path, const cg_tech_area_table *table)
{
    FILE *file;
    size_t i;
    int failed = 0;

    if (path == NULL || table == NULL ||
        (table->count != 0 && table->entries == NULL)) return CG_MAP_INVALID_ARGUMENT;
    file = fopen(path, "wb");
    if (file == NULL) return CG_MAP_IO_ERROR;
    for (i = 0; i < table->count && !failed; ++i) {
        const cg_tech_area *record = &table->entries[i];
        size_t j;

        if (!record->active || record->fields[4] != 1) continue;
        if (fprintf(file, "%.*s\t", (int)sizeof(record->name),
                    (const char *)record->name) < 0) {
            failed = 1;
            break;
        }
        for (j = 0; j < 33; ++j) {
            if (fprintf(file, "%d\t", record->fields[j]) < 0) {
                failed = 1;
                break;
            }
        }
        if (!failed && fputc('\n', file) == EOF) failed = 1;
    }
    if (fclose(file) != 0) failed = 1;
    return failed ? CG_MAP_IO_ERROR : CG_MAP_OK;
}

int cg_tech_area_find_index(const cg_tech_area_table *table, int id)
{
    size_t i;

    if (table == NULL || id < 0) return -1;
    for (i = table->count; i != 0; --i) {
        if (i - 1 <= INT_MAX && table->entries[i - 1].fields[0] == id) return (int)(i - 1);
    }
    return -1;
}

void cg_tech_area_query(const cg_tech_area_table *table, int skill_id, int group,
                         int floor, int x, int y, cg_tech_area_matches *matches)
{
    size_t i;

    if (matches == NULL) return;
    matches->count = 0;
    matches->preferred_index = -1;
    if (table == NULL) return;
    for (i = 0; i < table->count && i <= INT_MAX; ++i) {
        const cg_tech_area *record = &table->entries[i];
        int64_t relative_x = (int64_t)x - record->minimum_x;
        int64_t relative_y = (int64_t)y - record->minimum_y;

        if (!record->active || record->fields[1] != skill_id ||
            record->fields[4] != group || record->fields[5] != floor ||
            record->fields[10] < 0 || relative_x < 0 || relative_y < 0 ||
            relative_x > record->x_span || relative_y > record->y_span) continue;
        matches->indices[matches->count++] = (int)i;
        if (matches->preferred_index == -1 ||
            record->fields[10] < table->entries[matches->preferred_index].fields[10]) {
            matches->preferred_index = (int)i;
        }
        if (matches->count == 16) break;
    }
}

int cg_tech_area_clone_floor(cg_tech_area_table *table, int source_floor,
                              int sequence, int floor)
{
    size_t candidates = 0;
    size_t available = 0;
    size_t destination = 0;
    size_t i;

    if (table == NULL || source_floor < 0 || floor < 1 || table->count > INT_MAX ||
        (table->count != 0 && table->entries == NULL)) return -1;
    for (i = 0; i < table->count; ++i) {
        const cg_tech_area *record = &table->entries[i];

        if (!record->active) ++available;
        else if (record->fields[4] == 0 && record->fields[5] == source_floor) ++candidates;
    }
    if (available < candidates) return -1;
    for (i = 0; i < table->count; ++i) {
        cg_tech_area *source = &table->entries[i];
        cg_tech_area *copy;

        if (!source->active || source->fields[4] != 0 ||
            source->fields[5] != source_floor) continue;
        while (table->entries[destination].active) ++destination;
        copy = &table->entries[destination++];
        *copy = *source;
        copy->fields[2] = 0;
        copy->fields[3] = sequence;
        copy->fields[4] = 1;
        copy->fields[5] = floor;
        copy->active = 1;
    }
    return (int)candidates;
}

size_t cg_tech_area_release_floor(cg_tech_area_table *table, int sequence, int floor)
{
    size_t released = 0;
    size_t i;

    if (table == NULL) return 0;
    for (i = 0; i < table->count; ++i) {
        cg_tech_area *record = &table->entries[i];

        if (record->active && record->fields[3] == sequence &&
            record->fields[4] == 1 && record->fields[5] == floor) {
            record->active = 0;
            ++released;
        }
    }
    return released;
}

void cg_tech_area_free(cg_tech_area_table *table)
{
    if (table != NULL) {
        free(table->entries);
        free(table);
    }
}
