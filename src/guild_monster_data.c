#include "guild_monster_data.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum numeric_layout { INDEXED, ORDERED_MAXIMUM, ORDERED_COUNT };

static int read_field(const char *line, size_t column, char value[256])
{
    const char *end;
    size_t length;

    while (column-- != 0) {
        line = strchr(line, '\t');
        if (line == NULL) return 0;
        ++line;
    }
    end = strchr(line, '\t');
    length = end == NULL ? strlen(line) : (size_t)(end - line);
    if (end != NULL || length > 255) {
        size_t position = 0;

        while (position < length && position < 255) {
            size_t width = (unsigned char)line[position] >= 0x80 ? 2 : 1;

            if (width > length - position || width > 255 - position) break;
            position += width;
        }
        length = position;
    }
    memcpy(value, line, length);
    value[length] = '\0';
    return 1;
}

static cg_map_result load_numeric(const char *path, size_t fields, enum numeric_layout layout,
                                   size_t header_count, int headers[2], int **out,
                                   size_t *out_count)
{
    char line[1024];
    char value[256];
    size_t rows = 0;
    size_t count;
    size_t position = 0;
    int maximum = layout == INDEXED ? -1 : 0;
    int *entries;
    FILE *file = fopen(path, "rb");
    cg_map_result result = CG_MAP_OK;

    if (file == NULL) return CG_MAP_IO_ERROR;
    while (fgets(line, sizeof(line), file) != NULL) {
        if (line[0] == '#' || line[0] == '\n') continue;
        line[strcspn(line, "\r\n")] = '\0';
        if (rows == SIZE_MAX) {
            fclose(file);
            return CG_MAP_NO_MEMORY;
        }
        ++rows;
        if (layout != ORDERED_COUNT && read_field(line, 0, value)) {
            int id = atoi(value);

            if (id > maximum) maximum = id;
        }
    }
    if (ferror(file) || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return CG_MAP_IO_ERROR;
    }
    if (maximum == INT_MAX || maximum < 0 || rows < header_count ||
        (layout == ORDERED_COUNT && rows == 0)) {
        fclose(file);
        return CG_MAP_INVALID_FORMAT;
    }
    count = layout == ORDERED_COUNT ? rows - header_count : (size_t)maximum + 1;
    if (count > SIZE_MAX / fields / sizeof(*entries)) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    entries = count == 0 ? NULL : calloc(count, fields * sizeof(*entries));
    if (count != 0 && entries == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        size_t slot;
        size_t field;

        if (line[0] == '#' || line[0] == '\n') continue;
        line[strcspn(line, "\r\n")] = '\0';
        if (position < header_count) {
            headers[position++] = read_field(line, 0, value) ? atoi(value) : 0;
            continue;
        }
        slot = position++ - header_count;
        if (layout == INDEXED) {
            int id = read_field(line, 0, value) ? atoi(value) : 0;

            if (id < 0) {
                result = CG_MAP_INVALID_FORMAT;
                break;
            }
            slot = (size_t)id;
        }
        if (slot >= count) {
            result = CG_MAP_INVALID_FORMAT;
            break;
        }
        for (field = 0; field < fields; ++field) {
            entries[slot * fields + field] = read_field(line, field, value) ? atoi(value) : 0;
        }
    }
    if (ferror(file)) result = CG_MAP_IO_ERROR;
    fclose(file);
    if (result != CG_MAP_OK) {
        free(entries);
        return result;
    }
    *out = entries;
    *out_count = count;
    return CG_MAP_OK;
}

cg_map_result cg_guild_monster_load(const char *path, cg_guild_monster_table **out)
{
    cg_guild_monster_table *table;
    cg_map_result result;
    int *entries;

    if (path == NULL || out == NULL) return CG_MAP_INVALID_ARGUMENT;
    table = calloc(1, sizeof(*table));
    if (table == NULL) return CG_MAP_NO_MEMORY;
    result = load_numeric(path, 14, INDEXED, 0, NULL, &entries, &table->count);
    if (result != CG_MAP_OK) {
        free(table);
        return result;
    }
    table->entries = (cg_guild_monster *)entries;
    *out = table;
    return CG_MAP_OK;
}

cg_map_result cg_guild_monster_rank_load(const char *path, cg_guild_monster_rank_table **out)
{
    cg_guild_monster_rank_table *table;
    cg_map_result result;
    int *entries;

    if (path == NULL || out == NULL) return CG_MAP_INVALID_ARGUMENT;
    table = calloc(1, sizeof(*table));
    if (table == NULL) return CG_MAP_NO_MEMORY;
    /* Rank rows keep file order in storage sized by the maximum first-column value. */
    result = load_numeric(path, 15, ORDERED_MAXIMUM, 0, NULL, &entries, &table->count);
    if (result != CG_MAP_OK) {
        free(table);
        return result;
    }
    table->entries = (cg_guild_monster_rank *)entries;
    *out = table;
    return CG_MAP_OK;
}

