#include "profile_data.h"
#include "resource_text.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void copy_text(char *out, const char *text, int delimited)
{
    size_t length = strlen(text);

    if (delimited) {
        size_t position = 0;

        while (position < length) {
            size_t width = (unsigned char)text[position] >= 0x80 ? 2 : 1;

            if (width > length - position) break;
            position += width;
        }
        length = position;
    }
    memcpy(out, text, length);
    out[length] = '\0';
}

cg_map_result cg_profile_load(const char *path, int version, cg_profile_table **out)
{
    char line[256];
    cg_profile_record pending = {0};
    cg_profile_table *table;
    char converted[sizeof(line)];
    size_t capacity = 0;
    size_t line_number = 0;
    cg_map_result result;
    iconv_t converter;
    FILE *file;

    if (path == NULL || out == NULL) return CG_MAP_INVALID_ARGUMENT;
    file = fopen(path, "rb");
    if (file == NULL) return CG_MAP_IO_ERROR;
    table = calloc(1, sizeof(*table));
    if (table == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    table->version = version;
    result = cg_resource_text_open(file, &converter);
    if (result != CG_MAP_OK) goto failed;
    while (fgets(line, sizeof(line), file) != NULL) {
        char *field;
        size_t i;

        ++line_number;
        if (line[0] == '#' || line[0] == '\n') continue;
        if (converter != (iconv_t)-1 &&
            !cg_resource_text_convert(converter, line, converted, sizeof(converted))) {
            fprintf(stderr, "%s:%zu: profile row cannot be converted to CP950\n", path, line_number);
            result = CG_MAP_INVALID_FORMAT;
            goto failed;
        }
        field = converter == (iconv_t)-1 ? line : converted;
        field[strcspn(field, "\r\n")] = '\0';
        if (field[0] == ' ') continue;
        for (i = 0; i < 3 && field != NULL; ++i) {
            char *next = strchr(field, '\t');

            if (next != NULL) *next++ = '\0';
            if (i < 2) pending.fields[i] = atoi(field);
            else copy_text(pending.text, field, next != NULL);
            field = next;
        }
        if (i != 3) continue;
        if (table->count == capacity) {
            cg_profile_record *entries;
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
    cg_profile_free(table);
    return result;
}

cg_map_result cg_about_load(const char *path, int version, cg_profile_table **out)
{
    return cg_profile_load(path, version, out);
}

const cg_profile_record *cg_profile_find(const cg_profile_table *table, int id)
{
    size_t i;

    if (table == NULL) return NULL;
    for (i = 0; i < table->count; ++i) {
        if (table->entries[i].fields[0] == id) return &table->entries[i];
    }
    return NULL;
}

void cg_profile_free(cg_profile_table *table)
{
    if (table == NULL) return;
    free(table->entries);
    free(table);
}

int cg_profile_adjust_count(cg_profile_table *table, int id, unsigned column, int add)
{
    cg_profile_record *record;
    size_t i;

    if (table == NULL || table->count == 0 || table->entries == NULL || column >= 3) return 0;
    record = table->entries;
    if (id >= 0) {
        for (i = 0; i < table->count; ++i) {
            if (table->entries[i].fields[0] == id) {
                record = table->entries + i;
                break;
            }
        }
    }
    if (add) {
        uint32_t bits = (uint32_t)record->counts[column] + 1u;

        record->counts[column] = bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(UINT32_MAX - bits);
    } else if (record->counts[column] > 0) --record->counts[column];
    return 1;
}
