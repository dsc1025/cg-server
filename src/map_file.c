#include "map_file.h"
#include "resource_text.h"
#include "utf8.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int read_bytes(FILE *file, void *data, size_t size)
{
    return fread(data, 1, size, file) == size;
}

static uint16_t decode_u16(const unsigned char *bytes)
{
    return (uint16_t)(((uint16_t)bytes[0] << 8) | bytes[1]);
}

static uint32_t decode_u32(const unsigned char *bytes)
{
    return ((uint32_t)bytes[0] << 24) | ((uint32_t)bytes[1] << 16) |
           ((uint32_t)bytes[2] << 8) | bytes[3];
}

static int read_layer(FILE *file, uint16_t *layer, size_t count)
{
    unsigned char bytes[2];
    size_t i;

    for (i = 0; i < count; ++i) {
        if (!read_bytes(file, bytes, sizeof(bytes))) {
            return 0;
        }
        layer[i] = decode_u16(bytes);
    }
    return 1;
}

static int write_u16(FILE *file, uint16_t value)
{
    unsigned char bytes[2];

    bytes[0] = (unsigned char)(value >> 8);
    bytes[1] = (unsigned char)value;
    return fwrite(bytes, 1, sizeof(bytes), file) == sizeof(bytes);
}

static int write_layer(FILE *file, const uint16_t *layer, size_t count)
{
    size_t i;

    for (i = 0; i < count; ++i) {
        if (!write_u16(file, layer[i])) {
            return 0;
        }
    }
    return 1;
}

cg_map_result cg_map_file_read_region(const cg_map_file *map,
                                      const cg_map_rectangle *requested,
                                      uint16_t *tiles, uint16_t *objects,
                                      uint16_t *information, size_t capacity,
                                      cg_map_rectangle *clipped)
{
    cg_map_rectangle region = {0};
    int64_t right;
    int64_t bottom;
    size_t row;
    size_t width;

    if (map == NULL || requested == NULL || clipped == NULL ||
        tiles == NULL || objects == NULL || information == NULL ||
        map->tiles == NULL || map->objects == NULL ||
        map->width == 0 || map->height == 0 ||
        map->cell_count != (size_t)map->width * map->height ||
        (map->extended && map->collision == NULL) ||
        requested->width < 0 || requested->width > 45 ||
        requested->height < 0 || requested->height > 45) return CG_MAP_INVALID_ARGUMENT;
    right = (int64_t)requested->x + requested->width;
    bottom = (int64_t)requested->y + requested->height;
    if (requested->x >= map->width || requested->y >= map->height ||
        right <= 0 || bottom <= 0) {
        *clipped = region;
        return CG_MAP_OK;
    }
    region.x = requested->x < 0 ? 0 : requested->x;
    region.y = requested->y < 0 ? 0 : requested->y;
    region.width = (int)(right > map->width ? map->width : right) - region.x;
    region.height = (int)(bottom > map->height ? map->height : bottom) - region.y;
    width = (size_t)region.width;
    if (capacity < width * (size_t)region.height) return CG_MAP_INVALID_ARGUMENT;
    for (row = 0; row < (size_t)region.height; ++row) {
        size_t source = ((size_t)region.y + row) * map->width + (size_t)region.x;
        size_t destination = row * width;

        memcpy(tiles + destination, map->tiles + source, width * sizeof(*tiles));
        memcpy(objects + destination, map->objects + source, width * sizeof(*objects));
        if (map->extended) {
            memcpy(information + destination, map->collision + source,
                   width * sizeof(*information));
        } else {
            memset(information + destination, 0, width * sizeof(*information));
        }
    }
    *clipped = region;
    return CG_MAP_OK;
}

