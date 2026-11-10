#include "item_template.h"

#include <ctype.h>
#include <iconv.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    unsigned char slot;
    unsigned char kind;
} item_descriptor;

static const item_descriptor descriptors[76] = {
    {0, 1},
    {1, 1},
    {3, 1},
    {5, 1},
    {6, 1},
    {7, 1},
    {8, 1},
    {9, 1},
    {10, 1},
    {11, 1},
    {12, 1},
    {0, 0},
    {1, 0},
    {2, 0},
    {3, 0},
    {4, 0},
    {5, 0},
    {6, 0},
    {7, 0},
    {8, 0},
    {9, 2},
    {10, 0},
    {11, 0},
    {12, 0},
    {13, 2},
    {14, 0},
    {15, 0},
    {16, 0},
    {17, 0},
    {18, 2},
    {19, 2},
    {20, 2},
    {21, 2},
    {22, 2},
    {23, 2},
    {24, 2},
    {25, 2},
    {26, 2},
    {27, 2},
    {28, 2},
    {29, 2},
    {30, 2},
    {31, 2},
    {32, 0},
    {33, 0},
    {34, 0},
    {35, 0},
    {36, 2},
    {37, 2},
    {38, 2},
    {39, 2},
    {40, 2},
    {41, 2},
    {42, 2},
    {43, 2},
    {44, 2},
    {45, 0},
    {46, 0},
    {47, 0},
    {48, 0},
    {49, 0},
    {50, 0},
    {51, 0},
    {52, 3},
    {53, 3},
    {54, 3},
    {55, 2},
    {56, 3},
    {57, 0},
    {58, 0},
    {59, 0},
    {60, 0},
    {61, 0},
    {74, 2},
    {66, 0},
    {78, 2},
};

static const int defaults[79] = {
    0, 0, 0, 26, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0,
    -1, -1, -1, -1, 0, 0, 1, 0, 1, -1, -1, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, -1
};

static int text_equal(const char *left, const char *right)
{
    while (*left != '\0' && *right != '\0') {
        if (toupper((unsigned char)*left++) != toupper((unsigned char)*right++)) {
            return 0;
        }
    }
    return *left == '\0' && *right == '\0';
}

static int signed_value(uint32_t value)
{
    return value <= INT_MAX ? (int)value : -1 - (int)(UINT32_MAX - value);
}

static int bounded_value(const char *value)
{
    char text[64];
    size_t length = strlen(value);

    if (length >= sizeof(text)) length = sizeof(text) - 1;
    memcpy(text, value, length);
    text[length] = '\0';
    return atoi(text);
}

static void copy_text(char out[32], const char *value, int delimited)
{
    size_t length = strlen(value);
    if (delimited || length > 31) {
        size_t position = 0;

        while (position < length && position < 31) {
            size_t width = (unsigned char)value[position] >= 0x80 ? 2 : 1;

            if (width > length - position || width > 31 - position) break;
            position += width;
        }
        length = position;
    }
    if (delimited && length == 0) return;
    memcpy(out, value, length);
    out[length] = '\0';
}

