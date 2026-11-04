#include "yaml_data.h"

#include <ctype.h>
#include <errno.h>
#include <iconv.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int grow_buffer(char **buffer, size_t *capacity)
{
    size_t next;
    char *data;

    if (*capacity > SIZE_MAX / 2) return 0;
    next = *capacity == 0 ? 4096 : *capacity * 2;
    data = realloc(*buffer, next);
    if (data == NULL) return 0;
    *buffer = data;
    *capacity = next;
    return 1;
}

static cg_map_result convert_text(char **text, size_t *length, const char *encoding)
{
    iconv_t converter;
    char *converted = NULL;
    char *input = *text;
    size_t remaining = *length;
    size_t capacity = 0;
    size_t used = 0;
    int flushing = 0;
    cg_map_result result = CG_MAP_OK;

    converter = iconv_open("UTF-8", encoding);
    if (converter == (iconv_t)-1) {
        return errno == ENOMEM ? CG_MAP_NO_MEMORY : CG_MAP_INVALID_ARGUMENT;
    }
    if (!grow_buffer(&converted, &capacity)) {
        iconv_close(converter);
        return CG_MAP_NO_MEMORY;
    }
    for (;;) {
        char *output = converted + used;
        size_t available = capacity - used;
        size_t converted_count = iconv(converter, flushing ? NULL : &input,
                                        flushing ? NULL : &remaining, &output, &available);

        used = capacity - available;
        if (converted_count != (size_t)-1) {
            if (flushing) break;
            flushing = 1;
        } else if (errno == E2BIG) {
            if (!grow_buffer(&converted, &capacity)) {
                result = CG_MAP_NO_MEMORY;
                break;
            }
        } else {
            result = CG_MAP_INVALID_FORMAT;
            break;
        }
    }
    iconv_close(converter);
    if (result != CG_MAP_OK) {
        free(converted);
        return result;
    }
    free(*text);
    *text = converted;
    *length = used;
    return CG_MAP_OK;
}

cg_map_result cg_yaml_load(const char *path, const char *encoding,
                            yaml_document_t *document)
{
    FILE *file;
    char *text = NULL;
    size_t length = 0;
    size_t capacity = 0;
    yaml_parser_t parser;
    cg_map_result result = CG_MAP_OK;

    if (path == NULL || document == NULL) return CG_MAP_INVALID_ARGUMENT;
    file = fopen(path, "rb");
    if (file == NULL) return CG_MAP_IO_ERROR;
    for (;;) {
        size_t read;

        if (length == capacity && !grow_buffer(&text, &capacity)) {
            result = CG_MAP_NO_MEMORY;
            break;
        }
        read = fread(text + length, 1, capacity - length, file);
        length += read;
        if (ferror(file)) {
            result = CG_MAP_IO_ERROR;
            break;
        }
        if (feof(file)) break;
    }
    fclose(file);
    if (result == CG_MAP_OK && encoding != NULL) {
        result = convert_text(&text, &length, encoding);
    }
    if (result != CG_MAP_OK) {
        free(text);
        return result;
    }
    if (!yaml_parser_initialize(&parser)) {
        free(text);
        return CG_MAP_NO_MEMORY;
    }
    yaml_parser_set_input_string(&parser, (const unsigned char *)text, length);
    if (!yaml_parser_load(&parser, document)) {
        result = parser.error == YAML_MEMORY_ERROR ? CG_MAP_NO_MEMORY : CG_MAP_INVALID_FORMAT;
    }
    yaml_parser_delete(&parser);
    free(text);
    return result;
}

int cg_yaml_integer(const yaml_node_t *node, int *value)
{
    const char *text;
    const char *digits;
    char *end;
    long number;
    int base;

    if (node == NULL || value == NULL || node->type != YAML_SCALAR_NODE ||
        node->data.scalar.length == 0 ||
        strcmp((const char *)node->tag, YAML_NULL_TAG) == 0) return 0;
    text = (const char *)node->data.scalar.value;
    if (isspace((unsigned char)*text)) return 0;
    digits = *text == '+' || *text == '-' ? text + 1 : text;
    base = *digits == '0' ? (digits[1] == 'x' || digits[1] == 'X' ? 16 : 8) : 10;
    errno = 0;
    number = strtol(text, &end, base);
    if (end == text || errno == ERANGE || number < INT_MIN || number > INT_MAX) return 0;
    while ((size_t)(end - text) < node->data.scalar.length &&
           isspace((unsigned char)*end)) ++end;
    if ((size_t)(end - text) != node->data.scalar.length) return 0;
    *value = (int)number;
    return 1;
}