cg_map_result cg_map_file_apply_walk_overrides(const cg_map_file *map,
                                               const cg_map_rectangle *region,
                                               uint16_t *information, size_t capacity,
                                               size_t *written)
{
    size_t count = 0;
    int x;
    int y;

    if (map == NULL || region == NULL || information == NULL || written == NULL ||
        region->x < 0 || region->y < 0 || region->width < 0 || region->height < 0 ||
        (int64_t)region->x + region->width > map->width ||
        (int64_t)region->y + region->height > map->height ||
        capacity < (size_t)region->width * (size_t)region->height ||
        map->walk_override_count > map->walk_override_capacity ||
        (map->walk_override_capacity != 0 && map->walk_overrides == NULL)) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    if (map->walk_override_capacity == 0) {
        *written = (size_t)region->width * (size_t)region->height;
        return CG_MAP_OK;
    }
    for (y = region->y; y < region->y + region->height; ++y) {
        for (x = region->x; x < region->x + region->width; ++x) {
            size_t cell = (size_t)y * map->width + (size_t)x;
            size_t i;
            int value = -2;

            for (i = 0; i < map->walk_override_count; ++i) {
                if (map->walk_overrides[i].cell == cell) {
                    value = map->walk_overrides[i].value;
                    break;
                }
            }
            if (value == 0) continue;
            if (value > 0) information[count] &= (uint16_t)~0x0100u;
            else information[count] |= 0xc100u;
            ++count;
        }
    }
    *written = count;
    return CG_MAP_OK;
}

cg_map_result cg_map_layer_checksum(const uint16_t *layer, size_t count,
                                    uint16_t *checksum)
{
    uint16_t crc = 0;
    size_t i;

    if (checksum == NULL || count > 729 || (count != 0 && layer == NULL)) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    for (i = 0; i < 1458; ++i) {
        unsigned int byte = i / 2 < count ?
                            (unsigned int)(layer[i / 2] >> ((i & 1) * 8)) & 0xffu : 0;
        unsigned int bit;

        byte = ((byte & 0x55u) << 1) | ((byte >> 1) & 0x55u);
        byte = ((byte & 0x33u) << 2) | ((byte >> 2) & 0x33u);
        byte = ((byte & 0x0fu) << 4) | ((byte >> 4) & 0x0fu);
        for (bit = 0; bit < 8; ++bit) {
            crc = (uint16_t)((crc << 1) ^ ((crc & 0x8000u) ? 0x1021u : 0));
        }
        crc ^= (uint16_t)byte;
    }
    *checksum = crc;
    return CG_MAP_OK;
}

cg_map_result cg_map_file_set_cell(cg_map_file *map, int x, int y,
                                   int tile, int object)
{
    size_t cell;

    if (map == NULL || x < 0 || y < 0 || x >= map->width || y >= map->height ||
        map->cell_count != (size_t)map->width * map->height ||
        (tile != -1 && map->tiles == NULL) ||
        (object != -1 && map->objects == NULL)) return CG_MAP_INVALID_ARGUMENT;
    cell = (size_t)y * map->width + (size_t)x;
    if (tile != -1) map->tiles[cell] = (uint16_t)tile;
    if (object != -1) map->objects[cell] = (uint16_t)object;
    return CG_MAP_OK;
}

int cg_map_file_dungeon_tail(const cg_map_file *map, uint16_t *dungeon_config_id,
                             uint16_t *sequence)
{
    if (map == NULL || dungeon_config_id == NULL || sequence == NULL || map->extended ||
        map->trailing_size != 4 || map->trailing_data == NULL) {
        return 0;
    }
    *dungeon_config_id = decode_u16(map->trailing_data);
    *sequence = decode_u16(map->trailing_data + 2);
    return 1;
}

