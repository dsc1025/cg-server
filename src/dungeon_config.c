#include "dungeon_config.h"
#include "resource_text.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int cg_dungeon_template_choose(const cg_dungeon_config *config, cg_dungeon_random *random,
                                 cg_dungeon_template *out)
{
    static const cg_dungeon_template templates[3][2] = {
        {{0, 15101, 53, 48}, {0, 15102, 103, 93}},
        {{1, 15201, 97, 37}, {0}},
        {{2, 15301, 30, 53}, {0}}
    };
    int family = 0;
    int index;

    if (config == NULL || random == NULL || out == NULL ||
        random->state == 0 || random->state >= 2147483647u) return 0;
    if (config->fields[95] == 4) {
        if (!cg_dungeon_random_range(random, 0, 2, &family)) return 0;
    } else if (config->fields[95] == 6) {
        family = 1;
    } else if (config->fields[95] == 7) {
        family = 2;
    }
    if (!cg_dungeon_random_range(random, 0, family == 0 ? 1 : 0, &index)) return 0;
    *out = templates[family][index];
    return 1;
}

int cg_dungeon_template_argument(const cg_dungeon_template *selected, int floor,
                                   int outside_floor, int outside_x, int outside_y,
                                   char argument[128])
{
    if (selected == NULL || argument == NULL || selected->family < 0 ||
        selected->family > 2 || floor < 1) return 0;
    snprintf(argument, 128, "1,%d,%d,%d|1,%d,1,1|0,%d,%d,%d|%d|", floor,
             selected->x, selected->y, floor, outside_floor, outside_x, outside_y,
             selected->family);
    return 1;
}

int cg_dungeon_config_name(const cg_dungeon_config *config,
                             const unsigned char base_name[64], int floor_number,
                             size_t capacity, unsigned char name[64])
{
    char pending[64] = {0};
    int result;

    if (config == NULL || base_name == NULL || name == NULL ||
        capacity == 0 || capacity > sizeof(pending) ||
        memchr(base_name, '\0', 64) == NULL) return 0;
    if (config->fields[35] == 0) {
        result = snprintf(pending, capacity, "%s|%d", (const char *)base_name,
                            config->fields[115]);
    } else {
        if (memchr(config->text[1], '\0', sizeof(config->text[1])) == NULL ||
            memchr(config->text[2], '\0', sizeof(config->text[2])) == NULL) return 0;
        result = snprintf(pending, capacity, "%s%s%d%s|%d", (const char *)base_name,
                            config->text[1], floor_number, config->text[2],
                            config->fields[115]);
    }
    if (result < 0) return 0;
    memcpy(name, pending, sizeof(pending));
    return 1;
}

static int choose_position(const cg_dungeon_config *config, size_t field,
                             cg_dungeon_random *random, const cg_map_registry *registry,
                             cg_dungeon_position_check check, void *context, int position[2])
{
    unsigned int group = (unsigned int)config->fields[field];
    int floor = config->fields[field + 1];
    int attempt;
    int available;
    int contained;
    int x;
    int y;

    for (attempt = 0; attempt < 100; ++attempt) {
        if (!cg_dungeon_random_range(random, config->fields[field + 2],
                                      config->fields[field + 4], &x) ||
            !cg_dungeon_random_range(random, config->fields[field + 3],
                                      config->fields[field + 5], &y)) return -1;
        if (!cg_map_registry_lock(registry)) return -1;
        available = check(context, group, floor, x, y) == 1;
        contained = available && cg_map_registry_contains(registry, group, floor, x, y);
        cg_map_registry_unlock(registry);
        if (!available) continue;
        if (!contained) return 0;
        position[0] = x;
        position[1] = y;
        return 1;
    }
    return 0;
}

int cg_dungeon_config_positions(const cg_dungeon_config *config, cg_dungeon_random *random,
                                  const cg_map_registry *registry,
                                  cg_dungeon_position_check check, void *context,
                                  int positions[4])
{
    int pending[4] = {0};
    int result;

    if (config == NULL || random == NULL || random->state == 0 ||
        random->state >= 2147483647u || registry == NULL || check == NULL ||
        positions == NULL) return -1;
    result = choose_position(config, 5, random, registry, check, context, pending);
    if (result != 1) return result;
    if (config->fields[12] != 0) {
        result = choose_position(config, 11, random, registry, check, context, pending + 2);
        if (result != 1) return result;
    }
    memcpy(positions, pending, sizeof(pending));
    return 1;
}

