#include "character_stats.h"

#include <stddef.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void cg_character_stat_tables_init(cg_character_stat_tables *tables)
{
    static const cg_character_stat_coefficients player = {{
        {8, 1, 0.1f, 0.1f, 0.1f, -0.3f, 0.8f},
        {2, 2, 2, 0.2f, 0.2f, -0.1f, -0.1f},
        {3, 2, 0.2f, 0.2f, 2, -0.1f, 0.2f},
        {3, 2, 0.2f, 2, 0.2f, 0.2f, -0.1f},
        {1, 10, 0.1f, 0.1f, 0.1f, 0.8f, -0.3f}
    }};
    static const cg_character_stat_coefficients pet = {{
        {8, 1, 0.2f, 0.2f, 0.1f, -0.3f, 0.8f},
        {2, 2, 2.7f, 0.3f, 0.2f, -0.1f, -0.1f},
        {3, 2, 0.3f, 0.3f, 2, -0.1f, 0.2f},
        {3, 2, 0.3f, 3, 0.2f, 0.2f, -0.1f},
        {1, 10, 0.2f, 0.2f, 0.1f, 0.8f, -0.3f}
    }};

    if (tables == NULL) return;
    tables->player = player;
    tables->pet = pet;
    tables->enemy = player;
}

const cg_character_stat_coefficients *cg_character_stat_tables_select(
                                        const cg_character_stat_tables *tables, int kind)
{
    if (tables == NULL) return NULL;
    return kind == 1 ? &tables->player : kind == 3 ? &tables->pet : &tables->enemy;
}

static int key_equal(const char *first, const char *second)
{
    while (*first != '\0' || *second != '\0') {
        unsigned char a = (unsigned char)*first++;
        unsigned char b = (unsigned char)*second++;

        if (a >= 'A' && a <= 'Z') a += 'a' - 'A';
        if (b >= 'A' && b <= 'Z') b += 'a' - 'A';
        if (a != b) return 0;
    }
    return 1;
}

static char *trim(char *text)
{
    size_t length;

    while (isspace((unsigned char)*text)) ++text;
    length = strlen(text);
    while (length != 0 && isspace((unsigned char)text[length - 1])) --length;
    text[length] = '\0';
    return text;
}

static int parse_coefficients(char *text, float values[7])
{
    size_t commas = 0;
    size_t i;
    char *position = text;
    char *scan;

    for (scan = text; *scan != '\0'; ++scan) if (*scan == ',') ++commas;
    for (i = 0; i < 7; ++i) {
        char *end;

        if (i != 0 && i > commas) {
            values[i] = values[i - 1];
            continue;
        }
        while (*position == ',') ++position;
        if (*position == '\0') return 0;
        end = strchr(position, ',');
        if (end != NULL) *end = '\0';
        values[i] = (float)atof(position);
        position = end == NULL ? position + strlen(position) : end + 1;
    }
    return 1;
}