cg_map_result cg_guild_monster_item_load(const char *path, cg_guild_monster_item_table **out)
{
    cg_guild_monster_item_table *table;
    cg_map_result result;
    int *entries;

    if (path == NULL || out == NULL) return CG_MAP_INVALID_ARGUMENT;
    table = calloc(1, sizeof(*table));
    if (table == NULL) return CG_MAP_NO_MEMORY;
    result = load_numeric(path, 11, ORDERED_COUNT, 0, NULL, &entries, &table->count);
    if (result != CG_MAP_OK) {
        free(table);
        return result;
    }
    table->entries = (cg_guild_monster_item *)entries;
    *out = table;
    return CG_MAP_OK;
}

cg_map_result cg_guild_monster_favorite_load(const char *path,
                                            cg_guild_monster_favorite_table **out)
{
    cg_guild_monster_favorite_table *table;
    cg_map_result result;
    int *entries;

    if (path == NULL || out == NULL) return CG_MAP_INVALID_ARGUMENT;
    table = calloc(1, sizeof(*table));
    if (table == NULL) return CG_MAP_NO_MEMORY;
    result = load_numeric(path, 4, ORDERED_COUNT, 2, table->parameters, &entries, &table->count);
    if (result != CG_MAP_OK) {
        free(table);
        return result;
    }
    table->entries = (cg_guild_monster_favorite *)entries;
    *out = table;
    return CG_MAP_OK;
}

static void copy_text(char text[64], const char *value)
{
    size_t length = strlen(value);
    size_t position = 0;

    if (length < 64) {
        memcpy(text, value, length + 1);
        return;
    }
    while (position < 63) {
        size_t width = (unsigned char)value[position] >= 0x80 ? 2 : 1;

        if (width > 63 - position) break;
        position += width;
    }
    memcpy(text, value, position);
    text[position] = '\0';
}

cg_map_result cg_guild_monster_text_load(const char *path, cg_guild_monster_text_table **out)
{
    char line[1024];
    char value[256];
    size_t counts[256] = {0};
    cg_guild_monster_text_table *table;
    cg_map_result result = CG_MAP_OK;
    FILE *file;
    size_t i;
    size_t slots;

    if (path == NULL || out == NULL) return CG_MAP_INVALID_ARGUMENT;
    file = fopen(path, "rb");
    if (file == NULL) return CG_MAP_IO_ERROR;
    table = calloc(1, sizeof(*table));
    if (table == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    table->group_count = 1;
    while (fgets(line, sizeof(line), file) != NULL) {
        int group;

        if (line[0] == '#' || line[0] == '\n') continue;
        line[strcspn(line, "\r\n")] = '\0';
        if (!read_field(line, 0, value)) continue;
        group = atoi(value);
        if (group < 0 || group >= 256) goto invalid_format;
        if (counts[group] == SIZE_MAX) goto no_memory;
        ++counts[group];
        if ((size_t)group >= table->group_count) table->group_count = (size_t)group + 1;
    }
    if (ferror(file) || fseek(file, 0, SEEK_SET) != 0) goto io_error;
    for (i = 0; i < table->group_count; ++i) {
        if (counts[i] > table->group_capacity) table->group_capacity = counts[i];
    }
    if (table->group_capacity > SIZE_MAX / table->group_count) goto no_memory;
    slots = table->group_count * table->group_capacity;
    if (slots > SIZE_MAX / sizeof(*table->entries)) goto no_memory;
    if (slots != 0) {
        table->entries = calloc(slots, sizeof(*table->entries));
        if (table->entries == NULL) goto no_memory;
    }
    memset(counts, 0, sizeof(counts));
    while (fgets(line, sizeof(line), file) != NULL) {
        cg_guild_monster_text *record;
        int group;

        if (line[0] == '#' || line[0] == '\n') continue;
        line[strcspn(line, "\r\n")] = '\0';
        if (!read_field(line, 0, value)) continue;
        group = atoi(value);
        if (group < 0 || (size_t)group >= table->group_count ||
            counts[group] >= table->group_capacity) goto invalid_format;
        record = &table->entries[(size_t)group * table->group_capacity + counts[group]++];
        if (read_field(line, 1, value)) record->fields[0] = atoi(value);
        if (read_field(line, 2, value)) record->fields[1] = atoi(value);
        if (read_field(line, 3, value)) copy_text(record->text, value);
    }
    if (ferror(file)) goto io_error;
    fclose(file);
    *out = table;
    return CG_MAP_OK;

invalid_format:
    result = CG_MAP_INVALID_FORMAT;
    goto failed;
no_memory:
    result = CG_MAP_NO_MEMORY;
    goto failed;
io_error:
    result = CG_MAP_IO_ERROR;
failed:
    fclose(file);
    cg_guild_monster_text_free(table);
    return result;
}

void cg_guild_monster_free(cg_guild_monster_table *table)
{
    if (table == NULL) return;
    free(table->entries);
    free(table);
}

void cg_guild_monster_rank_free(cg_guild_monster_rank_table *table)
{
    if (table == NULL) return;
    free(table->entries);
    free(table);
}

void cg_guild_monster_item_free(cg_guild_monster_item_table *table)
{
    if (table == NULL) return;
    free(table->entries);
    free(table);
}

void cg_guild_monster_favorite_free(cg_guild_monster_favorite_table *table)
{
    if (table == NULL) return;
    free(table->entries);
    free(table);
}

void cg_guild_monster_text_free(cg_guild_monster_text_table *table)
{
    if (table == NULL) return;
    free(table->entries);
    free(table);
}