cg_map_result cg_map_file_create_dungeon(uint32_t id, uint16_t width, uint16_t height,
                                         cg_map_file **out)
{
    cg_map_file *map;
    size_t count;

    if (out == NULL || width == 0 || height == 0 ||
        (size_t)width > SIZE_MAX / (size_t)height) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    count = (size_t)width * height;
    if (count > SIZE_MAX / sizeof(*map->tiles)) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    map = calloc(1, sizeof(*map));
    if (map == NULL) {
        return CG_MAP_NO_MEMORY;
    }
    map->tiles = calloc(count, sizeof(*map->tiles));
    map->objects = calloc(count, sizeof(*map->objects));
    if (map->tiles == NULL || map->objects == NULL) {
        cg_map_file_free(map);
        return CG_MAP_NO_MEMORY;
    }
    map->id = id;
    map->width = width;
    map->height = height;
    map->cell_count = count;
    map->source_floor = -1;
    *out = map;
    return CG_MAP_OK;
}

cg_map_result cg_map_file_clone_dungeon(const cg_map_file *source, uint32_t id,
                                        cg_map_file **out)
{
    cg_map_file *map;
    cg_map_result result;
    size_t bytes;
    size_t i;

    if (source == NULL || out == NULL || id == 0 || id > INT_MAX ||
        source->width == 0 || source->height == 0 ||
        source->cell_count != (size_t)source->width * source->height ||
        source->tiles == NULL || source->objects == NULL ||
        (source->extended && source->collision == NULL)) return CG_MAP_INVALID_ARGUMENT;
    result = cg_map_file_create_dungeon(id, source->width, source->height, &map);
    if (result != CG_MAP_OK) return result;
    bytes = source->cell_count * sizeof(*map->tiles);
    memcpy(map->name, source->name, sizeof(map->name));
    memcpy(map->tiles, source->tiles, bytes);
    memcpy(map->objects, source->objects, bytes);
    map->encounters = malloc(bytes);
    if (map->encounters == NULL) {
        cg_map_file_free(map);
        return CG_MAP_NO_MEMORY;
    }
    if (source->encounters != NULL) {
        memcpy(map->encounters, source->encounters, bytes);
    } else {
        for (i = 0; i < map->cell_count; ++i) map->encounters[i] = UINT16_MAX;
    }
    map->extended = source->extended;
    map->encounter_level = source->encounter_level;
    map->source_floor = 0;
    if (source->extended) {
        map->collision = malloc(bytes);
        if (map->collision == NULL) {
            cg_map_file_free(map);
            return CG_MAP_NO_MEMORY;
        }
        memcpy(map->collision, source->collision, bytes);
        map->battle_resource = source->battle_resource;
        map->bgm_id = source->bgm_id;
        map->source_floor = source->id <= INT_MAX ? (int)source->id :
                            -1 - (int)(UINT32_MAX - source->id);
    }
    *out = map;
    return CG_MAP_OK;
}

cg_map_result cg_map_file_clone_house(const cg_map_file *source, uint32_t id,
                                      int room_id, int door_x, int door_y,
                                      const unsigned char *name, cg_map_file **out)
{
    cg_map_file *map;
    cg_map_result result;
    size_t bytes;
    size_t length = 0;

    if (source == NULL || out == NULL || id == 0 || id > INT_MAX ||
        source->width == 0 || source->height == 0 ||
        source->cell_count != (size_t)source->width * source->height ||
        source->tiles == NULL || source->objects == NULL ||
        door_x < 0 || door_y < 0 || door_x >= source->width ||
        door_y >= source->height) return CG_MAP_INVALID_ARGUMENT;
    result = cg_map_file_create_dungeon(id, source->width, source->height, &map);
    if (result != CG_MAP_OK) return result;
    bytes = source->cell_count * sizeof(*map->tiles);
    memcpy(map->tiles, source->tiles, bytes);
    memcpy(map->objects, source->objects, bytes);
    map->tiles[(size_t)door_y * map->width + (size_t)door_x] = 0x735;
    map->encounters = malloc(bytes);
    if (map->encounters == NULL) {
        cg_map_file_free(map);
        return CG_MAP_NO_MEMORY;
    }
    memset(map->encounters, 0xff, bytes);
    map->house_room_id = room_id;
    if (name != NULL) {
        while (length < sizeof(map->name) && name[length] != 0) ++length;
        if (length == sizeof(map->name)) {
            size_t position = 0;

            while (position < sizeof(map->name) - 1) {
                size_t width = cg_utf8_width(name[position]);

                if (width == 0 || width > sizeof(map->name) - 1 - position) break;
                position += width;
            }
            length = position;
        }
        memcpy(map->name, name, length);
        map->name[length] = 0;
    }
    *out = map;
    return CG_MAP_OK;
}

