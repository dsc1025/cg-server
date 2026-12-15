#include "enemy_data.h"
#include "utf8.h"
#include "resource_text.h"
#include "yaml_data.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void copy_text(char *out, size_t size, const char *value, int delimited)
{
    size_t length = strlen(value);
    if (delimited || length >= size) {
        size_t position = 0;

        while (position < length && position < size - 1) {
            size_t width = cg_utf8_width(value[position]);

            if (width == 0 || width > length - position || width > size - 1 - position) break;
            position += width;
        }
        length = position;
    }
    memcpy(out, value, length);
    out[length] = '\0';
}

static int grow(void **entries, size_t *capacity, size_t size)
{
    size_t next;
    void *data;

    if (*capacity > SIZE_MAX / 2 / size) {
        return 0;
    }
    next = *capacity == 0 ? 64 : *capacity * 2;
    data = realloc(*entries, next * size);
    if (data == NULL) {
        return 0;
    }
    *entries = data;
    *capacity = next;
    return 1;
}

static char *prepare_line(char *line)
{
    line[strcspn(line, "\r\n")] = '\0';
    while (line[0] == ' ' && line[1] == ' ') {
        ++line;
    }
    return line;
}

static char *next_field(char *field)
{
    char *next = strchr(field, '\t');
    if (next != NULL) {
        *next++ = '\0';
    }
    return next;
}

static void reset_base(cg_enemy_base *base)
{
    size_t i;
    memset(base, 0, sizeof(*base));
    for (i = 0; i < 45; ++i) {
        base->fields[i] = -1;
    }
    base->fields[34] = 0;
    base->style = 1;
}

cg_map_result cg_enemy_base_load(const char *path, cg_enemy_base_table **out)
{
    char line[256];
    char converted[sizeof(line) * 2];
    cg_enemy_base pending;
    cg_enemy_base_table *table;
    cg_map_result result;
    iconv_t converter;
    size_t capacity = 0;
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
    reset_base(&pending);
    while (fgets(line, sizeof(line), file) != NULL) {
        char *field;
        char *next;
        size_t i;

        if (line[0] == '#' || line[0] == '\n') {
            continue;
        }
        if (converter != (iconv_t)-1 &&
            !cg_resource_text_convert(converter, line, converted, sizeof(converted))) {
            result = CG_MAP_INVALID_FORMAT;
            goto failed;
        }
        field = prepare_line(converter == (iconv_t)-1 ? line : converted);
        next = next_field(field);
        copy_text(pending.name, sizeof(pending.name), field, next != NULL);
        field = next;
        for (i = 0; i < 45 && field != NULL; ++i) {
            next = next_field(field);
            if (field[0] != '\0') {
                long long value = strtoll(field, NULL, 10);
                if (value < INT_MAX) {
                    pending.fields[i] = (int)value;
                }
            }
            field = next;
        }
        if (i != 45) {
            continue;
        }
        if (table->count == capacity) {
            void *entries = table->entries;
            if (!grow(&entries, &capacity, sizeof(*table->entries))) {
                result = CG_MAP_NO_MEMORY;
                goto failed;
            }
            table->entries = entries;
        }
        table->entries[table->count++] = pending;
        reset_base(&pending);
    }
    if (ferror(file)) {
        result = CG_MAP_IO_ERROR;
        goto failed;
    }
    if (converter != (iconv_t)-1) iconv_close(converter);
    fclose(file);
    *out = table;
    return CG_MAP_OK;

failed:
    if (converter != (iconv_t)-1) iconv_close(converter);
    fclose(file);
    cg_enemy_base_free(table);
    return result;
}

cg_map_result cg_enemy_base_load_styles(const char *path, const char *encoding,
                                         cg_enemy_base_table *table)
{
    yaml_document_t document;
    yaml_node_t *root;
    cg_map_result result;

    if (path == NULL || table == NULL || (table->count != 0 && table->entries == NULL)) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    result = cg_yaml_load(path, encoding, &document);
    if (result != CG_MAP_OK) return result;
    root = yaml_document_get_root_node(&document);
    if (root != NULL && root->type == YAML_MAPPING_NODE) {
        yaml_node_pair_t *pair;

        for (pair = root->data.mapping.pairs.start;
             pair != root->data.mapping.pairs.top; ++pair) {
            int id;
            int style;
            size_t i;

            if (!cg_yaml_integer(yaml_document_get_node(&document, pair->key), &id) ||
                id < 0 ||
                !cg_yaml_integer(yaml_document_get_node(&document, pair->value), &style) ||
                style < 1 || style > 7) continue;
            for (i = table->count; i != 0; --i) {
                if (table->entries[i - 1].fields[0] == id) {
                    /* The native style loader skips record index zero. */
                    if (i > 1) table->entries[i - 1].style = style;
                    break;
                }
            }
        }
    }
    yaml_document_delete(&document);
    return CG_MAP_OK;
}

void cg_enemy_base_free(cg_enemy_base_table *table)
{
    if (table != NULL) {
        free(table->entries);
        free(table);
    }
}

