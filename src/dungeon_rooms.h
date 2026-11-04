#ifndef CG_DUNGEON_ROOMS_H
#define CG_DUNGEON_ROOMS_H

#include "dungeon_random.h"
#include "dungeon_mt_random.h"
#include "dungeon_border.h"
#include "map_tiles.h"

#include <stddef.h>

typedef struct {
    int x;
    int y;
    int width;
    int height;
} cg_dungeon_room;

typedef struct {
    int direction;
    int start;
    int width;
    cg_dungeon_room bounds;
} cg_dungeon_corridor_candidate;

typedef struct {
    int neighbors[1020];
    size_t count;
    int directions[4];
} cg_dungeon_room_links;

typedef struct {
    int image;
    int surroundings;
    int ground_mode;
    int amount;
    int width;
    int height;
    int remaining;
} cg_dungeon_decoration;

typedef struct {
    int weight;
    int forced;
    size_t count;
    int decorations[10];
} cg_dungeon_decoration_group;

typedef struct {
    cg_dungeon_random *random;
    cg_dungeon_mt_random *shuffle_random;
    cg_map_file *map;
    const cg_map_tiles *tiles;
    const cg_dungeon_border *border;
    const cg_dungeon_room *rooms;
    int *room_kinds;
    size_t room_count;
    uint16_t room_ground;
    uint16_t background_ground;
    uint16_t background_object;
    uint16_t encounter_index;
    uint16_t walls[4];
    int special_wall;
    int border_minimum;
    int boundary_variation;
    int margin_x_tile;
    int margin_y_tile;
    int occupied[128];
    size_t occupied_count;
    int stairs[4];
    int special_enabled[9];
    int special_positions[18];
    cg_dungeon_decoration *decorations;
    size_t decoration_count;
    cg_dungeon_decoration_group *groups;
    size_t group_count;
} cg_dungeon_floor_context;

typedef int (*cg_dungeon_autotile_rule)(void *context, int neighborhood[9], int *result);

int cg_dungeon_stair_rooms(cg_dungeon_mt_random *random, const cg_dungeon_room *rooms,
                           size_t room_count, int special_wall, int *indices,
                           size_t capacity, size_t *count);
int cg_dungeon_stair_offset(const cg_map_file *map, const cg_map_tiles *tiles, int x, int y);
int cg_dungeon_stair_probe(cg_dungeon_random *random, const cg_dungeon_room *room,
                            const cg_map_file *map, const cg_map_tiles *tiles,
                            int margin_x, int margin_y, const int *occupied,
                            size_t occupied_count, int *x, int *y);
int cg_dungeon_stairs_connected(const cg_map_file *map, const cg_map_tiles *tiles,
                                 const int stairs[4]);
int cg_dungeon_place_stairs(cg_dungeon_random *random, cg_dungeon_mt_random *shuffle_random,
                             const cg_dungeon_room *rooms, int *room_kinds, size_t room_count,
                             const cg_map_file *map, const cg_map_tiles *tiles,
                             int special_wall, int margin_x_tile, int margin_y_tile,
                             int occupied[128], size_t *occupied_count, int stairs[4]);
int cg_dungeon_place_special(cg_dungeon_random *random, cg_dungeon_mt_random *shuffle_random,
                              const cg_dungeon_room *rooms, int *room_kinds, size_t room_count,
                              const cg_map_file *map, const cg_map_tiles *tiles,
                              int special_wall, int margin_x_tile, int margin_y_tile,
                              int occupied[128], size_t *occupied_count, int position[2]);
int cg_dungeon_decoration_count(const cg_dungeon_room *room, int amount, int *count);
int cg_dungeon_decoration_rectangle(cg_dungeon_random *random, const cg_dungeon_room *room,
                                     const cg_map_file *map, const cg_map_tiles *tiles,
                                     int width, int height, const int *occupied,
                                     size_t occupied_count, int *x, int *y);
int cg_dungeon_decoration_surroundings(const cg_map_file *map, const cg_map_tiles *tiles,
                                       const cg_dungeon_room *rectangle);
int cg_dungeon_decoration_apply(cg_map_file *map, const cg_dungeon_room *rectangle,
                                 uint16_t image, int ground_mode);
int cg_dungeon_decoration_restore(cg_map_file *map, const cg_dungeon_room *rectangles,
                                   size_t count, uint16_t ground);
int cg_dungeon_decorate_rooms(cg_dungeon_random *random, const cg_dungeon_room *rooms,
                              size_t room_count, cg_map_file *map, const cg_map_tiles *tiles,
                              const int *occupied, size_t occupied_count, uint16_t ground,
                              cg_dungeon_decoration *decorations, size_t decoration_count,
                              cg_dungeon_decoration_group *groups, size_t group_count);
int cg_dungeon_finish_floor(cg_dungeon_floor_context *context);

int cg_dungeon_place_rooms(cg_dungeon_random *random, int width, int height,
                           int min_width, int max_width, int min_height, int max_height,
                           uint16_t tile, uint16_t *tiles, size_t tile_count,
                           cg_dungeon_room rooms[20], size_t *room_count);
int cg_dungeon_room_directions(cg_dungeon_mt_random *random, size_t connections,
                                int directions[4]);
int cg_dungeon_corridor_widths(cg_dungeon_mt_random *random, int room_size,
                               int minimum, int *values, size_t capacity,
                               size_t *count);