cg_map_result cg_map_file_save_dungeon(const char *path, const cg_map_file *map,
                                      uint16_t map_index, uint16_t dungeon_config_id,
                                      uint16_t sequence)
{
    unsigned char name[32] = {0};
    size_t length = 0;
    int failed;
    FILE *file;

    if (path == NULL || map == NULL || map->tiles == NULL ||
        map->objects == NULL || map->width == 0 || map->height == 0 ||
        map->cell_count != (size_t)map->width * map->height) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    while (length < sizeof(name) - 1 && map->name[length] != 0) {
        size_t width = cg_utf8_width(map->name[length]);

        if (width == 0 || width >= sizeof(name) - length) break;
        memcpy(name + length, map->name + length, width);
        length += width;
    }
    file = fopen(path, "wb");
    if (file == NULL) {
        return CG_MAP_IO_ERROR;
    }
    failed = fwrite("LS2MAP", 1, 6, file) != 6 ||
             !write_u16(file, map_index) ||
             fwrite(name, 1, sizeof(name), file) != sizeof(name) ||
             !write_u16(file, map->width) || !write_u16(file, map->height) ||
             !write_layer(file, map->tiles, map->cell_count) ||
             !write_layer(file, map->objects, map->cell_count) ||
             !write_u16(file, dungeon_config_id) || !write_u16(file, sequence);
    if (fclose(file) != 0) {
        failed = 1;
    }
    if (failed) {
        remove(path);
        return CG_MAP_IO_ERROR;
    }
    return CG_MAP_OK;
}

cg_map_result cg_map_file_save_dungeon_metadata(const char *path, const cg_map_file *map)
{
    if (map == NULL || map->id > INT_MAX) return CG_MAP_INVALID_ARGUMENT;
    return cg_map_file_save_dungeon(path, map, (uint16_t)map->id,
                                      (uint16_t)map->dungeon_config_id,
                                      (uint16_t)map->sequence);
}

cg_map_result cg_map_file_set_dungeon_encounter(cg_map_file *map, uint16_t encounter_index)
{
    uint16_t *encounters;
    size_t i;

    if (map == NULL || map->extended || map->width == 0 || map->height == 0 ||
        map->cell_count != (size_t)map->width * map->height ||
        map->cell_count > SIZE_MAX / sizeof(*encounters)) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    encounters = malloc(map->cell_count * sizeof(*encounters));
    if (encounters == NULL) {
        return CG_MAP_NO_MEMORY;
    }
    for (i = 0; i < map->cell_count; ++i) {
        encounters[i] = encounter_index;
    }
    free(map->encounters);
    map->encounters = encounters;
    return CG_MAP_OK;
}

void cg_map_file_free(cg_map_file *map)
{
    if (map == NULL) {
        return;
    }
    free(map->extension);
    free(map->tiles);
    free(map->objects);
    free(map->collision);
    free(map->encounters);
    free(map->trailing_data);
    free(map->walk_overrides);
    free(map);
}

cg_map_result cg_map_file_load(const char *path, cg_map_file **out)
{
    return cg_map_file_load_for_group(0, path, out);
}

