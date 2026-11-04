#include "item_auto.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void copy_name(char name[32], const char *text, int delimited)
{
    size_t length = strlen(text);
    size_t position = 0;

    if (length < 32 && !delimited) {
        memcpy(name, text, length + 1);
        return;
    }
    while (position < length && position < 31) {
        size_t width = (unsigned char)text[position] >= 0x80 ? 2 : 1;

        if (width > length - position || width > 31 - position) break;
        position += width;
    }
    memcpy(name, text, position);
    name[position] = '\0';
}

cg_map_result cg_item_auto_load(const char *path, cg_item_auto_table **out)
{
    char line[256];
    cg_item_auto_table *table;
    size_t count = 0;
    FILE *file;

    if (path == NULL || out == NULL) return CG_MAP_INVALID_ARGUMENT;
    file = fopen(path, "rb");
    if (file == NULL) return CG_MAP_IO_ERROR;
    while (fgets(line, sizeof(line), file) != NULL) {
        if (line[0] == '#' || line[0] == '\n') continue;
        line[strcspn(line, "\r\n")] = '\0';
        if (strchr(line, '\t') == NULL) continue;
        if (count == SIZE_MAX / sizeof(cg_item_auto_record)) {
            fclose(file);
            return CG_MAP_NO_MEMORY;
        }
        ++count;
    }
    if (ferror(file) || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return CG_MAP_IO_ERROR;
    }
    table = calloc(1, sizeof(*table));
    if (table == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    table->count = count;
    if (count != 0) {
        table->entries = calloc(count, sizeof(*table->entries));
        if (table->entries == NULL) {
            fclose(file);
            cg_item_auto_free(table);
            return CG_MAP_NO_MEMORY;
        }
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        cg_item_auto_record *record;
        char *field = line;
        size_t column;

        if (line[0] == '#' || line[0] == '\n') continue;
        if (table->parsed_count >= table->count) goto invalid_format;
        line[strcspn(line, "\r\n")] = '\0';
        record = &table->entries[table->parsed_count];
        for (column = 0; column < 16 && field != NULL; ++column) {
            char *next = strchr(field, '\t');

            if (next != NULL) *next++ = '\0';
            if (column == 0) copy_name(record->name, field, next != NULL);
            else record->fields[column - 1] = atoi(field);
            field = next;
        }
        if (column == 16) {
            if (record->fields[0] < 0) goto invalid_format;
            ++table->parsed_count;
        }
    }
    if (ferror(file)) {
        fclose(file);
        cg_item_auto_free(table);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    *out = table;
    return CG_MAP_OK;

invalid_format:
    fclose(file);
    cg_item_auto_free(table);
    return CG_MAP_INVALID_FORMAT;
}

const cg_item_auto_record *cg_item_auto_find(const cg_item_auto_table *table, int id)
{
    size_t i;

    if (table == NULL || id < 0) return NULL;
    for (i = table->parsed_count; i != 0; --i) {
        if (table->entries[i - 1].fields[0] == id) return &table->entries[i - 1];
    }
    return NULL;
}

void cg_item_auto_free(cg_item_auto_table *table)
{
    if (table == NULL) return;
    free(table->entries);
    free(table);
}