int cg_enemy_base_find_index(const cg_enemy_base_table *table, int id)
{
    size_t i;
    if (table == NULL) {
        return -1;
    }
    for (i = 0; i < table->count && i <= INT_MAX; ++i) {
        if (table->entries[i].fields[0] == id) {
            return (int)i;
        }
    }
    return -1;
}

static void copy_instance_label(char *out, size_t size, const char *label)
{
    size_t length = strlen(label);

    if (length >= size) {
        const char *parameters = strchr(label, '|');
        size_t parameter_length = parameters == NULL ? 0 : strlen(parameters);

        length = size - 1;
        if (parameter_length < size) length -= parameter_length;
        while (((unsigned char)label[length] & 0xc0u) == 0x80u) --length;
        if (parameter_length != 0 && parameter_length < size) {
            memcpy(out, label, length);
            memcpy(out + length, parameters, parameter_length + 1);
            return;
        }
    }
    memcpy(out, label, length);
    out[length] = '\0';
}

cg_map_result cg_enemy_load(const char *path, const cg_enemy_base_table *bases,
                            cg_enemy_table **out)
{
    char line[256];
    cg_enemy_table *table;
    size_t capacity = 0;
    cg_map_result result;
    iconv_t converter;
    char converted[sizeof(line) * 2];
    FILE *file;

    if (path == NULL || bases == NULL || out == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    file = fopen(path, "rb");
    if (file == NULL) {
        return CG_MAP_IO_ERROR;
    }
    result = cg_resource_text_open(file, &converter);
    if (result != CG_MAP_OK) {
        if (converter != (iconv_t)-1) iconv_close(converter);
        fclose(file);
        return result;
    }
    table = calloc(1, sizeof(*table));
    if (table == NULL) {
        if (converter != (iconv_t)-1) iconv_close(converter);
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        cg_enemy enemy;
        char *field;
        size_t i;

        if (line[0] == '#' || line[0] == '\n') {
            continue;
        }
        memset(&enemy, 0, sizeof(enemy));
        if (converter != (iconv_t)-1 &&
            !cg_resource_text_convert(converter, line, converted, sizeof(converted))) {
            if (converter != (iconv_t)-1) iconv_close(converter);
            fclose(file);
            cg_enemy_free(table);
            return CG_MAP_INVALID_FORMAT;
        }
        field = prepare_line(converter == (iconv_t)-1 ? line : converted);
        for (i = 0; i < 48 && field != NULL; ++i) {
            char *next = next_field(field);
            if (i == 0) {
                copy_instance_label(enemy.names[i], sizeof(enemy.names[i]), field);
            } else if (i < 2) {
                copy_text(enemy.names[i], sizeof(enemy.names[i]), field, next != NULL);
            } else {
                enemy.fields[i - 2] = atoi(field);
            }
            field = next;
        }
        if (i != 48) {
            continue;
        }
        enemy.base_index = cg_enemy_base_find_index(bases, enemy.fields[1]);
        if (enemy.base_index < 0) {
            continue;
        }
        if (enemy.fields[2] == 0) {
            enemy.fields[2] = enemy.fields[3];
        }
        if (enemy.fields[2] > enemy.fields[3]) {
            int value = enemy.fields[2];
            enemy.fields[2] = enemy.fields[3];
            enemy.fields[3] = value;
        }
        if (table->count == capacity) {
            void *entries = table->entries;
            if (!grow(&entries, &capacity, sizeof(*table->entries))) {
                if (converter != (iconv_t)-1) iconv_close(converter);
                fclose(file);
                cg_enemy_free(table);
                return CG_MAP_NO_MEMORY;
            }
            table->entries = entries;
        }
        table->entries[table->count++] = enemy;
    }
    if (ferror(file)) {
        if (converter != (iconv_t)-1) iconv_close(converter);
        fclose(file);
        cg_enemy_free(table);
        return CG_MAP_IO_ERROR;
    }
    if (converter != (iconv_t)-1) iconv_close(converter);
    fclose(file);
    *out = table;
    return CG_MAP_OK;
}

void cg_enemy_free(cg_enemy_table *table)
{
    if (table != NULL) {
        free(table->entries);
        free(table);
    }
}

int cg_enemy_find_first_index(void *context, int id)
{
    const cg_enemy_table *table = context;
    size_t i;

    if (table == NULL) return -1;
    for (i = 0; i < table->count && i <= INT_MAX; ++i) {
        if (table->entries[i].fields[0] == id) return (int)i;
    }
    return -1;
}

int cg_enemy_find_index(void *context, int id)
{
    const cg_enemy_table *table = context;
    size_t i;
    if (table == NULL || id < 0) {
        return -1;
    }
    i = table->count;
    if (i > (size_t)INT_MAX + 1) i = (size_t)INT_MAX + 1;
    while (i != 0) {
        --i;
        if (table->entries[i].fields[0] == id) {
            return (int)i;
        }
    }
    return -1;
}