cg_map_result cg_character_stat_tables_load(const char *path, cg_character_stat_tables *tables)
{
    static const char *keys[15] = {
        "charvitrate", "charstrrate", "charagirate", "chardefrate", "charmagrate",
        "petvitrate", "petstrrate", "petagirate", "petdefrate", "petmagrate",
        "enemyvitrate", "enemystrrate", "enemyagirate", "enemydefrate", "enemymagrate"
    };
    cg_character_stat_tables pending;
    cg_character_stat_coefficients *groups[3] = {&pending.player, &pending.pet, &pending.enemy};
    unsigned seen = 0;
    FILE *file;
    char *data;
    long file_length;
    size_t size;
    size_t position = 0;
    cg_map_result result = CG_MAP_OK;

    if (path == NULL || tables == NULL) return CG_MAP_INVALID_ARGUMENT;
    file = fopen(path, "rb");
    if (file == NULL) return CG_MAP_IO_ERROR;
    if (fseek(file, 0, SEEK_END) != 0 || (file_length = ftell(file)) < 0 ||
        (uintmax_t)file_length > SIZE_MAX - 1 || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return CG_MAP_IO_ERROR;
    }
    size = (size_t)file_length;
    data = malloc(size + 1);
    if (data == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    if (fread(data, 1, size, file) != size) {
        free(data);
        fclose(file);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    data[size] = '\0';
    cg_character_stat_tables_init(&pending);
    while (position < size) {
        size_t start = position;
        size_t end;
        size_t i;
        int single = 0;
        int quoted = 0;
        char line[1024];
        char *separator;
        char *key;
        char *value;

        while (position < size && data[position] != '\0' && data[position] != '\r' &&
                data[position] != '\n') ++position;
        end = position;
        if (position < size) ++position;
        for (i = start; i < end; ++i) {
            if (data[i] == '\'' && !quoted) single = !single;
            else if (data[i] == '"' && !single) quoted = !quoted;
            else if ((data[i] == '#' || data[i] == ';') && !single && !quoted) {
                end = i;
                break;
            }
        }
        while (start < end && isspace((unsigned char)data[start])) ++start;
        while (end > start && isspace((unsigned char)data[end - 1])) --end;
        if (start == end || end - start >= sizeof(line)) continue;
        memcpy(line, data + start, end - start);
        line[end - start] = '\0';
        if (line[0] == '[' && line[end - start - 1] == ']') break;
        separator = strchr(line, '=');
        if (separator == NULL) continue;
        *separator = '\0';
        key = trim(line);
        value = trim(separator + 1);
        for (i = 0; i < 15; ++i) {
            size_t length;

            if ((seen & (1u << i)) != 0 || !key_equal(key, keys[i])) continue;
            seen |= 1u << i;
            length = strlen(value);
            if (length == 0) break;
            if (length >= 2 && (value[0] == '\'' || value[0] == '"') && value[length - 1] == value[0]) {
                value[length - 1] = '\0';
                ++value;
            }
            if (!parse_coefficients(value, groups[i / 5]->values[i % 5])) result = CG_MAP_INVALID_FORMAT;
            break;
        }
        if (result != CG_MAP_OK) break;
    }
    free(data);
    if (result == CG_MAP_OK) *tables = pending;
    return result;
}

/* Preserve native single precision rounding before the double precision scale. */
static float product(int32_t attribute, float coefficient)
{
    volatile float value = (float)attribute;
    volatile float result = value * coefficient;

    return result;
}

static float sum(float first, float second)
{
    volatile float result = first + second;

    return result;
}

static int32_t truncate_value(double value)
{
    if (!(value >= -2147483648.0 && value < 2147483648.0)) return INT32_MIN;
    return (int32_t)value;
}

int cg_character_base_stats(const int32_t own_attributes[5],
                            const int32_t effective_attributes[5],
                            const cg_character_stat_coefficients *coefficients,
                            int32_t output[7])
{
    static const size_t rows[5] = {0, 1, 3, 2, 4};
    int32_t pending[7];
    size_t column;

    if (own_attributes == NULL || effective_attributes == NULL ||
        coefficients == NULL || output == NULL) return 0;
    for (column = 0; column < 7; ++column) {
        const int32_t *attributes = column < 2 ? own_attributes : effective_attributes;
        float total;
        volatile double scaled;
        volatile double shifted;
        size_t i;

        if (column == 6) {
            total = sum(product(attributes[0], coefficients->values[rows[0]][column]),
                        product(attributes[1], coefficients->values[rows[1]][column]));
        } else {
            total = sum(product(attributes[1], coefficients->values[rows[1]][column]),
                        product(attributes[0], coefficients->values[rows[0]][column]));
        }
        for (i = 2; i < 5; ++i) {
            total = sum(total, product(attributes[i], coefficients->values[rows[i]][column]));
        }
        scaled = (double)total * 0.01;
        shifted = scaled + (column < 5 ? 20.0 : 100.0);
        if (column < 2) {
            volatile float rounded = (float)shifted;

            pending[column] = truncate_value(rounded);
        } else {
            pending[column] = truncate_value(shifted);
        }
    }
    memcpy(output, pending, sizeof(pending));
    return 1;
}

int cg_character_base_apply(const int32_t values[7],
                            const cg_character_stat_adjustment *adjustment,
                            int32_t output[7])
{
    static const int32_t minimum[7] = {1, 1, 0, -100, -100, -100, -100};
    int32_t pending[7];
    size_t i;

    if (values == NULL || adjustment == NULL || output == NULL) return 0;
    for (i = 0; i < 7; ++i) {
        volatile double rate = (double)adjustment->percent[i] * 0.01;
        volatile double scaled = rate * (double)values[i];
        volatile double combined = scaled + (double)values[i];
        volatile double result = combined + (double)adjustment->flat[i];

        pending[i] = truncate_value(result);
        if (pending[i] < minimum[i]) pending[i] = minimum[i];
    }
    memcpy(output, pending, sizeof(pending));
    return 1;
}

int cg_character_suit_base_stats(const cg_suit_table *suits, const int32_t *active,
                                    size_t count, const int32_t values[7], int32_t output[7])
{
    static const size_t fields[7] = {16, 17, 7, 8, 9, 10, 11};
    int32_t pending[7];
    size_t i;

    if (suits == NULL || (suits->count != 0 && suits->entries == NULL) ||
        (count != 0 && active == NULL) || values == NULL || output == NULL) return 0;
    memcpy(pending, values, sizeof(pending));
    for (i = 0; i < count; ++i) {
        const cg_suit_record *suit = cg_suit_find(suits, active[i]);
        size_t j;

        if (suit == NULL || suit->fields[6] <= 0) continue;
        for (j = 0; j < 7; ++j) {
            int32_t delta = suit->fields[fields[j]];
            uint32_t combined;

            if (suit->fields[6] == 1) {
                volatile float scaled = product(pending[j], (float)delta);
                volatile float increment = scaled / 100.0f;

                delta = truncate_value(increment);
            }
            combined = (uint32_t)pending[j] + (uint32_t)delta;
            pending[j] = combined <= INT32_MAX ? (int32_t)combined :
                            -1 - (int32_t)(UINT32_MAX - combined);
        }
    }
    memcpy(output, pending, sizeof(pending));
    return 1;
}