int cg_dungeon_config_special_floors(const cg_dungeon_config *config,
                                      cg_dungeon_random *random, int floor_count,
                                      int floors[9])
{
    int pending[9];
    int roll;
    size_t i;

    if (config == NULL || random == NULL || random->state == 0 ||
        random->state >= 2147483647u || floor_count <= 0 || floors == NULL) return 0;
    if (!cg_dungeon_random_range(random, 1, floor_count, &pending[0])) return 0;
    for (i = 0; i < 8; ++i) {
        pending[i + 1] = -1;
        if (config->fields[98 + i * 2] <= 0) continue;
        if (!cg_dungeon_random_range(random, 1, 100, &roll)) return 0;
        if (roll > config->fields[99 + i * 2]) continue;
        if (!cg_dungeon_random_range(random, 1, floor_count, &pending[i + 1])) return 0;
    }
    memcpy(floors, pending, sizeof(pending));
    return 1;
}

int cg_dungeon_config_prepare(const cg_dungeon_config *config, const cg_map_tiles *tiles,
                                cg_dungeon_random *random, const cg_map_registry *registry,
                                cg_dungeon_position_check check, void *context,
                                cg_dungeon_plan *out)
{
    static const size_t wall_fields[3] = {22, 24, 26};
    cg_dungeon_plan pending = {0};
    size_t i;

    if (config == NULL || tiles == NULL || random == NULL || random->state == 0 ||
        random->state >= 2147483647u || registry == NULL || check == NULL || out == NULL) {
        return 0;
    }
    if (!cg_dungeon_config_decorations(config, tiles, pending.decorations, pending.groups,
                                        pending.forced_remaining, &pending.group_count)) return 0;
    if (!cg_dungeon_random_range(random, config->fields[36], config->fields[37],
                                   &pending.floor_count) || pending.floor_count <= 0) return 0;
    if (cg_dungeon_config_positions(config, random, registry, check, context,
                                      pending.positions) != 1) return 0;
    for (i = 0; i < 3; ++i) {
        int id = config->fields[wall_fields[i]];
        int width = 0;
        int height = 0;

        if (id > 200000) id -= 200000;
        if (id < 0 || id >= UINT16_MAX) return 0;
        cg_map_tiles_get(tiles, (uint16_t)id, 0, &width);
        cg_map_tiles_get(tiles, (uint16_t)id, 1, &height);
        if (width != height || width > INT_MAX - 4) return 0;
    }
    if (!cg_dungeon_config_special_floors(config, random, pending.floor_count,
                                           pending.special_floors)) return 0;
    *out = pending;
    return 1;
}

static int valid_tiles(const cg_dungeon_config *entry, const cg_map_tiles *tiles)
{
    static const size_t fields[] = {19, 20, 22, 23, 24, 25, 26, 33, 34, 21};
    size_t i;

    for (i = 0; i < sizeof(fields) / sizeof(fields[0]); ++i) {
        int id = entry->fields[fields[i]];
        int value;

        if (id > 200000) {
            id -= 200000;
        }
        if (id < 0 || id >= UINT16_MAX ||
            !cg_map_tiles_get(tiles, (uint16_t)id, 0, &value)) {
            return 0;
        }
    }
    return 1;
}

