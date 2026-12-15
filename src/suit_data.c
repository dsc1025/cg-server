#include "suit_data.h"
#include "utf8.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void copy_text(char *out, size_t size, const char *text, size_t length, int delimited)
{
    size_t position = 0;

    if (length < size && !delimited) {
        memcpy(out, text, length);
        out[length] = '\0';
        return;
    }
    while (position < length && position < size - 1) {
        size_t width = cg_utf8_width(text[position]);

        if (width == 0 || width > length - position || width > size - 1 - position) break;
        position += width;
    }
    memcpy(out, text, position);
    out[position] = '\0';
}

static int read_field(const char *line, char separator, size_t column, char value[256])
{
    const char *end;

    while (column-- != 0) {
        line = strchr(line, separator);
        if (line == NULL) return 0;
        ++line;
    }
    end = strchr(line, separator);
    copy_text(value, 256, line, end == NULL ? strlen(line) : (size_t)(end - line),
                 end != NULL);
    return 1;
}

static void initialize_record(cg_suit_record *record)
{
    size_t i;

    memset(record, 0, sizeof(*record));
    for (i = 0; i < 36; ++i) record->fields[i] = -1;
}

static void read_items(cg_suit_record *record, const char *text,
                        const cg_item_template_table *items)
{
    size_t i;

    for (i = 0; i < 128; ++i) {
        char value[256];
        char *end;
        long id;

        if (!read_field(text, ',', i, value) || value[0] == '\0') continue;
        id = strtol(value, &end, 10);
        if (end == value) break;
        if (id > INT_MAX) id = INT_MAX;
        if (id < INT_MIN) id = INT_MIN;
        if (cg_item_template_find(items, (int)id) == NULL) continue;
        record->item_ids[i] = (int)id;
        record->item_count = record->item_count == INT_MAX ? INT_MIN : record->item_count + 1;
    }
}

cg_map_result cg_suit_load(const char *path, const cg_item_template_table *items,
                            cg_suit_table **out)
{
    static const int fields[10] = {0, -1, 1, 2, 3, -1, 4, 5, -1, -1};
    char line[4096];
    char value[256];
    cg_suit_record pending;
    cg_suit_table *table;
    size_t capacity = 0;
    FILE *file;

    if (path == NULL || items == NULL || out == NULL ||
        (items->count != 0 && items->entries == NULL)) return CG_MAP_INVALID_ARGUMENT;
    file = fopen(path, "rb");
    if (file == NULL) return CG_MAP_IO_ERROR;
    table = calloc(1, sizeof(*table));
    if (table == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    initialize_record(&pending);
    while (fgets(line, sizeof(line), file) != NULL) {
        size_t column;

        if (line[0] == '#' || line[0] == '\n') continue;
        line[strcspn(line, "\r\n")] = '\0';
        for (column = 0; column < 40; ++column) {
            if (!read_field(line, '\t', column, value)) break;
            if (column < 10) {
                if (column == 1 || column == 5 || column == 9) {
                    size_t index = column == 1 ? 0 : (column == 5 ? 1 : 2);

                    copy_text(pending.text[index], 128, value, strlen(value), 0);
                } else if (column == 8) {
                    read_items(&pending, value, items);
                } else if (value[0] != '\0') {
                    pending.fields[fields[column]] = atoi(value);
                }
            } else {
                pending.fields[column - 4] = atoi(value);
            }
        }
        if (column != 40) continue;
        if (table->count == capacity) {
            cg_suit_record *entries;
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
        cg_suit_free(table);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    *out = table;
    return CG_MAP_OK;

no_memory:
    fclose(file);
    cg_suit_free(table);
    return CG_MAP_NO_MEMORY;
}

const cg_suit_record *cg_suit_find(const cg_suit_table *table, int id)
{
    size_t i;

    if (table == NULL) return NULL;
    for (i = 0; i < table->count; ++i) {
        if (table->entries[i].fields[0] == id) return &table->entries[i];
    }
    return NULL;
}

void cg_suit_free(cg_suit_table *table)
{
    if (table == NULL) return;
    free(table->entries);
    free(table);
}
