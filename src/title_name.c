#include "title_name.h"
#include "resource_text.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void copy_name(unsigned char name[32], const char *text, int delimited)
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

cg_map_result cg_title_names_load(const char *path, cg_title_names **out)
{
    char line[1024];
    char converted[sizeof(line)];
    cg_title_names *table;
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
    result = cg_resource_text_open(file, &converter);
    if (result != CG_MAP_OK) goto failed;
    while (fgets(line, sizeof(line), file) != NULL) {
        char *field;
        char *name;
        char *end;
        size_t spaces = 0;

        ++line_number;
        if (line[0] == '#' || line[0] == '\n') continue;
        if (converter != (iconv_t)-1 &&
            !cg_resource_text_convert(converter, line, converted, sizeof(converted))) {
            fprintf(stderr, "%s:%zu: title name row cannot be converted to CP950\n", path, line_number);
            result = CG_MAP_INVALID_FORMAT;
            goto failed;
        }
        field = converter == (iconv_t)-1 ? line : converted;
        field[strcspn(field, "\r\n")] = '\0';
        while (field[spaces] == ' ') ++spaces;
        if (spaces != 0) field += spaces - 1;
        name = strchr(field, '\t');
        if (name == NULL) continue;
        *name++ = '\0';
        end = strchr(name, '\t');
        if (end != NULL) *end = '\0';
        if (table->count == capacity) {
            cg_title_name *entries;
            size_t next_capacity;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) goto no_memory;
            next_capacity = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(table->entries, next_capacity * sizeof(*entries));
            if (entries == NULL) goto no_memory;
            table->entries = entries;
            capacity = next_capacity;
        }
        table->entries[table->count].id = atoi(field);
        copy_name(table->entries[table->count].name, name, end != NULL);
        ++table->count;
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
    cg_title_names_free(table);
    return result;
}

int cg_title_names_find_index(const cg_title_names *table, int id)
{
    size_t i;

    if (table == NULL) return -1;
    for (i = 0; i < table->count && i <= INT_MAX; ++i) {
        if (table->entries[i].id == id) return (int)i;
    }
    return -1;
}

void cg_title_names_free(cg_title_names *table)
{
    if (table != NULL) {
        free(table->entries);
        free(table);
    }
}