int cg_dungeon_corridor_positions(cg_dungeon_mt_random *random, int start,
                                  int room_size, int corridor_width, int *values,
                                  size_t capacity, size_t *count);
int cg_dungeon_corridor_trace(const cg_dungeon_room *rooms, size_t count,
                             size_t source, int direction, int start, int width,
                             int minimum, int map_width, int map_height,
                             cg_dungeon_room *bounds);
int cg_dungeon_find_corridor(cg_dungeon_mt_random *random,
                             const cg_dungeon_room *rooms, size_t count,
                             size_t source, size_t connections, int minimum,
                             int map_width, int map_height,
                             cg_dungeon_corridor_candidate *candidate);
int cg_dungeon_find_bridge(cg_dungeon_mt_random *random,
                           const cg_dungeon_room *rooms, size_t count,
                           size_t source, const unsigned char *visited, int minimum,
                           int map_width, int map_height,
                           cg_dungeon_corridor_candidate *candidate);
int cg_dungeon_connect_corridor(cg_dungeon_room *rooms, cg_dungeon_room_links *links,
                                 size_t capacity, size_t *count, size_t source,
                                 size_t target, const cg_dungeon_corridor_candidate *candidate,
                                 int map_width, int map_height, uint16_t *tiles,
                                 size_t tile_count, uint16_t tile);
int cg_dungeon_connect_initial_rooms(cg_dungeon_mt_random *random,
                                     cg_dungeon_room *rooms, cg_dungeon_room_links *links,
                                     size_t capacity, size_t *count, int minimum,
                                     int map_width, int map_height, uint16_t *tiles,
                                     size_t tile_count, uint16_t tile);
int cg_dungeon_rooms_connected(const cg_dungeon_room_links *links, size_t count,
                               unsigned char *visited, size_t visited_capacity);
int cg_dungeon_border_direction(cg_dungeon_mt_random *random, const cg_dungeon_room *room,
                                 const cg_dungeon_room_links *links, int room_kind,
                                 int enabled, int minimum, int *direction);
int cg_dungeon_boundary_cell(cg_map_file *map, int x, int y, int direction, int endpoint,
                              uint16_t ground, uint16_t wall, uint16_t corner_wall);
int cg_dungeon_boundary_segment(cg_map_file *map, const cg_dungeon_room *room, int direction,
                                 uint16_t ground, uint16_t wall, uint16_t corner_wall,
                                 int variation, cg_dungeon_random *random);
int cg_dungeon_boundary_special(cg_map_file *map, const cg_dungeon_room *room, int direction,
                                 uint16_t ground, uint16_t wall, cg_dungeon_random *random,
                                 int *continuation);
int cg_dungeon_apply_room_boundaries(cg_map_file *map, const cg_dungeon_room *rooms,
                                     size_t room_count, uint16_t ground,
                                     const uint16_t walls[4], uint16_t corner_wall);
int cg_dungeon_apply_room_boundaries_varied(cg_map_file *map, const cg_dungeon_room *rooms,
                                            const cg_dungeon_room_links *links,
                                            const int *room_kinds, size_t room_count,
                                            uint16_t ground, const uint16_t walls[4],
                                            uint16_t corner_wall, int enabled, int minimum,
                                            cg_dungeon_random *random,
                                            cg_dungeon_mt_random *shuffle_random);
int cg_dungeon_fill_background(cg_dungeon_random *random, int width, int height,
                                uint16_t ground, uint16_t object, uint16_t *tiles,
                                uint16_t *objects, size_t count);
int cg_dungeon_apply_autotiles(int width, int height, uint16_t *tiles,
                               uint16_t *objects, size_t count,
                               cg_dungeon_autotile_rule rule, void *context);
int cg_dungeon_connect_components(cg_dungeon_mt_random *random,
                                   cg_dungeon_room *rooms, cg_dungeon_room_links *links,
                                   size_t capacity, size_t *count, int minimum,
                                   int map_width, int map_height, uint16_t *tiles,
                                   size_t tile_count, uint16_t tile,
                                   unsigned char *visited, size_t visited_capacity);
int cg_dungeon_generate_layout(cg_dungeon_random *room_random,
                               cg_dungeon_mt_random *corridor_random,
                               int width, int height, int min_width, int max_width,
                               int min_height, int max_height, int corridor_minimum,
                               uint16_t tile, uint16_t *tiles, size_t tile_count,
                               cg_dungeon_room *rooms, cg_dungeon_room_links *links,
                               size_t capacity, size_t *count,
                               unsigned char *visited, size_t visited_capacity);
int cg_dungeon_generate_layout_retry(cg_dungeon_random *room_random,
                                     cg_dungeon_mt_random *corridor_random,
                                     int width, int height, int min_width, int max_width,
                                     int min_height, int max_height, int corridor_minimum,
                                     uint16_t tile, uint16_t *tiles, size_t tile_count,
                                     cg_dungeon_room *rooms, cg_dungeon_room_links *links,
                                     size_t capacity, size_t *count,
                                     unsigned char *visited, size_t visited_capacity);
int cg_dungeon_generate_floor_ordinary(cg_dungeon_floor_context *context,
                                        int min_width, int max_width,
                                        int min_height, int max_height,
                                        cg_dungeon_room *rooms, cg_dungeon_room_links *links,
                                        size_t capacity, unsigned char *visited,
                                        size_t visited_capacity);

#endif