cg_map_result cg_dungeon_config_load(const char *path, const cg_map_tiles *tiles,
                                     cg_dungeon_config_table **out)
{
    char line[1024];
    char converted[sizeof(line)];
    cg_dungeon_config pending = {0};
    cg_dungeon_config_table *table;
    size_t capacity = 0;
    size_t line_number = 0;
    cg_map_result result;
    iconv_t converter;
    FILE *file;

    if (path == NULL || tiles == NULL || out == NULL) {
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
    while (fgets(line, sizeof(line), file) != NULL) {
        char *field;
        size_t i;

        ++line_number;
        if (line[0] == '#' || line[0] == '\n') {
            continue;
        }
        if (converter != (iconv_t)-1 &&
            !cg_resource_text_convert(converter, line, converted, sizeof(converted))) {
            fprintf(stderr, "%s:%zu: dungeon config row cannot be converted to CP950\n", path, line_number);
            result = CG_MAP_INVALID_FORMAT;
            goto failed;
        }
        field = converter == (iconv_t)-1 ? line : converted;
        field[strcspn(field, "\r\n")] = '\0';
        for (i = 0; i < 119 && field != NULL; ++i) {
            char *next = strchr(field, '\t');

            if (next != NULL) {
                *next++ = '\0';
            }
            if (i < 3) {
                size_t length = strlen(field);
                size_t pos = 0;

                if (next != NULL || length >= sizeof(pending.text[i])) {
                    while (pos < length && pos < sizeof(pending.text[i]) - 1) {
                        if ((unsigned char)field[pos] >= 0x80) {
                            if (pos + 1 >= length || pos + 1 >= sizeof(pending.text[i]) - 1) {
                                break;
                            }
                            pos += 2;
                        } else {
                            ++pos;
                        }
                    }
                    length = pos;
                }
                memcpy(pending.text[i], field, length);
                pending.text[i][length] = '\0';
            } else {
                pending.fields[i - 3] = atoi(field);
            }
            field = next;
        }
        if (i < 119 || !valid_tiles(&pending, tiles)) {
            continue;
        }
        if (table->count == capacity) {
            cg_dungeon_config *entries;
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
        table->entries[table->count++] = pending;
        memset(&pending, 0, sizeof(pending));
    }
    if (ferror(file)) {
        result = CG_MAP_IO_ERROR;
        goto failed;
    }
    if (converter != (iconv_t)-1) iconv_close(converter);
    fclose(file);
    if (table->count == 0) {
        cg_dungeon_config_free(table);
        return CG_MAP_INVALID_FORMAT;
    }
    *out = table;
    return CG_MAP_OK;

failed:
    if (converter != (iconv_t)-1) iconv_close(converter);
    fclose(file);
    cg_dungeon_config_free(table);
    return result;
}

void cg_dungeon_config_free(cg_dungeon_config_table *table)
{
    if (table != NULL) {
        free(table->entries);
        free(table);
    }
}

const cg_dungeon_config *cg_dungeon_config_find(const cg_dungeon_config_table *table,
                                                int id)
{
    size_t i;

    if (table == NULL) {
        return NULL;
    }
    for (i = 0; i < table->count; ++i) {
        if (table->entries[i].fields[0] == id) {
            return &table->entries[i];
        }
    }
    return NULL;
}

int cg_dungeon_config_floor(const cg_dungeon_config *config, cg_dungeon_random *random,
                             cg_dungeon_floor_context *context, int *width, int *height,
                             int *min_room_width, int *max_room_width,
                             int *min_room_height, int *max_room_height)
{
    static const size_t fields[8] = {19, 20, 21, 22, 23, 24, 25, 26};
    static const size_t square_walls[3] = {3, 5, 7};
    int tile[8];
    int min_width;
    int max_width;
    int min_height;
    int max_height;
    int minimum;
    int largest_wall = 0;
    size_t i;

    if (config == NULL || random == NULL || random->state == 0 ||
        random->state >= 2147483647u || context == NULL || context->tiles == NULL ||
        width == NULL || height == NULL ||
        min_room_width == NULL || max_room_width == NULL ||
        min_room_height == NULL || max_room_height == NULL) {
        return 0;
    }
    for (i = 0; i < 8; ++i) {
        tile[i] = config->fields[fields[i]];
        if (tile[i] > 200000) tile[i] -= 200000;
        if (tile[i] < 0 || tile[i] >= UINT16_MAX) return 0;
    }
    for (i = 0; i < 3; ++i) {
        int wall_width = 0;
        int wall_height = 0;
        int id = tile[square_walls[i]];

        cg_map_tiles_get(context->tiles, (uint16_t)id, 0, &wall_width);
        cg_map_tiles_get(context->tiles, (uint16_t)id, 1, &wall_height);
        if (wall_width != wall_height || wall_width > INT_MAX - 4) return 0;
        if (i == 0 || largest_wall < wall_width) largest_wall = wall_width;
    }
    min_width = config->fields[42] < config->fields[43] ? config->fields[42] : config->fields[43];
    max_width = config->fields[42] > config->fields[43] ? config->fields[42] : config->fields[43];
    min_height = config->fields[44] < config->fields[45] ? config->fields[44] : config->fields[45];
    max_height = config->fields[44] > config->fields[45] ? config->fields[44] : config->fields[45];
    minimum = tile[7] == 0 ? 8 : 5;
    if (min_width < minimum) min_width = minimum;
    if (min_height < minimum) min_height = minimum;
    if (!cg_dungeon_random_range(random, config->fields[38], config->fields[39], width) ||
        !cg_dungeon_random_range(random, config->fields[40], config->fields[41], height)) {
        return 0;
    }
    context->random = random;
    context->room_ground = (uint16_t)tile[0];
    context->background_ground = (uint16_t)tile[1];
    context->background_object = (uint16_t)tile[2];
    context->margin_y_tile = tile[3];
    context->margin_x_tile = tile[5];
    context->walls[0] = (uint16_t)tile[3];
    context->walls[1] = (uint16_t)tile[5];
    context->walls[2] = (uint16_t)tile[4];
    context->walls[3] = (uint16_t)tile[6];
    context->special_wall = tile[7];
    context->boundary_variation = config->fields[53];
    context->border_minimum = largest_wall + 4;
    if (tile[7] == 0 && context->border_minimum < 8) context->border_minimum = 8;
    *min_room_width = min_width;
    *max_room_width = max_width;
    *min_room_height = min_height;
    *max_room_height = max_height;
    return 1;
}

int cg_dungeon_config_encounter(const cg_dungeon_config *config, int floor_index,
                                 int floor_count, int *value1, int *value2)
{
    int64_t difference;
    int64_t level;
    float increment;
    float position;
    int rounded;

    if (config == NULL || value1 == NULL || value2 == NULL || floor_count <= 0 ||
        floor_index < 0 || floor_index >= floor_count) return 0;
    difference = (int64_t)config->fields[48] - config->fields[47];
    if (difference < INT_MIN || difference > INT_MAX) return 0;
    increment = (float)(int)difference / (float)floor_count;
    if ((double)increment < (double)INT_MIN ||
        (double)increment >= (double)INT_MAX + 1.0) return 0;
    level = config->fields[47];
    if (increment != 0.0f) {
        position = (float)floor_index * increment;
        if ((double)position < (double)INT_MIN ||
            (double)position >= (double)INT_MAX + 1.0) return 0;
        rounded = (int)position;
        if ((float)rounded < position) {
            position += 1.0f;
            if ((double)position >= (double)INT_MAX + 1.0) return 0;
            rounded = (int)position;
        }
        level += (int64_t)rounded - 1;
    }
    if (level < INT_MIN || level > INT_MAX) return 0;
    *value1 = level == 0 ? 1 : (int)level;
    *value2 = (int)increment;
    return 1;
}

int cg_dungeon_config_decorations(const cg_dungeon_config *config, const cg_map_tiles *tiles,
                                   cg_dungeon_decoration decorations[10],
                                   cg_dungeon_decoration_group groups[10],
                                   int forced_remaining[10], size_t *group_count)
{
    int keys[10] = {0};
    size_t count = 0;
    size_t i;

    if (config == NULL || tiles == NULL || decorations == NULL || groups == NULL ||
        forced_remaining == NULL || group_count == NULL) {
        return 0;
    }
    memset(decorations, 0, 10 * sizeof(*decorations));
    memset(groups, 0, 10 * sizeof(*groups));
    memset(forced_remaining, 0, 10 * sizeof(*forced_remaining));
    for (i = 0; i < 10; ++i) {
        int image = config->fields[54 + i * 4];
        int key = 0;
        int weight = 0;
        size_t group;

        if (image > 200000) image -= 200000;
        decorations[i].image = image;
        if (image < 100000) {
            decorations[i].ground_mode =
                !((image >= 10000 && image < 20000) ||
                  (image >= 30000 && image < 40000) || image < 1000);
            decorations[i].amount = config->fields[56 + i * 4];
            key = config->fields[57 + i * 4];
            weight = config->fields[55 + i * 4];
            if (image >= 0 && image < UINT16_MAX) {
                cg_map_tiles_get(tiles, (uint16_t)image, 0, &decorations[i].width);
                cg_map_tiles_get(tiles, (uint16_t)image, 1, &decorations[i].height);
                cg_map_tiles_get(tiles, (uint16_t)image, 2, &decorations[i].surroundings);
            }
        }
        if (image <= 0) continue;
        for (group = 0; group < count; ++group) {
            if (key > 0 && keys[group] == key) break;
        }
        if (group == count) {
            keys[count] = key;
            ++count;
        }
        groups[group].decorations[groups[group].count++] = (int)i;
        if (groups[group].weight < weight) groups[group].weight = weight;
    }
    for (i = 0; i < count; ++i) {
        if (groups[i].weight > 100) {
            forced_remaining[i] = groups[i].weight - 100;
            groups[i].weight = 0;
        }
    }
    *group_count = count;
    return 1;
}

static int decoration_threshold(int remaining, int floor_count)
{
    uint32_t product = (uint32_t)remaining * 100u;
    int value = product <= INT32_MAX ? (int)product : -1 - (int)(UINT32_MAX - product);

    return value / floor_count;
}

int cg_dungeon_distribute_decorations(cg_dungeon_random *random,
                                      cg_dungeon_decoration_group *groups,
                                      int *forced_remaining, size_t group_count,
                                      int floor_index, int floor_count)
{
    size_t i;

    if (random == NULL || random->state == 0 || random->state >= 2147483647u ||
        groups == NULL || forced_remaining == NULL || group_count > 10 ||
        floor_count <= 0 || floor_index < 0 || floor_index >= floor_count) {
        return 0;
    }
    for (i = 0; i < group_count; ++i) {
        int roll;

        groups[i].forced = 0;
        if (forced_remaining[i] <= 0) continue;
        if (floor_index == floor_count - 1) {
            groups[i].forced = forced_remaining[i];
            forced_remaining[i] = 0;
            continue;
        }
        cg_dungeon_random_range(random, 1, 100, &roll);
        if (roll >= decoration_threshold(forced_remaining[i], floor_count)) continue;
        ++groups[i].forced;
        --forced_remaining[i];
        do {
            cg_dungeon_random_range(random, 1, 100, &roll);
            if (decoration_threshold(forced_remaining[i], floor_count) <= roll) break;
            ++groups[i].forced;
            --forced_remaining[i];
        } while (forced_remaining[i] > 0);
    }
    return 1;
}

int cg_dungeon_runtime_contains(void *context, int first, int second)
{
    const cg_dungeon_runtime_table *table = context;
    size_t i;

    if (table == NULL || table->entries == NULL) {
        return 0;
    }
    for (i = 0; i < table->count; ++i) {
        const cg_dungeon_runtime_entry *entry = &table->entries[i];

        if (entry->active != 0 && entry->first == first && entry->second == second) {
            return 1;
        }
    }
    return 0;
}

int cg_dungeon_sequence_reserve(const cg_dungeon_runtime_table *runtime,
                                  int32_t *counter, int *sequence)
{
    uint32_t value;
    int candidate;
    size_t i;

    if (runtime == NULL || counter == NULL || sequence == NULL ||
        (runtime->count != 0 && runtime->entries == NULL)) return -1;
    value = (uint32_t)*counter + 1u;
    candidate = value <= INT32_MAX ? (int)value : -1 - (int)(UINT32_MAX - value);
    for (i = 0; i < runtime->count; ++i) {
        if (runtime->entries[i].active != 0 && runtime->entries[i].second == candidate) {
            return 0;
        }
    }
    *counter = candidate;
    *sequence = candidate;
    return 1;
}

int cg_dungeon_runtime_register(cg_dungeon_runtime_entry *entries, size_t count,
                                const cg_dungeon_runtime_entry *entry)
{
    cg_dungeon_runtime_entry value;
    size_t length = 0;
    size_t i;

    if (entries == NULL || entry == NULL || (unsigned int)entry->fields[2] > 89999) {
        return 0;
    }
    value = *entry;
    value.active = 1;
    value.fields[6] = 0;
    while (length < sizeof(value.text) - 1 && value.text[length] != '\0') {
        size_t width = (unsigned char)value.text[length] >= 0x80 ? 2 : 1;

        if (width > sizeof(value.text) - 1 - length) break;
        if (width == 2 && value.text[length + 1] == '\0') {
            ++length;
            break;
        }
        length += width;
    }
    value.text[length] = '\0';
    for (i = 0; i < count; ++i) {
        if (entries[i].active == 0) {
            entries[i] = value;
            return 1;
        }
    }
    return 0;
}

static int register_generation_result(cg_dungeon_runtime_entry *entries, size_t count,
                                        const cg_dungeon_config *config, int config_id,
                                        const int positions[2], const char *name, int sequence,
                                        int32_t now, int failed)
{
    cg_dungeon_runtime_entry entry = {0};
    uint32_t deadline = 0;
    size_t i;

    if (entries == NULL || config == NULL || positions == NULL || name == NULL) return 0;
    if (failed) deadline = (uint32_t)now + 1u;
    else if (config->fields[4] != 0) {
        deadline = (uint32_t)now + (uint32_t)config->fields[4];
    }
    entry.first = config_id;
    entry.second = sequence;
    entry.fields[0] = deadline <= INT32_MAX ? (int)deadline :
                        -1 - (int)(UINT32_MAX - deadline);
    entry.fields[1] = config->fields[5];
    entry.fields[2] = config->fields[6];
    entry.fields[3] = positions[0];
    entry.fields[4] = positions[1];
    entry.fields[5] = config->fields[114];
    for (i = 0; i < sizeof(entry.text); ++i) {
        entry.text[i] = name[i];
        if (name[i] == '\0') break;
    }
    return cg_dungeon_runtime_register(entries, count, &entry);
}

int cg_dungeon_runtime_register_result(cg_dungeon_runtime_entry *entries, size_t count,
                                         const cg_dungeon_config *config,
                                         const cg_dungeon_plan *plan, int sequence,
                                         int32_t now, int failed)
{
    if (config == NULL || plan == NULL) return 0;
    return register_generation_result(entries, count, config, config->fields[0],
                                         plan->positions, config->text[0], sequence, now, failed);
}

int cg_dungeon_runtime_register_template(cg_dungeon_runtime_entry *entries, size_t count,
                                           const cg_dungeon_config *config, int sequence,
                                           int outside_x, int outside_y, const char *name,
                                           int32_t now, int failed)
{
    int positions[2] = {outside_x, outside_y};

    return register_generation_result(entries, count, config, 0, positions, name,
                                         sequence, now, failed);
}

unsigned int cg_dungeon_runtime_tick(cg_dungeon_runtime_entry *entry, int32_t now)
{
    int64_t warning_limit = (int64_t)now + 179;
    unsigned int actions = 0;

    if (entry == NULL || entry->active == 0 || entry->fields[0] == 0) return 0;
    if (warning_limit > INT32_MAX) warning_limit -= INT64_C(4294967296);
    if (entry->fields[0] <= warning_limit && (entry->fields[6] & 1) == 0) {
        entry->fields[6] |= 1;
        actions |= CG_DUNGEON_RUNTIME_WARNING;
    }
    if (entry->fields[0] < now) actions |= CG_DUNGEON_RUNTIME_EXPIRED;
    return actions;
}

int cg_dungeon_queue_enqueue(int *queue, size_t count, int config_id)
{
    size_t i;

    if (queue == NULL) return 0;
    for (i = 0; i < count; ++i) {
        if (queue[i] == -1) {
            queue[i] = config_id;
            return 1;
        }
    }
    return 0;
}

int cg_dungeon_queue_select(const int *queue, size_t count, size_t cursor,
                              int other_config_id, size_t *index)
{
    size_t i;
    size_t position = cursor;

    if (queue == NULL || index == NULL || count == 0 || cursor >= count) return 0;
    for (i = 0; i < count; ++i) {
        if (queue[position] >= 0 && queue[position] != other_config_id) {
            *index = position;
            return 1;
        }
        if (++position == count) position = 0;
    }
    return 0;
}

int cg_dungeon_queue_finish(int *queue, size_t count, size_t index,
                              int config_id, size_t *cursor)
{
    if (queue == NULL || cursor == NULL || index >= count ||
        config_id < 0 || queue[index] != config_id) return 0;
    queue[index] = -1;
    *cursor = index == count - 1 ? 0 : index + 1;
    return 1;
}

int cg_dungeon_queue_claim(const int *queue, size_t count, size_t cursor,
                              int *current_config_id, int other_config_id, size_t *index)
{
    if (queue == NULL || current_config_id == NULL || index == NULL ||
        *current_config_id != -1 || (count != 0 && cursor >= count)) return -1;
    if (!cg_dungeon_queue_select(queue, count, cursor, other_config_id, index)) return 0;
    *current_config_id = queue[*index];
    return 1;
}

int cg_dungeon_queue_complete(int *queue, size_t count, size_t index,
                                 int *current_config_id, size_t *cursor)
{
    int id;

    if (current_config_id == NULL || *current_config_id < 0) return 0;
    id = *current_config_id;
    *current_config_id = -1;
    return cg_dungeon_queue_finish(queue, count, index, id, cursor);
}

int cg_dungeon_queue_process(int *queue, size_t count, size_t *cursor,
                               int *current_config_id, int other_config_id,
                               const cg_dungeon_config_table *configs,
                               int (*generate)(void *user, const cg_dungeon_config *config),
                               void *user, int *generated)
{
    const cg_dungeon_config *config;
    size_t index;
    int id;
    int claimed;

    if (queue == NULL || cursor == NULL || current_config_id == NULL || configs == NULL ||
        generate == NULL || generated == NULL || *current_config_id != -1 ||
        (configs->count != 0 && configs->entries == NULL) ||
        (count != 0 && *cursor >= count)) return -1;
    *generated = 0;
    claimed = cg_dungeon_queue_claim(queue, count, *cursor, current_config_id, other_config_id, &index);
    if (claimed != 1) return claimed;
    id = *current_config_id;
    config = cg_dungeon_config_find(configs, id);
    *generated = config == NULL ? -1 : generate(user, config);
    if (!cg_dungeon_queue_complete(queue, count, index, current_config_id, cursor)) return -1;
    return 1;
}

int cg_dungeon_config_schedule(const cg_dungeon_config *config, const cg_make_times *times,
                                 const struct tm *local_time,
                                 const cg_dungeon_runtime_table *runtime,
                                 int *queue, size_t queue_count)
{
    size_t existing = 0;
    size_t limit;
    size_t i;
    int schedule;

    if (config == NULL || times == NULL || local_time == NULL || runtime == NULL ||
        queue == NULL || (times->count != 0 && times->entries == NULL) ||
        (runtime->count != 0 && runtime->entries == NULL) ||
        config->fields[1] != 0 || config->fields[17] <= 0) return 0;
    schedule = cg_make_times_find_index(times, config->fields[2]);
    if (schedule < 0 || !cg_make_time_matches(&times->entries[schedule], local_time)) return 0;
    limit = (size_t)config->fields[17];
    for (i = 0; i < runtime->count; ++i) {
        const cg_dungeon_runtime_entry *entry = &runtime->entries[i];

        if (entry->active != 0 && entry->first == config->fields[0] &&
            ++existing >= limit) return 0;
    }
    for (i = 0; i < queue_count; ++i) {
        if (queue[i] == config->fields[0] && ++existing >= limit) return 0;
    }
    return cg_dungeon_queue_enqueue(queue, queue_count, config->fields[0]);
}