static int parse_template(char *line, cg_item_template *item, int *raw_id)
{
    char *columns[104];
    char *cursor = line;
    size_t count = 0;
    size_t column = 0;
    size_t i;

    line[strcspn(line, "\r\n")] = '\0';
    while (cursor != NULL && count < 104) {
        char *next = strchr(cursor, '\t');
        if (next != NULL) {
            *next++ = '\0';
        }
        columns[count++] = cursor;
        cursor = next;
    }
    if (count < 12) {
        return 0;
    }
    *raw_id = atoi(columns[11]);
    memset(item, 0, sizeof(*item));
    memcpy(item->fields, defaults, sizeof(defaults));
    copy_text(item->strings[6], "ITEM_DeleteTimeWatched", 0);
    for (i = 0; i < 76; ++i) {
        unsigned int slot = descriptors[i].slot;
        unsigned int kind = descriptors[i].kind;
        const char *value;

        if (column >= count && i != 75) {
            return 0;
        }
        value = column < count ? columns[column] : "";
        if (kind == 0) {
            item->fields[slot] = slot == 4 ? 0 : atoi(value);
        } else if (kind == 1) {
            if (value[0] != '\0') {
                copy_text(item->strings[slot], value, column + 1 < count);
            }
        } else if (kind == 2) {
            int first = bounded_value(value);
            int second = column + 1 < count ? bounded_value(columns[column + 1]) : first;
            int difference = signed_value((uint32_t)second - (uint32_t)first);

            item->fields[slot] = first < second ? first : second;
            item->ranges[slot] = difference < 0 ?
                                signed_value(0u - (uint32_t)difference) : difference;
            ++column;
        } else {
            item->fields[slot] = text_equal(value, "TRUE") || text_equal(value, "1") ||
                                 text_equal(value, "ON");
        }
        ++column;
    }
    if (item->strings[1][0] == '\0') {
        memcpy(item->strings[1], item->strings[0], sizeof(item->strings[1]));
    }
    if (item->fields[14] == 0) {
        item->fields[14] = item->fields[15];
    }
    if (item->fields[14] > item->fields[15]) {
        int temporary = item->fields[14];
        item->fields[14] = item->fields[15];
        item->fields[15] = temporary;
    }
    return 1;
}

static int convert_line(iconv_t converter, char *input, char *output, size_t capacity)
{
    size_t remaining = strlen(input);
    size_t available = capacity - 1;

    if (iconv(converter, &input, &remaining, &output, &available) == (size_t)-1) return 0;
    *output = '\0';
    return 1;
}

cg_map_result cg_item_template_load(const char *path, cg_item_template_table **out)
{
    char line[512];
    char converted[sizeof(line)];
    size_t capacity = 0;
    size_t line_number = 0;
    int max_id = 0;
    int scanned = 0;
    int threshold;
    int utf8 = 1;
    cg_map_result result;
    iconv_t converter;
    cg_item_template_table *table;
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
    converter = iconv_open("UTF-8", "UTF-8");
    if (converter == (iconv_t)-1) {
        fclose(file);
        cg_item_template_free(table);
        return CG_MAP_IO_ERROR;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        char *field = line;
        char *end;
        size_t i;
        int id;

        if (line[0] == '#' || line[0] == '\n') continue;
        if (utf8 && !convert_line(converter, line, converted, sizeof(converted))) utf8 = 0;
        line[strcspn(line, "\r\n")] = '\0';
        for (i = 0; i < 11; ++i) {
            field = strchr(field, '\t');
            if (field == NULL) break;
            ++field;
        }
        if (field == NULL) continue;
        end = strchr(field, '\t');
        if (end != NULL) *end = '\0';
        id = bounded_value(field);
        if (id > max_id) max_id = id;
        if (scanned == INT_MAX) {
            iconv_close(converter);
            fclose(file);
            cg_item_template_free(table);
            return CG_MAP_INVALID_FORMAT;
        }
        ++scanned;
    }
    iconv_close(converter);
    if (ferror(file)) {
        fclose(file);
        cg_item_template_free(table);
        return CG_MAP_IO_ERROR;
    }
    if (max_id < 1 || max_id == INT_MAX) {
        fclose(file);
        cg_item_template_free(table);
        return CG_MAP_INVALID_FORMAT;
    }
    threshold = signed_value((uint32_t)scanned * 3u);
    if (threshold < 0xa00000) threshold = 0xa00000;
    table->id_limit = threshold < max_id + 1 ? 0 : max_id + 1;
    if (fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        cg_item_template_free(table);
        return CG_MAP_IO_ERROR;
    }
    converter = (iconv_t)-1;
    if (utf8) {
        converter = iconv_open("CP950", "UTF-8");
        if (converter == (iconv_t)-1) {
            result = CG_MAP_IO_ERROR;
            goto failed;
        }
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        cg_item_template item;
        int raw_id;
        int valid;

        ++line_number;
        if (line[0] == '#' || line[0] == '\n') {
            continue;
        }
        raw_id = 0;
        if (utf8 && !convert_line(converter, line, converted, sizeof(converted))) {
            fprintf(stderr, "%s:%zu: item row cannot be converted to CP950\n", path, line_number);
            result = CG_MAP_INVALID_FORMAT;
            goto failed;
        }
        valid = parse_template(utf8 ? converted : line, &item, &raw_id);
        if (!valid || raw_id < 0 || cg_item_template_find(table, raw_id) != NULL) {
            continue;
        }
        if (table->count == capacity) {
            cg_item_template *entries;
            size_t new_capacity;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) {
                result = CG_MAP_NO_MEMORY;
                goto failed;
            }
            new_capacity = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(table->entries, new_capacity * sizeof(*entries));
            if (entries == NULL) {
                result = CG_MAP_NO_MEMORY;
                goto failed;
            }
            table->entries = entries;
            capacity = new_capacity;
        }
        table->entries[table->count++] = item;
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
    cg_item_template_free(table);
    return result;
}

