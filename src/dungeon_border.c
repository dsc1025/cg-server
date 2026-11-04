#include "dungeon_border.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int *values;
    size_t count;
    char *text;
    size_t text_length;
} cg_border_candidates;

typedef struct {
    int present;
    int values[4];
} cg_border_override;

struct cg_dungeon_border {
    int classes[65536][4];
    cg_border_candidates candidates[52][52][13];
    cg_border_override overrides[52][52];
    char special[200][256];
    size_t special_count;
};

int cg_dungeon_border_mt_random(void *context, int minimum, int maximum)
{
    int value;

    if (!cg_dungeon_mt_range_between(context, minimum, maximum, &value)) {
        return INT_MIN;
    }
    return value;
}

static int class_id(unsigned char c)
{
    if (c >= 'A' && c <= 'Z') {
        return c - 'A' + 1;
    }
    if (c >= 'a' && c <= 'z') {
        return c - 'a' + 27;
    }
    return 0;
}

static int append_candidate(cg_border_candidates *list, int value)
{
    char entry[32];
    char *text;
    size_t length;

    snprintf(entry, sizeof(entry), ",%d;", value);
    length = strlen(entry);
    if (list->text_length > SIZE_MAX - length - 1) {
        return 0;
    }
    text = realloc(list->text, list->text_length + length + 1);
    if (text == NULL) {
        return 0;
    }
    list->text = text;
    memcpy(text + list->text_length, entry, length + 1);
    list->text_length += length;
    if (list->count == 50) {
        return 1;
    }
    if (list->values == NULL) {
        list->values = malloc(50 * sizeof(*list->values));
        if (list->values == NULL) {
            return 0;
        }
    }
    list->values[list->count++] = value;
    return 1;
}

static int override_field(const char *text, int field)
{
    const char *p = text;
    int i;

    for (i = 0; i < field; ++i) {
        const char *next = strchr(p, ',');

        if (next == NULL) {
            break;
        }
        p = next + 1;
    }
    return *p == '\0' || *p == ',' ? -1 : atoi(p);
}

static void assign_override(cg_dungeon_border *border, int first, int second,
                            const char *text)
{
    int values[4];
    int i;
    cg_border_override *forward = &border->overrides[first - 1][second - 1];
    cg_border_override *reverse = &border->overrides[second - 1][first - 1];

    for (i = 0; i < 4; ++i) {
        values[i] = override_field(text, i);
        forward->values[i] = values[i];
    }
    forward->present = text[0] != '\0';
    reverse->values[0] = values[1];
    reverse->values[1] = values[0];
    reverse->values[2] = values[2];
    reverse->values[3] = values[3];
    reverse->present = 1;
}

static int assign_class(cg_dungeon_border *border, int tile, int first, int second)
{
    static const int reverse[12] = {10, 5, 11, 7, 8, 1, 9, 3, 4, 6, 0, 2};
    int i;

    if (tile < 0 || tile > 65535 || (first != second && tile > 65524)) {
        return 1;
    }
    if (first == second) {
        if (!append_candidate(&border->candidates[first - 1][second - 1][12], tile)) {
            return 0;
        }
        for (i = 0; i < 4; ++i) {
            border->classes[tile][i] = first;
        }
        return 1;
    }
    for (i = 0; i < 12; ++i) {
        int *classes = border->classes[tile + i];

        if (!append_candidate(&border->candidates[first - 1][second - 1][i], tile + i) ||
            !append_candidate(&border->candidates[second - 1][first - 1][reverse[i]], tile + i)) {
            return 0;
        }
        classes[0] = i < 5 || i == 9 ? first : second;
        classes[1] = i < 3 || (i >= 6 && i <= 8) ? first : second;
        classes[2] = (0x8f1u & (1u << i)) != 0 ? first : second;
        classes[3] = (0x47cu & (1u << i)) != 0 ? first : second;
    }
    return 1;
}