cg_map_result cg_map_file_load_for_group(int group, const char *path, cg_map_file **out)
{
    unsigned char header[44];
    unsigned char bytes[4];
    uint32_t extension_length;
    size_t layer_size;
    size_t trailing_capacity = 0;
    cg_map_result result = CG_MAP_INVALID_FORMAT;
    cg_map_file *map;
    FILE *file;

    if (path == NULL || out == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }

    file = fopen(path, "rb");
    if (file == NULL) {
        return CG_MAP_IO_ERROR;
    }
    map = calloc(1, sizeof(*map));
    if (map == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    map->source_floor = -1;
    map->encounter_level = -1;

    if (!read_bytes(file, header, sizeof(header)) ||
        memcmp(header, "LS2MAP", 6) != 0) {
        goto fail;
    }
    map->id = decode_u16(header + 6);
    header[39] = 0;
    if (cg_utf8_valid((const char *)header + 8)) {
        memcpy(map->name, header + 8, 32);
    } else {
        iconv_t converter = iconv_open("UTF-8", "CP950");
        int converted;

        if (converter == (iconv_t)-1) goto fail;
        converted = cg_resource_text_convert(converter, (char *)header + 8,
                                             (char *)map->name, sizeof(map->name));
        iconv_close(converter);
        if (!converted) map->name[0] = 0;
    }
    map->width = decode_u16(header + 40);
    map->height = decode_u16(header + 42);
    if (map->width == 0 || map->height == 0 ||
        (size_t)map->width > SIZE_MAX / (size_t)map->height) {
        goto fail;
    }
    map->cell_count = (size_t)map->width * map->height;
    if (map->cell_count > SIZE_MAX / sizeof(*map->tiles)) {
        goto fail;
    }
    layer_size = map->cell_count * sizeof(*map->tiles);

    if (group == 0 && map->id == UINT16_MAX) {
        map->extended = 1;
        if (!read_bytes(file, bytes, sizeof(bytes))) {
            goto fail;
        }
        extension_length = decode_u32(bytes);
        if (extension_length < 14) {
            goto fail;
        }
        map->extension_size = (size_t)extension_length - sizeof(bytes);
        map->extension = malloc(map->extension_size);
        if (map->extension == NULL) {
            result = CG_MAP_NO_MEMORY;
            goto fail;
        }
        if (!read_bytes(file, map->extension, map->extension_size)) {
            goto fail;
        }
        map->id = decode_u32(map->extension);
        map->battle_resource = decode_u32(map->extension + 4);
        map->bgm_id = decode_u16(map->extension + 8);
    }

    map->tiles = malloc(layer_size);
    map->objects = malloc(layer_size);
    if (map->extended) {
        map->collision = malloc(layer_size);
    }
    if (map->tiles == NULL || map->objects == NULL ||
        (map->extended && map->collision == NULL)) {
        result = CG_MAP_NO_MEMORY;
        goto fail;
    }
    if (!read_layer(file, map->tiles, map->cell_count) ||
        !read_layer(file, map->objects, map->cell_count) ||
        (map->extended && !read_layer(file, map->collision, map->cell_count))) {
        goto fail;
    }

    for (;;) {
        int byte = fgetc(file);
        if (byte == EOF) {
            if (ferror(file)) {
                result = CG_MAP_IO_ERROR;
                goto fail;
            }
            break;
        }
        if (map->trailing_size == trailing_capacity) {
            unsigned char *data;
            size_t capacity;

            if (trailing_capacity > SIZE_MAX / 2) {
                result = CG_MAP_NO_MEMORY;
                goto fail;
            }
            capacity = trailing_capacity == 0 ? 256 : trailing_capacity * 2;
            data = realloc(map->trailing_data, capacity);
            if (data == NULL) {
                result = CG_MAP_NO_MEMORY;
                goto fail;
            }
            map->trailing_data = data;
            trailing_capacity = capacity;
        }
        map->trailing_data[map->trailing_size++] = (unsigned char)byte;
    }

    fclose(file);
    *out = map;
    return CG_MAP_OK;

fail:
    if (ferror(file)) {
        result = CG_MAP_IO_ERROR;
    }
    fclose(file);
    cg_map_file_free(map);
    return result;
}