void cg_item_template_free(cg_item_template_table *table)
{
    if (table == NULL) {
        return;
    }
    free(table->entries);
    free(table);
}

const cg_item_template *cg_item_template_find(const cg_item_template_table *table, int id)
{
    size_t i;

    if (table == NULL || id < 0 || (table->id_limit > 0 && id >= table->id_limit)) {
        return NULL;
    }
    for (i = 0; i < table->count; ++i) {
        if (table->entries[i].fields[0] == id) {
            return &table->entries[i];
        }
    }
    return NULL;
}

int cg_item_template_category(const cg_item_template *item, int extended_type_registered)
{
    int type;

    if (item == NULL || item->fields[61] == 0) return -1;
    if (item->fields[60] == 1) return 6;
    type = item->fields[3];
    if (type >= 0 && type <= 21) return 0;
    switch (type) {
    case 22:
        return 4;
    case 25:
    case 26:
    case 28:
    case 29:
    case 30:
    case 31:
    case 36:
    case 37:
    case 44:
    case 45:
    case 46:
        return 5;
    case 38:
    case 39:
        return 1;
    case 40:
    case 41:
        return 3;
    case 43:
        return 2;
    default:
        return type >= 62 && extended_type_registered ? 0 : -1;
    }
}

cg_map_result cg_item_template_pilot_item(const cg_item_template_table *table,
                                           cg_item_template_random random, void *context,
                                           int *item_id)
{
    size_t count = 0;
    size_t i;
    int selected = 0;

    if (table == NULL || item_id == NULL ||
        (table->count != 0 && table->entries == NULL)) return CG_MAP_INVALID_ARGUMENT;
    for (i = 0; i < table->count; ++i) {
        if (table->entries[i].fields[3] == 46) ++count;
    }
    if (count == 0) {
        *item_id = 19010;
        return CG_MAP_OK;
    }
    if (count > INT_MAX) return CG_MAP_INVALID_FORMAT;
    if (count > 1) {
        if (random == NULL) return CG_MAP_INVALID_ARGUMENT;
        selected = random(context, 0, (int)count - 1);
        if (selected < 0 || (size_t)selected >= count) return CG_MAP_INVALID_ARGUMENT;
    }
    for (i = 0; i < table->count; ++i) {
        if (table->entries[i].fields[3] != 46) continue;
        if (selected-- == 0) {
            *item_id = table->entries[i].fields[0];
            return CG_MAP_OK;
        }
    }
    return CG_MAP_INVALID_FORMAT;
}

cg_map_result cg_item_template_randomize_fields(const cg_item_template *item, int fields[79],
                                                cg_item_template_random random, void *context)
{
    size_t i;

    if (item == NULL || fields == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    if (random == NULL) {
        for (i = 0; i < 79; ++i) {
            if (item->ranges[i] != 0) {
                return CG_MAP_INVALID_ARGUMENT;
            }
        }
    }
    for (i = 0; i < 79; ++i) {
        int range = item->ranges[i];
        int adjustment = 0;

        if (range < 0) {
            adjustment = random(context, range, 0);
        } else if (range > 0) {
            adjustment = random(context, 0, range);
        }
        fields[i] = signed_value((uint32_t)item->fields[i] + (uint32_t)adjustment);
    }
    return CG_MAP_OK;
}