cg_map_result cg_dungeon_border_load(const char *path, cg_dungeon_border **out)
{
    char line[255];
    cg_dungeon_border *border;
    FILE *file;

    if (path == NULL || out == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    file = fopen(path, "rb");
    if (file == NULL) {
        return CG_MAP_IO_ERROR;
    }
    border = calloc(1, sizeof(*border));
    if (border == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        int first;
        int second;
        char *p;

        if (line[0] == '@') {
            size_t length = strlen(line);

            if (length != 0 && line[length - 1] == '\n') {
                --length;
            }
            if (border->special_count < 200 && length < 255) {
                char *special = border->special[border->special_count++];

                memcpy(special, line, length);
                special[length] = ',';
                special[length + 1] = '\0';
            }
            continue;
        }
        if (line[0] != '[' || line[1] == '\0' || line[2] == '\0' || line[3] != ']') {
            continue;
        }
        first = class_id((unsigned char)line[1]);
        second = class_id((unsigned char)line[2]);
        if (first == 0 || second == 0) {
            continue;
        }
        {
            size_t i;

            for (i = 0; i < 13; ++i) {
                border->candidates[first - 1][second - 1][i].count = 0;
                border->candidates[first - 1][second - 1][i].text_length = 0;
                if (border->candidates[first - 1][second - 1][i].text != NULL) {
                    border->candidates[first - 1][second - 1][i].text[0] = '\0';
                }
            }
        }
        for (p = line + 4; *p != '\0' && *p != '\n' && *p != '#' && *p != ';' &&
             *p != '$'; ++p) {
            if (*p == ',') {
                if (!assign_class(border, atoi(p + 1), first, second)) {
                    fclose(file);
                    cg_dungeon_border_free(border);
                    return CG_MAP_NO_MEMORY;
                }
            }
        }
        if (*p == '$') {
            assign_override(border, first, second, p + 1);
        }
    }
    if (ferror(file)) {
        fclose(file);
        cg_dungeon_border_free(border);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    *out = border;
    return CG_MAP_OK;
}

void cg_dungeon_border_free(cg_dungeon_border *border)
{
    size_t first;
    size_t second;
    size_t pattern;

    if (border == NULL) {
        return;
    }
    for (first = 0; first < 52; ++first) {
        for (second = 0; second < 52; ++second) {
            for (pattern = 0; pattern < 13; ++pattern) {
                free(border->candidates[first][second][pattern].values);
                free(border->candidates[first][second][pattern].text);
            }
        }
    }
    free(border);
}

int cg_dungeon_border_classes(const cg_dungeon_border *border, uint16_t tile,
                               int classes[4])
{
    int i;

    if (border == NULL || classes == NULL) {
        return 0;
    }
    for (i = 0; i < 4; ++i) {
        classes[i] = border->classes[tile][i];
    }
    return 1;
}

int cg_dungeon_border_corners(const cg_dungeon_border *border, const int neighborhood[9],
                               int corners[4])
{
    static const unsigned char tiles[4][4] = {
        {0, 1, 3, 4}, {1, 2, 5, 4}, {3, 6, 7, 4}, {5, 7, 8, 4}
    };
    static const unsigned char fields[4][4] = {
        {0, 1, 3, 2}, {0, 1, 2, 3}, {0, 3, 2, 1}, {1, 3, 2, 0}
    };
    int i;
    int j;

    if (border == NULL || neighborhood == NULL || corners == NULL) {
        return 0;
    }
    for (i = 0; i < 9; ++i) {
        if (neighborhood[i] < 0 || neighborhood[i] > 65535) {
            return 0;
        }
    }
    for (i = 0; i < 4; ++i) {
        int value = border->classes[neighborhood[tiles[i][0]]][fields[i][0]];

        for (j = 1; j < 4; ++j) {
            int next = border->classes[neighborhood[tiles[i][j]]][fields[i][j]];

            if (value < next) {
                value = next;
            }
        }
        corners[i] = value;
    }
    return 1;
}

int cg_dungeon_border_pattern(const cg_dungeon_border *border, const int neighborhood[9],
                               int *first, int *second, size_t *pattern)
{
    int corners[4];
    int a, b, c, d;
    int first_value, second_value;
    int equal_bd, flag7 = 0, flag22 = 0, flag26 = 0, flag27 = 0, flag8;
    size_t selected;

    if (first == NULL || second == NULL || pattern == NULL ||
        !cg_dungeon_border_corners(border, neighborhood, corners)) {
        return 0;
    }
    d = corners[0];
    a = corners[1];
    b = corners[2];
    c = corners[3];
    equal_bd = b == d;
    first_value = b;
    second_value = a;
    if (a < d && equal_bd) {
        if (b == c) {
            if (b == 0 || a == 0) return 0;
            selected = 0;
        } else if (c < d) {
            if (a != c) {
                flag27 = 0;
                flag22 = 0;
                goto classify_later;
            }
classify_three:
            if (a == 0 || d == 0) return 0;
            selected = 3;
            second_value = d;
            first_value = a;
        } else {
            flag27 = 0;
            flag7 = 0;
            if (c == d) {
classify_same_or_ten:
                if (d < a && equal_bd) goto classify_ten;
classify_same:
                if (!(first_value == c && flag7) || c != d || a == 0) return 0;
                selected = 12;
                first_value = a;
            } else {
                flag26 = 0;
classify_seven_or_later:
                if (a != c) {
                    if (b < c && flag26) return 0;
                    flag22 = 1;
                    goto classify_later;
                }
                if (b == 0 || a == 0) return 0;
                selected = 7;
            }
        }
    } else {
        flag7 = c < d;
        flag26 = a == d;
        flag22 = flag7 && flag26;
        if (flag7 && flag26) {
            if (b == c) {
                if (b == 0 || a == 0) return 0;
                selected = 1;
            } else {
                flag27 = a == b;
                if (b == d) {
                    if (a == 0 || c == 0) return 0;
                    selected = 6;
                    second_value = c;
                    first_value = a;
                } else {
                    flag22 = 0;
                    if (b < c) return 0;
classify_eleven_or_same:
                    flag7 = flag27;
                    if (!flag27 || !flag22) goto classify_same;
                    if (b != c || d == 0 || b == 0) return 0;
                    selected = 11;
                    second_value = b;
                    first_value = d;
                }
            }
        } else {
            flag27 = a == b;
            flag8 = flag7 && flag27;
            if (flag7 && flag27) {
                if (b == c) {
                    if (a == 0 || d == 0) return 0;
                    selected = 2;
                    second_value = d;
                    first_value = a;
                } else {
                    flag27 = flag8;
                    if (b != d) goto classify_eleven_or_same;
classify_later:
                    if (a <= d || !equal_bd) goto classify_eleven_or_same;
classify_ten:
                    if (c != d || a == 0 || b == 0) return 0;
                    selected = 10;
                    second_value = b;
                    first_value = a;
                }
            } else {
                if (equal_bd && flag7) {
                    flag27 = flag8;
                    if (a == c) goto classify_three;
                    goto classify_later;
                }
                flag7 = a < b && c == d;
                if (flag7) {
                    flag7 = flag27;
                    if (a != d) goto classify_same_or_ten;
                    if (a == 0 || b == 0) return 0;
                    selected = 4;
                    second_value = b;
                    first_value = a;
                } else {
                    flag8 = d < c;
                    flag22 = flag26 && flag8;
                    if (flag26 && flag8) {
                        if (b == c) {
                            if (a == 0 || b == 0) return 0;
                            selected = 5;
                            second_value = c;
                            first_value = a;
                        } else {
                            if (b != d) {
                                if (c <= b) goto classify_eleven_or_same;
                                if (a == b) return 0;
                                goto classify_same;
                            }
                            if (c == 0 || b == 0) return 0;
                            selected = 9;
                            second_value = b;
                            first_value = c;
                        }
                    } else {
                        if (equal_bd && flag8) goto classify_seven_or_later;
                        flag22 = flag8;
                        if (c <= b || !flag26) goto classify_later;
                        if (c != d || b == 0 || a == 0) return 0;
                        selected = 8;
                    }
                }
            }
        }
    }
    if (border->classes[neighborhood[4]][0] == 0) return 0;
    *first = first_value;
    *second = second_value;
    *pattern = selected;
    return 1;
}

int cg_dungeon_border_candidates(const cg_dungeon_border *border, int first, int second,
                                  size_t pattern, const int **values, size_t *count)
{
    const cg_border_candidates *list;

    if (border == NULL || first < 1 || first > 52 || second < 1 || second > 52 ||
        pattern >= 13 || values == NULL || count == NULL) {
        return 0;
    }
    list = &border->candidates[first - 1][second - 1][pattern];
    *values = list->values;
    *count = list->count;
    return 1;
}

int cg_dungeon_border_choose(const cg_dungeon_border *border, int first, int second,
                              size_t pattern, int original, cg_dungeon_border_random random,
                              void *context, int *result)
{
    const int *values;
    size_t count;
    int upper;
    int index;

    if (random == NULL || result == NULL ||
        !cg_dungeon_border_candidates(border, first, second, pattern, &values, &count)) {
        return 0;
    }
    upper = count == 0 ? 49 : (int)count - 1;
    index = upper == 0 ? 0 : random(context, 0, upper);
    if (index < 0 || index > upper) {
        return 0;
    }
    *result = count == 0 || values[index] == 0 ? original : values[index];
    return 1;
}

int cg_dungeon_border_override(const cg_dungeon_border *border, int first, int second,
                                int values[4])
{
    const cg_border_override *entry;
    int i;

    if (border == NULL || first < 1 || first > 52 || second < 1 || second > 52 ||
        values == NULL) {
        return 0;
    }
    entry = &border->overrides[first - 1][second - 1];
    if (!entry->present) {
        return 0;
    }
    for (i = 0; i < 4; ++i) {
        values[i] = entry->values[i];
    }
    return 1;
}

static int special_contains(const char *rule, int value)
{
    char token[32];
    int offset;

    for (offset = 0; offset < 15; ++offset) {
        snprintf(token, sizeof(token), ",%d,", value - offset);
        if (strstr(rule, token) != NULL) {
            return 1;
        }
    }
    return 0;
}

int cg_dungeon_border_special(const cg_dungeon_border *border, const int neighborhood[9],
                               unsigned int *mask)
{
    static const int neighbors[4] = {1, 3, 5, 7};
    size_t i;
    int j;

    if (border == NULL || neighborhood == NULL || mask == NULL) {
        return -1;
    }
    for (j = 0; j < 9; ++j) {
        if (neighborhood[j] < 0 || neighborhood[j] > 65535) {
            return -1;
        }
    }
    for (i = 0; i < border->special_count; ++i) {
        if (special_contains(border->special[i], neighborhood[4])) {
            *mask = 0;
            for (j = 0; j < 4; ++j) {
                if (special_contains(border->special[i], neighborhood[neighbors[j]])) {
                    *mask |= 1u << j;
                }
            }
            return (int)i;
        }
    }
    return -1;
}

int cg_dungeon_border_apply_special(const cg_dungeon_border *border, int neighborhood[9],
                                    cg_dungeon_border_random random, void *context, int *result)
{
    static const int offsets[16] = {0, 7, 9, 4, 8, 2, 1, 13, 6, 0, 3, 10, 5, 11, 12, 14};
    int values[20];
    unsigned int mask;
    int rule;
    int count = 0;
    int upper;
    int selected;
    const char *p;

    if (border == NULL || neighborhood == NULL || random == NULL || result == NULL) {
        return -1;
    }
    rule = cg_dungeon_border_special(border, neighborhood, &mask);
    if (rule < 0) {
        return 0;
    }
    p = border->special[rule];
    while (count < 20 && (p = strchr(p, ',')) != NULL) {
        values[count++] = atoi(++p);
    }
    upper = count == 20 ? 17 : count - 3;
    selected = upper == 0 ? 0 : random(context, 0, upper);
    if ((upper < 0 && (selected < upper || selected > 0)) ||
        (upper >= 0 && (selected < 0 || selected > upper))) {
        return -1;
    }
    if (mask == 0) {
        *result = neighborhood[4];
        return 1;
    }
    if (selected < 0) {
        return -1;
    }
    if (values[selected] > INT_MAX - offsets[mask]) {
        return -1;
    }
    *result = values[selected] + offsets[mask];
    neighborhood[4] = *result;
    return 1;
}

static int candidate_contains(const cg_dungeon_border *border, int first, int second,
                              size_t pattern, int value)
{
    const cg_border_candidates *list;
    char needle[32];

    if (border == NULL || first < 1 || first > 52 || second < 1 || second > 52 ||
        pattern >= 13) {
        return 0;
    }
    list = &border->candidates[first - 1][second - 1][pattern];
    snprintf(needle, sizeof(needle), "%d", value);
    return list->text != NULL && strstr(list->text, needle) != NULL;
}

int cg_dungeon_border_try_transform(const cg_dungeon_border *border, int neighborhood[9],
                                     cg_dungeon_border_random random, void *context, int *result)
{
    int special;
    int first;
    int second;
    int override[4];
    int i;
    size_t pattern;

    if (border == NULL || neighborhood == NULL || random == NULL || result == NULL) {
        return -1;
    }
    for (i = 0; i < 9; ++i) {
        if (neighborhood[i] < 0 || neighborhood[i] > 65535) {
            return -1;
        }
    }
    special = cg_dungeon_border_apply_special(border, neighborhood, random, context, result);
    if (special != 0) {
        return special;
    }
    if (border->classes[neighborhood[4]][0] == 0) {
        *result = neighborhood[4];
        return 1;
    }
    if (!cg_dungeon_border_pattern(border, neighborhood, &first, &second, &pattern)) {
        *result = neighborhood[4];
        return 1;
    }
    if (pattern == 6 && cg_dungeon_border_override(border, first, second, override)) {
        const int *bottom = border->classes[neighborhood[7]];
        const int *right = border->classes[neighborhood[5]];
        int matches = bottom[3] != first && bottom[3] == right[1] &&
                      bottom[3] != bottom[2] && bottom[2] == right[2] &&
                      bottom[2] == right[3];

        if (!matches && neighborhood[7] == override[3]) {
            matches = candidate_contains(border, second, first, 2, neighborhood[5]) ||
                      candidate_contains(border, second, first, 3, neighborhood[5]) ||
                      candidate_contains(border, second, first, 10, neighborhood[5]);
        }
        if (matches && override[0] > 0) {
            *result = override[1];
            return 1;
        }
    }
    if ((pattern == 1 || pattern == 7 || pattern == 11) &&
        cg_dungeon_border_override(border, second, first, override)) {
        const int *left = border->classes[neighborhood[3]];
        const int *right = border->classes[neighborhood[5]];
        const int *top = border->classes[neighborhood[1]];
        const int *bottom = border->classes[neighborhood[7]];
        int matches = 0;

        if (pattern == 1) {
            matches = left[3] != first && left[3] == right[2] &&
                      left[0] == right[0] && left[3] != left[0] &&
                      right[0] == right[1] && right[0] == right[3];
            if (!matches && neighborhood[3] == override[1]) {
                matches = candidate_contains(border, first, second, 2, neighborhood[5]);
            }
            if (matches && override[0] > 0) {
                *result = override[3];
                return 1;
            }
        } else if (pattern == 7) {
            matches = bottom[3] != first && bottom[3] == top[0] &&
                      bottom[2] == top[2] && bottom[3] != bottom[2] &&
                      bottom[2] == top[1] && bottom[2] == top[3];
            if (!matches && neighborhood[7] == override[0]) {
                matches = candidate_contains(border, first, second, 6, neighborhood[1]);
            }
            if (matches && override[0] > 0) {
                *result = override[2];
                return 1;
            }
        } else {
            matches = left[3] != second && left[3] == top[1] &&
                      left[3] != left[0] && left[0] == top[0] &&
                      left[0] == top[3];
            if (!matches && neighborhood[1] == override[2]) {
                matches = candidate_contains(border, second, first, 6, neighborhood[3]) ||
                          candidate_contains(border, second, first, 5, neighborhood[3]) ||
                          candidate_contains(border, second, first, 10, neighborhood[3]);
            }
            if (matches && override[0] > 0) {
                *result = override[0];
                return 1;
            }
        }
    }
    if (!cg_dungeon_border_choose(border, first, second, pattern, neighborhood[4],
                                  random, context, result)) {
        return -1;
    }
    return 1;
}

int cg_dungeon_border_rule(void *context, int neighborhood[9], int *result)
{
    const cg_dungeon_border_rule_context *rule = context;

    if (rule == NULL) {
        return -1;
    }
    return cg_dungeon_border_try_transform(rule->border, neighborhood, rule->random,
                                            rule->random_context, result);
}
