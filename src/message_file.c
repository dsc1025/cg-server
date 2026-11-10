#include "message_file.h"
#include "resource_text.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static size_t delimited_length(const char *text, size_t length)
{
    size_t position = 0;

    while (position < length) {
        size_t width = (unsigned char)text[position] >= 0x80 ? 2 : 1;

        if (width > length - position) break;
        position += width;
    }
    return position;
}

cg_map_result cg_message_file_load(const char *path, cg_message_file **out)
{
    char line[2048];
    char converted[sizeof(line)];
    size_t capacity = 0;
    size_t line_number = 0;
    cg_map_result result;
    iconv_t converter;
    cg_message_file *messages;
    FILE *file;

    if (path == NULL || out == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    file = fopen(path, "rb");
    if (file == NULL) {
        return CG_MAP_IO_ERROR;
    }
    messages = calloc(1, sizeof(*messages));
    if (messages == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    result = cg_resource_text_open(file, &converter);
    if (result != CG_MAP_OK) goto failed;
    while (fgets(line, sizeof(line), file) != NULL) {
        char *row;
        char *text;
        char *end;
        char *copy;
        size_t length;
        long long id;

        ++line_number;
        if (line[0] == '#' || line[0] == '\n') {
            continue;
        }
        if (converter != (iconv_t)-1 &&
            !cg_resource_text_convert(converter, line, converted, sizeof(converted))) {
            fprintf(stderr, "%s:%zu: message row cannot be converted to CP950\n", path, line_number);
            result = CG_MAP_INVALID_FORMAT;
            goto failed;
        }
        row = converter == (iconv_t)-1 ? line : converted;
        row[strcspn(row, "\r\n")] = '\0';
        text = strchr(row, '\t');
        if (text == NULL) {
            continue;
        }
        *text++ = '\0';
        id = strtoll(row, NULL, 10);
        if (id >= INT_MAX) {
            continue;
        }
        end = strchr(text, '\t');
        if (end != NULL) {
            *end = '\0';
        }
        length = strlen(text);
        if (end != NULL) length = delimited_length(text, length);
        copy = malloc(length + 1);
        if (copy == NULL) {
            result = CG_MAP_NO_MEMORY;
            goto failed;
        }
        memcpy(copy, text, length);
        copy[length] = '\0';
        if (messages->count == capacity) {
            cg_message *entries;
            size_t new_capacity;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) {
                free(copy);
                result = CG_MAP_NO_MEMORY;
                goto failed;
            }
            new_capacity = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(messages->entries, new_capacity * sizeof(*entries));
            if (entries == NULL) {
                free(copy);
                result = CG_MAP_NO_MEMORY;
                goto failed;
            }
            messages->entries = entries;
            capacity = new_capacity;
        }
        messages->entries[messages->count].id = (int)id;
        messages->entries[messages->count].text = copy;
        ++messages->count;
    }
    if (ferror(file)) {
        result = CG_MAP_IO_ERROR;
        goto failed;
    }
    if (converter != (iconv_t)-1) iconv_close(converter);
    fclose(file);
    *out = messages;
    return CG_MAP_OK;

failed:
    if (converter != (iconv_t)-1) iconv_close(converter);
    fclose(file);
    cg_message_file_free(messages);
    return result;
}

cg_map_result cg_bad_message_file_load(const char *path, cg_message_file **out)
{
    return cg_message_file_load(path, out);
}

void cg_message_file_free(cg_message_file *messages)
{
    size_t i;

    if (messages == NULL) {
        return;
    }
    for (i = 0; i < messages->count; ++i) {
        free(messages->entries[i].text);
    }
    free(messages->entries);
    free(messages);
}

static const char *get_message(const cg_message_file *messages, int id, int minimum)
{
    size_t i;

    if (messages == NULL || id < minimum) {
        return "";
    }
    for (i = messages->count; i != 0; --i) {
        if (messages->entries[i - 1].id == id) {
            return messages->entries[i - 1].text;
        }
    }
    return "";
}

const char *cg_message_file_get(const cg_message_file *messages, int id)
{
    return get_message(messages, id, 1);
}

const char *cg_bad_message_file_get(const cg_message_file *messages, int id)
{
    return get_message(messages, id, 0);
}

int cg_bad_message_line(const cg_message_file *messages, int id, size_t index,
                         char *out, size_t capacity)
{
    const char *text;
    const char *end;
    size_t length;

    if (messages == NULL || out == NULL || capacity == 0 || id < 0) return 0;
    text = cg_bad_message_file_get(messages, id);
    while (index-- != 0) {
        text = strstr(text, "\\n");
        if (text == NULL) return 0;
        text += 2;
    }
    end = strstr(text, "\\n");
    length = end == NULL ? strlen(text) : (size_t)(end - text);
    if (end != NULL) length = delimited_length(text, length);
    if (length >= capacity) return 0;
    memcpy(out, text, length);
    out[length] = '\0';
    return 1;
}
