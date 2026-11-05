#ifndef CG_MAP_FILE_H
#define CG_MAP_FILE_H

#include <stddef.h>
#include <stdint.h>

typedef enum {
    CG_MAP_OK = 0,
    CG_MAP_INVALID_ARGUMENT,
    CG_MAP_IO_ERROR,
    CG_MAP_INVALID_FORMAT,
    CG_MAP_NO_MEMORY,
    CG_MAP_NOT_FOUND
} cg_map_result;

typedef struct {
    size_t cell;
    int value;
} cg_map_walk_override;

typedef struct {
    uint32_t id;
    unsigned char name[64];
    uint16_t width;
    uint16_t height;
    size_t cell_count;
    int extended;
    unsigned char *extension;
    size_t extension_size;
    uint32_t battle_resource;
    int32_t bgm_id;
    int source_floor;
    int dungeon_config_id;
    int sequence;
    int encounter_level;
    int house_room_id;
    uint16_t *tiles;
    uint16_t *objects;
    uint16_t *collision;
    uint16_t *encounters;
    unsigned char *trailing_data;
    size_t trailing_size;
    cg_map_walk_override *walk_overrides;
    size_t walk_override_count;
    size_t walk_override_capacity;
} cg_map_file;

typedef struct {
    int x;
    int y;
    int width;
    int height;
} cg_map_rectangle;

cg_map_result cg_map_file_read_region(const cg_map_file *map,
                                      const cg_map_rectangle *requested,
                                      uint16_t *tiles, uint16_t *objects,
                                      uint16_t *information, size_t capacity,
                                      cg_map_rectangle *clipped);
cg_map_result cg_map_file_apply_walk_overrides(const cg_map_file *map,
                                               const cg_map_rectangle *region,
                                               uint16_t *information, size_t capacity,
                                               size_t *written);
cg_map_result cg_map_layer_checksum(const uint16_t *layer, size_t count,
                                    uint16_t *checksum);
cg_map_result cg_map_file_set_cell(cg_map_file *map, int x, int y,
                                   int tile, int object);
cg_map_result cg_map_file_load(const char *path, cg_map_file **out);
cg_map_result cg_map_file_load_for_group(int group, const char *path, cg_map_file **out);
cg_map_result cg_map_file_create_dungeon(uint32_t id, uint16_t width, uint16_t height,
                                         cg_map_file **out);
cg_map_result cg_map_file_clone_dungeon(const cg_map_file *source, uint32_t id,
                                        cg_map_file **out);
cg_map_result cg_map_file_clone_house(const cg_map_file *source, uint32_t id,
                                      int room_id, int door_x, int door_y,
                                      const unsigned char *name, cg_map_file **out);
int cg_map_file_dungeon_tail(const cg_map_file *map, uint16_t *dungeon_config_id,
                             uint16_t *sequence);
cg_map_result cg_map_file_save_dungeon(const char *path, const cg_map_file *map,
                                      uint16_t map_index, uint16_t dungeon_config_id,
                                      uint16_t sequence);
cg_map_result cg_map_file_save_dungeon_metadata(const char *path, const cg_map_file *map);
cg_map_result cg_map_file_set_dungeon_encounter(cg_map_file *map, uint16_t encounter_index);
void cg_map_file_free(cg_map_file *map);

#endif
