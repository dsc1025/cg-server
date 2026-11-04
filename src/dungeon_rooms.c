#include "dungeon_rooms.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

int cg_dungeon_stair_rooms(cg_dungeon_mt_random *random, const cg_dungeon_room *rooms,
                           size_t room_count, int special_wall, int *indices,
                           size_t capacity, size_t *count)
{
    int minimum = special_wall != 0 ? 7 : 10;
    size_t found = 0;
    size_t i;

    if (random == NULL || random->index > 624 || rooms == NULL || indices == NULL ||
        count == NULL || room_count > INT_MAX || room_count > SIZE_MAX / 2) {
        return -1;
    }
    for (i = 0; i < room_count; ++i) {
        if (rooms[i].width >= minimum && rooms[i].height >= minimum) {
            if (found == capacity) {
                return -1;
            }
            indices[found++] = (int)i;
        }
    }
    *count = found;
    if (found == 0) {
        return 0;
    }
    if (!cg_dungeon_mt_shuffle(random, indices, found, room_count * 2)) {
        return -1;
    }
    return 1;
}

int cg_dungeon_stair_offset(const cg_map_file *map, const cg_map_tiles *tiles, int x, int y)
{
    int forward = 0;
    int needed = 0;
    int step;

    if (map == NULL || tiles == NULL || map->tiles == NULL || map->objects == NULL ||
        map->width == 0 || map->height == 0 ||
        map->cell_count != (size_t)map->width * map->height ||
        x < 0 || y < 0 || x >= map->width || y >= map->height) {
        return -1;
    }
    for (step = 1; step <= 4; ++step) {
        int next_x = x + step;
        int next_y = y - step;
        int property;
        size_t index;

        if (next_x > map->width || next_y < 2) {
            break;
        }
        if (next_x >= map->width) {
            return -1;
        }
        index = (size_t)next_y * map->width + next_x;
        if (!cg_map_tiles_get(tiles, map->tiles[index], 2, &property) ||
            property == 0 || map->objects[index] != 0) {
            break;
        }
        forward = step;
    }
    for (step = 0; step < 4; ++step) {
        int next_x = x - step;
        int next_y = y + step;

        if (next_x < 2 || next_y > map->height) {
            break;
        }
        if (next_y >= map->height) {
            return -1;
        }
        if (map->objects[(size_t)next_y * map->width + next_x] != 0) {
            needed = 4 - step;
            break;
        }
    }
    return forward < needed ? -1 : needed;
}

static int stair_try_position(const cg_map_file *map, const cg_map_tiles *tiles,
                              int candidate_x, int candidate_y, const int *occupied,
                              size_t occupied_count, int *x, int *y)
{
    int ground;
    int object;
    int offset;
    size_t index;
    size_t i;

    if (candidate_x < 0 || candidate_y < 0 || candidate_x >= map->width ||
        candidate_y >= map->height) {
        return 0;
    }
    index = (size_t)candidate_y * map->width + candidate_x;
    if (!cg_map_tiles_get(tiles, map->tiles[index], 2, &ground) || ground == 0 ||
        !cg_map_tiles_get(tiles, map->objects[index], 2, &object) || object == 0) {
        return 0;
    }
    offset = cg_dungeon_stair_offset(map, tiles, candidate_x, candidate_y);
    if (offset < 0) {
        return 0;
    }
    candidate_x += offset;
    candidate_y -= offset;
    for (i = 0; i < occupied_count; ++i) {
        if (occupied[i * 2] == candidate_x && occupied[i * 2 + 1] == candidate_y) {
            return 0;
        }
    }
    index = (size_t)candidate_y * map->width + candidate_x;
    if (map->objects[index] != 0 ||
        !cg_map_tiles_get(tiles, map->tiles[index], 2, &ground) || ground == 0) {
        return -1;
    }
    *x = candidate_x;
    *y = candidate_y;
    return 1;
}

int cg_dungeon_stair_probe(cg_dungeon_random *random, const cg_dungeon_room *room,
                            const cg_map_file *map, const cg_map_tiles *tiles,
                            int margin_x, int margin_y, const int *occupied,
                            size_t occupied_count, int *x, int *y)
{
    int64_t left;
    int64_t right;
    int64_t top;
    int64_t bottom;
    int attempt;

    if (random == NULL || random->state == 0 || random->state >= 2147483647u ||
        room == NULL || map == NULL || tiles == NULL || x == NULL || y == NULL ||
        map->tiles == NULL || map->objects == NULL || map->width == 0 || map->height == 0 ||
        map->cell_count != (size_t)map->width * map->height ||
        (occupied_count != 0 && occupied == NULL) || occupied_count > SIZE_MAX / 2) {
        return -1;
    }
    left = (int64_t)room->x + margin_x;
    right = (int64_t)room->x + room->width - margin_x - 1;
    top = (int64_t)room->y + margin_y;
    bottom = (int64_t)room->y + room->height - margin_y - 1;
    if (left < INT_MIN || left > INT_MAX || right < INT_MIN || right > INT_MAX ||
        top < INT_MIN || top > INT_MAX || bottom < INT_MIN || bottom > INT_MAX) {
        return -1;
    }
    for (attempt = 0; attempt < 10; ++attempt) {
        int candidate_x;
        int candidate_y;
        int result;

        cg_dungeon_random_range(random, (int)left, (int)right, &candidate_x);
        cg_dungeon_random_range(random, (int)top, (int)bottom, &candidate_y);
        result = stair_try_position(map, tiles, candidate_x, candidate_y, occupied,
                                    occupied_count, x, y);
        if (result != 0) {
            return result > 0;
        }
    }
    {
        int positions[30][2];
        int count = 0;
        int64_t width = (int64_t)room->width - margin_x;
        int64_t height = (int64_t)room->height - margin_y;
        int64_t dx;
        int64_t dy;
        int i;

        if (width <= 0 || height <= 0) {
            return 0;
        }
        if (width > INT_MAX || height > INT_MAX) {
            return -1;
        }
        for (dy = 0; dy < height; ++dy) {
            for (dx = 0; dx < width; ++dx) {
                positions[count][0] = (int)dx;
                positions[count][1] = (int)dy;
                if (++count == 30) {
                    cg_dungeon_random_range(random, 0, 29, &count);
                }
            }
        }
        if (count >= 3) {
            for (i = 0; i < count; ++i) {
                int first;
                int second;
                int tmp_x;
                int tmp_y;

                cg_dungeon_random_range(random, 0, count - 1, &first);
                cg_dungeon_random_range(random, 0, count - 1, &second);
                tmp_x = positions[first][0];
                tmp_y = positions[first][1];
                positions[first][0] = positions[second][0];
                positions[first][1] = positions[second][1];
                positions[second][0] = tmp_x;
                positions[second][1] = tmp_y;
            }
        }
        for (i = count - 1; i >= 0; --i) {
            int64_t candidate_x = left + positions[i][0];
            int64_t candidate_y = top + positions[i][1];
            int result;

            if (candidate_x < 0 || candidate_y < 0 || candidate_x >= map->width ||
                candidate_y >= map->height) {
                continue;
            }
            result = stair_try_position(map, tiles, (int)candidate_x, (int)candidate_y,
                                        occupied, occupied_count, x, y);
            if (result != 0) {
                return result > 0;
            }
        }
    }
    return 0;
}

typedef struct {
    int x;
    int y;
    int horizontal;
    int direction;
    int position;
    int phase;
    int second;
} cg_stair_path_frame;

static int stair_path_search(const cg_map_file *map, const cg_map_tiles *tiles,
                             const int stairs[4], unsigned char *visited,
                             cg_stair_path_frame *stack, int horizontal)
{
    size_t depth = 1;

    stack[0] = (cg_stair_path_frame){stairs[0], stairs[1], horizontal,
                                     horizontal ? 1 : -1, 0, 0, 0};
    while (depth != 0) {
        cg_stair_path_frame *frame = &stack[depth - 1];
        int start = frame->horizontal ? frame->x : frame->y;

        if (frame->phase == 0) {
            int position = start;

            for (;;) {
                int next = position + frame->direction;
                int x = frame->horizontal ? next : frame->x;
                int y = frame->horizontal ? frame->y : next;
                int ground;
                int object;
                size_t index;

                if (x < 0 || y < 0 || x >= map->width || y >= map->height) {
                    break;
                }
                index = (size_t)y * map->width + x;
                if (visited[index] ||
                    !cg_map_tiles_get(tiles, map->objects[index], 2, &object) || object == 0 ||
                    !cg_map_tiles_get(tiles, map->tiles[index], 2, &ground) || ground == 0) {
                    break;
                }
                if (x == stairs[2] && y == stairs[3]) {
                    return 1;
                }
                visited[index] = 1;
                position = next;
            }
            frame->position = position;
            frame->phase = 1;
        } else if (frame->position != start) {
            int x = frame->horizontal ? frame->position : frame->x;
            int y = frame->horizontal ? frame->y : frame->position;
            int child_horizontal = !frame->horizontal;

            frame->position -= frame->direction;
            if (depth > map->cell_count) {
                return -1;
            }
            stack[depth++] = (cg_stair_path_frame){x, y, child_horizontal,
                                                   child_horizontal ? 1 : -1, 0, 0, 0};
        } else if (!frame->second) {
            frame->direction = -frame->direction;
            frame->second = 1;
            frame->phase = 0;
        } else {
            --depth;
        }
    }
    return 0;
}

int cg_dungeon_stairs_connected(const cg_map_file *map, const cg_map_tiles *tiles,
                                 const int stairs[4])
{
    unsigned char *visited;
    cg_stair_path_frame *stack;
    int result;

    if (map == NULL || tiles == NULL || stairs == NULL || map->tiles == NULL ||
        map->objects == NULL || map->width == 0 || map->height == 0 ||
        map->cell_count != (size_t)map->width * map->height ||
        map->cell_count >= SIZE_MAX / sizeof(*stack) ||
        stairs[0] < 0 || stairs[0] >= map->width || stairs[1] < 0 || stairs[1] >= map->height ||
        stairs[2] < 0 || stairs[2] >= map->width || stairs[3] < 0 || stairs[3] >= map->height) {
        return -1;
    }
    visited = calloc(map->cell_count, sizeof(*visited));
    stack = malloc((map->cell_count + 1) * sizeof(*stack));
    if (visited == NULL || stack == NULL) {
        free(visited);
        free(stack);
        return -1;
    }
    result = stair_path_search(map, tiles, stairs, visited, stack, 1);
    if (result == 0) {
        result = stair_path_search(map, tiles, stairs, visited, stack, 0);
    }
    free(visited);
    free(stack);
    return result;
}

int cg_dungeon_place_stairs(cg_dungeon_random *random, cg_dungeon_mt_random *shuffle_random,
                             const cg_dungeon_room *rooms, int *room_kinds, size_t room_count,
                             const cg_map_file *map, const cg_map_tiles *tiles,
                             int special_wall, int margin_x_tile, int margin_y_tile,
                             int occupied[128], size_t *occupied_count, int stairs[4])
{
    int indices[1019];
    size_t count;
    int margin_x = 3;
    int margin_y = 3;
    int result;
    int i;

    if (random == NULL || shuffle_random == NULL || rooms == NULL || room_kinds == NULL ||
        room_count > 1019 || map == NULL || tiles == NULL || occupied == NULL ||
        occupied_count == NULL || *occupied_count > 64 || stairs == NULL) {
        return -1;
    }
    for (i = 0; i < 4; ++i) {
        stairs[i] = -1;
    }
    result = cg_dungeon_stair_rooms(shuffle_random, rooms, room_count, special_wall,
                                    indices, 1019, &count);
    if (result != 1) {
        return result;
    }
    if (special_wall != 0) {
        margin_x = 0;
        margin_y = 0;
        if (margin_x_tile >= 0 && margin_x_tile < UINT16_MAX) {
            cg_map_tiles_get(tiles, (uint16_t)margin_x_tile, 1, &margin_x);
        }
        if (margin_y_tile >= 0 && margin_y_tile < UINT16_MAX) {
            cg_map_tiles_get(tiles, (uint16_t)margin_y_tile, 0, &margin_y);
        }
        if (margin_x == INT_MAX || margin_y == INT_MAX) {
            return -1;
        }
        ++margin_x;
        ++margin_y;
    }
    for (i = 0; i < 2; ++i) {
        int room_index = indices[count == 1 ? 0 : i];
        int *x = &stairs[i * 2];
        int *y = &stairs[i * 2 + 1];

        result = cg_dungeon_stair_probe(random, &rooms[room_index], map, tiles,
                                        margin_x, margin_y, occupied, *occupied_count, x, y);
        if (result != 1) {
            return result;
        }
        if (*occupied_count < 64) {
            occupied[*occupied_count * 2] = *x;
            occupied[*occupied_count * 2 + 1] = *y;
            ++*occupied_count;
        }
        room_kinds[room_index] = 1;
    }
    if (stairs[0] == stairs[2] && stairs[1] == stairs[3]) {
        return 0;
    }
    return cg_dungeon_stairs_connected(map, tiles, stairs);
}

int cg_dungeon_place_special(cg_dungeon_random *random, cg_dungeon_mt_random *shuffle_random,
                              const cg_dungeon_room *rooms, int *room_kinds, size_t room_count,
                              const cg_map_file *map, const cg_map_tiles *tiles,
                              int special_wall, int margin_x_tile, int margin_y_tile,
                              int occupied[128], size_t *occupied_count, int position[2])
{
    int indices[1019];
    size_t count;
    const cg_dungeon_room *room;
    int margin_x = 2;
    int margin_y = 2;
    int64_t left, right, top, bottom;
    int candidate_x = 0;
    int candidate_y = 0;
    int result;
    int attempt;
    int ground;
    size_t i;
    size_t index;

    if (random == NULL || random->state == 0 || random->state >= 2147483647u ||
        shuffle_random == NULL || rooms == NULL || room_kinds == NULL || room_count > 1019 ||
        map == NULL || map->tiles == NULL || map->objects == NULL || tiles == NULL ||
        map->width == 0 || map->height == 0 ||
        map->cell_count != (size_t)map->width * map->height || occupied == NULL ||
        occupied_count == NULL || *occupied_count > 64 || position == NULL) {
        return -1;
    }
    result = cg_dungeon_stair_rooms(shuffle_random, rooms, room_count, special_wall,
                                    indices, 1019, &count);
    if (result != 1) {
        return result;
    }
    room = &rooms[indices[0]];
    if (special_wall != 0) {
        margin_x = 0;
        margin_y = 0;
        if (margin_x_tile >= 0 && margin_x_tile < UINT16_MAX) {
            cg_map_tiles_get(tiles, (uint16_t)margin_x_tile, 1, &margin_x);
        }
        if (margin_y_tile >= 0 && margin_y_tile < UINT16_MAX) {
            cg_map_tiles_get(tiles, (uint16_t)margin_y_tile, 0, &margin_y);
        }
        if (margin_x == INT_MAX || margin_y == INT_MAX) {
            return -1;
        }
        ++margin_x;
        ++margin_y;
    }
    left = (int64_t)room->x + margin_x;
    right = (int64_t)room->x + room->width - margin_x - 1;
    top = (int64_t)room->y + margin_y;
    bottom = (int64_t)room->y + room->height - margin_x - 1;
    if (left < INT_MIN || left > INT_MAX || right < INT_MIN || right > INT_MAX ||
        top < INT_MIN || top > INT_MAX || bottom < INT_MIN || bottom > INT_MAX) {
        return -1;
    }
    for (attempt = 0; attempt < 100; ++attempt) {
        int offset;

        cg_dungeon_random_range(random, (int)left, (int)right, &candidate_x);
        cg_dungeon_random_range(random, (int)top, (int)bottom, &candidate_y);
        if (candidate_x < 0 || candidate_y < 0 || candidate_x >= map->width ||
            candidate_y >= map->height ||
            map->objects[(size_t)candidate_y * map->width + candidate_x] != 0) {
            continue;
        }
        offset = cg_dungeon_stair_offset(map, tiles, candidate_x, candidate_y);
        if (offset < 0) {
            continue;
        }
        candidate_x += offset;
        candidate_y -= offset;
        for (i = 0; i < *occupied_count; ++i) {
            if (occupied[i * 2] == candidate_x && occupied[i * 2 + 1] == candidate_y) {
                break;
            }
        }
        if (i == *occupied_count) {
            break;
        }
    }
    if (attempt == 100) {
        int64_t center_x = ((int64_t)room->width + (int64_t)room->x * 2) / 2;
        int64_t center_y = ((int64_t)room->height + (int64_t)room->y * 2) / 2;

        if (center_x < 0 || center_y < 0 || center_x >= map->width || center_y >= map->height) {
            return 0;
        }
        candidate_x = (int)center_x;
        candidate_y = (int)center_y;
    }
    for (i = 0; i < *occupied_count; ++i) {
        if (occupied[i * 2] == candidate_x && occupied[i * 2 + 1] == candidate_y) {
            return 0;
        }
    }
    index = (size_t)candidate_y * map->width + candidate_x;
    if (map->objects[index] != 0 ||
        !cg_map_tiles_get(tiles, map->tiles[index], 2, &ground) || ground == 0) {
        return 0;
    }
    position[0] = candidate_x;
    position[1] = candidate_y;
    if (*occupied_count < 64) {
        occupied[*occupied_count * 2] = candidate_x;
        occupied[*occupied_count * 2 + 1] = candidate_y;
        ++*occupied_count;
    }
    room_kinds[indices[0]] = 1;
    return 1;
}

int cg_dungeon_decoration_count(const cg_dungeon_room *room, int amount, int *count)
{
    int64_t area;
    int64_t product;
    int value;

    if (room == NULL || count == NULL || room->width < 0 || room->height < 0) {
        return 0;
    }
    area = (int64_t)room->width * room->height;
    if (area > INT_MAX) {
        return 0;
    }
    if (amount <= 100) {
        product = area * amount;
        if (product < INT_MIN || product > INT_MAX) {
            return 0;
        }
        value = (int)((double)product * 0.01);
    } else {
        value = amount - 100;
    }
    *count = value > 1000 ? 999 : value;
    return 1;
}

int cg_dungeon_decoration_rectangle(cg_dungeon_random *random, const cg_dungeon_room *room,
                                     const cg_map_file *map, const cg_map_tiles *tiles,
                                     int width, int height, const int *occupied,
                                     size_t occupied_count, int *x, int *y)
{
    int64_t right;
    int64_t bottom;
    int start_x;
    int start_y;
    int dx;
    int dy;

    if (random == NULL || random->state == 0 || random->state >= 2147483647u ||
        room == NULL || map == NULL || tiles == NULL || map->tiles == NULL ||
        map->objects == NULL || map->width == 0 || map->height == 0 ||
        map->cell_count != (size_t)map->width * map->height || x == NULL || y == NULL ||
        width <= 0 || height <= 0 || (occupied_count != 0 && occupied == NULL) ||
        occupied_count > SIZE_MAX / 2) {
        return -1;
    }
    if (width >= room->width || height >= room->height) {
        return 0;
    }
    right = (int64_t)room->x + room->width - width;
    bottom = (int64_t)room->y + room->height - height;
    if (right < INT_MIN || right > INT_MAX || bottom < INT_MIN || bottom > INT_MAX) {
        return -1;
    }
    cg_dungeon_random_range(random, room->x, (int)right, &start_x);
    cg_dungeon_random_range(random, room->y, (int)bottom, &start_y);
    if (start_x < 0 || start_y < 0 || (int64_t)start_x + width > map->width ||
        (int64_t)start_y + height > map->height) {
        return -1;
    }
    for (dy = 0; dy < height; ++dy) {
        for (dx = 0; dx < width; ++dx) {
            int cell_x = start_x + dx;
            int cell_y = start_y + dy;
            size_t index = (size_t)cell_y * map->width + cell_x;
            int property;
            size_t i;

            for (i = 0; i < occupied_count; ++i) {
                if (occupied[i * 2] == cell_x && occupied[i * 2 + 1] == cell_y) {
                    return 0;
                }
            }
            if (!cg_map_tiles_get(tiles, map->tiles[index], 2, &property) ||
                property != 1 || map->objects[index] != 0) {
                return 0;
            }
        }
    }
    *x = start_x;
    *y = start_y;
    return 1;
}

static int decoration_bounds(const cg_map_file *map, const cg_dungeon_room *rectangle)
{
    return rectangle->x >= 0 && rectangle->y >= 0 &&
           rectangle->width > 0 && rectangle->height > 0 &&
           (int64_t)rectangle->x + rectangle->width <= map->width &&
           (int64_t)rectangle->y + rectangle->height <= map->height;
}

int cg_dungeon_decoration_surroundings(const cg_map_file *map, const cg_map_tiles *tiles,
                                       const cg_dungeon_room *rectangle)
{
    int corner_x[4];
    int corner_y[4];
    int edges[4];
    int i;

    if (map == NULL || tiles == NULL || rectangle == NULL || map->tiles == NULL ||
        map->objects == NULL || map->width == 0 || map->height == 0 ||
        map->cell_count != (size_t)map->width * map->height ||
        !decoration_bounds(map, rectangle)) {
        return -1;
    }
    if (rectangle->x == 0 || rectangle->y == 0 ||
        (int64_t)rectangle->x + rectangle->width >= map->width ||
        (int64_t)rectangle->y + rectangle->height >= map->height) {
        return 0;
    }
    corner_x[0] = corner_x[2] = rectangle->x - 1;
    corner_x[1] = corner_x[3] = rectangle->x + rectangle->width;
    corner_y[0] = corner_y[1] = rectangle->y - 1;
    corner_y[2] = corner_y[3] = rectangle->y + rectangle->height;
    for (i = 0; i < 4; ++i) {
        size_t index = (size_t)corner_y[i] * map->width + corner_x[i];
        int property;

        if (!cg_map_tiles_get(tiles, map->tiles[index], 2, &property) ||
            property != 1 || map->objects[index] != 0) {
            return 0;
        }
    }
    for (i = 0; i < 4; ++i) {
        int horizontal = i < 2;
        int edge_x = horizontal ? rectangle->x : corner_x[i - 2];
        int edge_y = horizontal ? corner_y[i * 2] : rectangle->y;
        int length = horizontal ? rectangle->width : rectangle->height;
        size_t base = (size_t)edge_y * map->width + edge_x;
        int property;
        int passable = cg_map_tiles_get(tiles, map->tiles[base], 2, &property) &&
                       property == 1;
        int state = 0;
        int j;

        for (j = 0; j < length; ++j) {
            size_t index = base + (horizontal ? (size_t)j : (size_t)j * map->width);
            int value = passable && map->objects[index] == 0 ? 1 : 2;

            state |= value;
        }
        edges[i] = state;
        if (state == 3) {
            return 0;
        }
    }
    return (edges[0] != 2 || edges[1] != 2) && (edges[2] != 2 || edges[3] != 2);
}

int cg_dungeon_decoration_apply(cg_map_file *map, const cg_dungeon_room *rectangle,
                                 uint16_t image, int ground_mode)
{
    size_t anchor;
    int x;
    int y;

    if (map == NULL || rectangle == NULL || map->tiles == NULL || map->objects == NULL ||
        map->width == 0 || map->height == 0 ||
        map->cell_count != (size_t)map->width * map->height ||
        !decoration_bounds(map, rectangle)) {
        return 0;
    }
    anchor = (size_t)(rectangle->y + rectangle->height - 1) * map->width + rectangle->x;
    if (ground_mode != 0) {
        map->tiles[anchor] = image;
        return 1;
    }
    map->objects[anchor] = image;
    map->tiles[anchor] = UINT16_MAX;
    for (y = 0; y < rectangle->height; ++y) {
        for (x = 0; x < rectangle->width; ++x) {
            map->tiles[(size_t)(rectangle->y + y) * map->width + rectangle->x + x] =
                UINT16_MAX - 1;
        }
    }
    return 1;
}

int cg_dungeon_decoration_restore(cg_map_file *map, const cg_dungeon_room *rectangles,
                                   size_t count, uint16_t ground)
{
    size_t i;

    if (map == NULL || map->tiles == NULL || map->width == 0 || map->height == 0 ||
        map->cell_count != (size_t)map->width * map->height ||
        (count != 0 && rectangles == NULL)) {
        return 0;
    }
    for (i = 0; i < count; ++i) {
        if (!decoration_bounds(map, &rectangles[i])) {
            return 0;
        }
    }
    for (i = 0; i < count; ++i) {
        const cg_dungeon_room *rectangle = &rectangles[i];
        int x;
        int y;

        for (y = 0; y < rectangle->height; ++y) {
            for (x = 0; x < rectangle->width; ++x) {
                size_t index = (size_t)(rectangle->y + y) * map->width + rectangle->x + x;

                if (map->tiles[index] == UINT16_MAX - 1) {
                    map->tiles[index] = ground;
                }
            }
        }
    }
    return 1;
}

int cg_dungeon_decorate_rooms(cg_dungeon_random *random, const cg_dungeon_room *rooms,
                              size_t room_count, cg_map_file *map, const cg_map_tiles *tiles,
                              const int *occupied, size_t occupied_count, uint16_t ground,
                              cg_dungeon_decoration *decorations, size_t decoration_count,
                              cg_dungeon_decoration_group *groups, size_t group_count)
{
    cg_dungeon_room rectangles[1000];
    size_t room_index;
    size_t i;

    if (random == NULL || random->state == 0 || random->state >= 2147483647u ||
        rooms == NULL || map == NULL || tiles == NULL || map->tiles == NULL ||
        map->objects == NULL || map->width == 0 || map->height == 0 ||
        map->cell_count != (size_t)map->width * map->height ||
        (occupied_count != 0 && occupied == NULL) || occupied_count > SIZE_MAX / 2 ||
        decorations == NULL || groups == NULL || group_count > 10 || decoration_count > 10) {
        return -1;
    }
    for (i = 0; i < group_count; ++i) {
        size_t j;

        if (groups[i].count > 10) return -1;
        for (j = 0; j < groups[i].count; ++j) {
            if (groups[i].decorations[j] < 0 ||
                (size_t)groups[i].decorations[j] >= decoration_count) return -1;
        }
    }
    for (room_index = 0; room_index < room_count && group_count != 0; ++room_index) {
        cg_dungeon_decoration_group *group = NULL;
        size_t rectangle_count = 0;
        size_t cursor = 0;

        for (i = 0; i < group_count; ++i) {
            if (groups[i].forced > 0) {
                --groups[i].forced;
                group = &groups[i];
                break;
            }
        }
        if (group == NULL) {
            int roll;
            int64_t remaining;

            cg_dungeon_random_range(random, 1, 100, &roll);
            remaining = roll;
            for (i = 0; i < group_count; ++i) {
                if (remaining <= groups[i].weight) {
                    group = &groups[i];
                    break;
                }
                remaining -= groups[i].weight;
            }
        }
        if (group == NULL || group->count == 0) continue;
        for (i = 0; i < group->count; ++i) {
            cg_dungeon_decoration *decoration = &decorations[group->decorations[i]];

            if (!cg_dungeon_decoration_count(&rooms[room_index], decoration->amount,
                                              &decoration->remaining)) return -1;
        }
        for (;;) {
            cg_dungeon_decoration *decoration = NULL;
            cg_dungeon_room rectangle;
            int result;

            for (i = 0; i < group->count; ++i) {
                size_t next = (cursor + i + 1) % group->count;
                cg_dungeon_decoration *candidate = &decorations[group->decorations[next]];

                if (candidate->remaining > 0) {
                    cursor = next;
                    decoration = candidate;
                    break;
                }
            }
            if (decoration == NULL) break;
            --decoration->remaining;
            if (decoration->width >= rooms[room_index].width ||
                decoration->height >= rooms[room_index].height) {
                decoration->remaining = 0;
                continue;
            }
            rectangle.width = decoration->width;
            rectangle.height = decoration->height;
            result = cg_dungeon_decoration_rectangle(random, &rooms[room_index], map, tiles,
                                                     rectangle.width, rectangle.height,
                                                     occupied, occupied_count,
                                                     &rectangle.x, &rectangle.y);
            if (result < 0) return -1;
            if (result == 0) continue;
            if (decoration->surroundings == 0) {
                result = cg_dungeon_decoration_surroundings(map, tiles, &rectangle);
                if (result < 0) return -1;
                if (result == 0) continue;
            }
            if (!cg_dungeon_decoration_apply(map, &rectangle, (uint16_t)decoration->image,
                                             decoration->ground_mode)) return -1;
            if (decoration->ground_mode == 0) {
                rectangles[rectangle_count++] = rectangle;
                if (rectangle_count == 1000) break;
            }
        }
        if (!cg_dungeon_decoration_restore(map, rectangles, rectangle_count, ground)) return -1;
    }
    return 1;
}

int cg_dungeon_finish_floor(cg_dungeon_floor_context *context)
{
    cg_dungeon_border_rule_context rule;
    cg_map_file *map;
    int result;
    int i;

    if (context == NULL || context->random == NULL || context->shuffle_random == NULL ||
        context->map == NULL || context->tiles == NULL || context->border == NULL ||
        context->rooms == NULL || context->room_kinds == NULL || context->room_count > 1019 ||
        context->occupied_count > 64 || context->decorations == NULL ||
        context->groups == NULL || context->decoration_count > 10 || context->group_count > 10) {
        return -1;
    }
    map = context->map;
    if (!cg_dungeon_fill_background(context->random, map->width, map->height,
                                    context->background_ground, context->background_object,
                                    map->tiles, map->objects, map->cell_count)) {
        return -1;
    }
    rule.border = context->border;
    rule.random = cg_dungeon_border_mt_random;
    rule.random_context = context->shuffle_random;
    result = cg_dungeon_apply_autotiles(map->width, map->height, map->tiles, map->objects,
                                        map->cell_count, cg_dungeon_border_rule, &rule);
    if (result != 1) return result < 0 ? -1 : 0;
    result = cg_dungeon_place_stairs(context->random, context->shuffle_random,
                                     context->rooms, context->room_kinds, context->room_count,
                                     map, context->tiles, context->special_wall,
                                     context->margin_x_tile, context->margin_y_tile,
                                     context->occupied, &context->occupied_count, context->stairs);
    if (result != 1) return result;
    if (cg_map_file_set_dungeon_encounter(map, context->encounter_index) != CG_MAP_OK) return -1;
    for (i = 0; i < 9; ++i) {
        int *position = &context->special_positions[i * 2];

        position[0] = -1;
        position[1] = -1;
        if (context->special_enabled[i] == 0) continue;
        result = cg_dungeon_place_special(context->random, context->shuffle_random,
                                          context->rooms, context->room_kinds,
                                          context->room_count, map, context->tiles,
                                          context->special_wall, context->margin_x_tile,
                                          context->margin_y_tile, context->occupied,
                                          &context->occupied_count, position);
        if (result != 1) return result;
    }
    return cg_dungeon_decorate_rooms(context->random, context->rooms, context->room_count,
                                      map, context->tiles, context->occupied,
                                      context->occupied_count, context->room_ground,
                                      context->decorations, context->decoration_count,
                                      context->groups, context->group_count);
}

int cg_dungeon_apply_autotiles(int width, int height, uint16_t *tiles,
                               uint16_t *objects, size_t count,
                               cg_dungeon_autotile_rule rule, void *context)
{
    int pass;
    int x;
    int y;

    if (width < 1 || height < 1 || tiles == NULL || objects == NULL || rule == NULL ||
        (size_t)width > SIZE_MAX / (size_t)height || count != (size_t)width * height) {
        return -1;
    }
    for (pass = 0; pass < 2; ++pass) {
        uint16_t *layer = pass == 0 ? tiles : objects;

        for (y = 1; y < height - 1; ++y) {
            for (x = 1; x < width - 1; ++x) {
                int neighborhood[9];
                int dx;
                int dy;
                int result;
                int status;
                size_t index = (size_t)y * width + x;

                for (dy = -1; dy <= 1; ++dy) {
                    for (dx = -1; dx <= 1; ++dx) {
                        neighborhood[(dy + 1) * 3 + dx + 1] =
                            layer[(size_t)(y + dy) * width + (size_t)(x + dx)];
                    }
                }
                status = rule(context, neighborhood, &result);
                if (status != 1) {
                    return status;
                }
                if ((result >= 1001 && result <= 9999) ||
                    (result >= 220000 && result <= 229999)) {
                    tiles[index] = (uint16_t)result;
                    if (pass == 1) {
                        objects[index] = 0;
                    }
                } else if ((result >= 10000 && result <= 19999) ||
                           (pass == 1 && result >= 230000 && result <= 239999)) {
                    objects[index] = (uint16_t)result;
                }
            }
        }
    }
    return 1;
}

int cg_dungeon_fill_background(cg_dungeon_random *random, int width, int height,
                                uint16_t ground, uint16_t object, uint16_t *tiles,
                                uint16_t *objects, size_t count)
{
    int x;
    int y;

    if (random == NULL || random->state == 0 || random->state >= 2147483647u ||
        width < 1 || height < 1 || tiles == NULL || objects == NULL ||
        (size_t)width > SIZE_MAX / (size_t)height ||
        count != (size_t)width * height) {
        return 0;
    }
    for (x = 0; x < width; ++x) {
        for (y = 0; y < height; ++y) {
            size_t index = (size_t)y * width + x;

            if (tiles[index] == 0) {
                int choice;

                tiles[index] = ground;
                cg_dungeon_random_range(random, 0, 5, &choice);
                if (choice == 0) {
                    objects[index] = object;
                }
            }
        }
    }
    return 1;
}

int cg_dungeon_boundary_cell(cg_map_file *map, int x, int y, int direction, int endpoint,
                              uint16_t ground, uint16_t wall, uint16_t corner_wall)
{
    int outside_x = x;
    int outside_y = y;
    int tangent_x;
    int tangent_y;
    int exposed = 0;
    size_t index;

    if (map == NULL || map->tiles == NULL || map->objects == NULL ||
        map->width < 3 || map->height < 3 ||
        map->cell_count != (size_t)map->width * map->height ||
        x < 1 || y < 1 || x >= map->width - 1 || y >= map->height - 1 ||
        direction < 1 || direction > 4) {
        return -1;
    }
    index = (size_t)y * map->width + x;
    if (endpoint != 0) {
        int dx;
        int dy;

        for (dy = -1; dy <= 1 && !exposed; ++dy) {
            for (dx = -1; dx <= 1; ++dx) {
                if ((dx != 0 || dy != 0) &&
                    map->tiles[(size_t)(y + dy) * map->width + x + dx] == 0) {
                    exposed = 1;
                    break;
                }
            }
        }
        if (exposed) {
            if (corner_wall == 0) {
                map->tiles[index] = 0;
            } else {
                map->tiles[index] = ground;
                map->objects[index] = corner_wall;
            }
        }
        return exposed;
    }
    if (direction == 1) --outside_y;
    if (direction == 2) ++outside_x;
    if (direction == 3) ++outside_y;
    if (direction == 4) --outside_x;
    tangent_x = direction == 1 || direction == 3;
    tangent_y = !tangent_x;
    if (map->tiles[(size_t)outside_y * map->width + outside_x] == 0) {
        if (wall == 0) {
            map->tiles[index] = 0;
        } else {
            map->tiles[index] = ground;
            map->objects[index] = wall;
        }
        return 1;
    }
    if (map->tiles[(size_t)(outside_y - tangent_y) * map->width + outside_x - tangent_x] == 0 ||
        map->tiles[(size_t)(outside_y + tangent_y) * map->width + outside_x + tangent_x] == 0) {
        if (corner_wall != 0) {
            map->tiles[index] = ground;
            map->objects[index] = corner_wall;
        }
        return 1;
    }
    return 0;
}

int cg_dungeon_boundary_segment(cg_map_file *map, const cg_dungeon_room *room, int direction,
                                 uint16_t ground, uint16_t wall, uint16_t corner_wall,
                                 int variation, cg_dungeon_random *random)
{
    int horizontal;
    int length;
    int previous = 0;
    int countdown = 0;
    int shifted = 0;
    int step;

    if (map == NULL || room == NULL || map->tiles == NULL || map->objects == NULL ||
        map->width < 3 || map->height < 3 ||
        map->cell_count != (size_t)map->width * map->height ||
        direction < 1 || direction > 4 || room->x < 1 || room->y < 1 ||
        room->width < 1 || room->height < 1 ||
        (int64_t)room->x + room->width >= map->width ||
        (int64_t)room->y + room->height >= map->height ||
        (variation != 0 && (random == NULL || random->state == 0 ||
                            random->state >= 2147483647u))) {
        return 0;
    }
    horizontal = direction == 1 || direction == 3;
    length = horizontal ? room->width : room->height;
    for (step = 0; step < length; ++step) {
        int x = direction == 2 ? room->x + room->width - 1 : room->x;
        int y = direction == 3 ? room->y + room->height - 1 : room->y;
        int outside_x;
        int outside_y;
        int outside_open;
        int exposed;
        int endpoint = step == 0 || step == length - 1;

        if (direction == 1) x += step;
        if (direction == 2) y += step;
        if (direction == 3) x += length - step - 1;
        if (direction == 4) y += length - step - 1;
        outside_x = x + (direction == 2) - (direction == 4);
        outside_y = y + (direction == 3) - (direction == 1);
        outside_open = map->tiles[(size_t)outside_y * map->width + outside_x] == 0;
        exposed = cg_dungeon_boundary_cell(map, x, y, direction, endpoint,
                                            ground, wall, corner_wall);
        if (exposed < 0) return 0;
        if (variation != 0 && !endpoint && outside_open && previous &&
            step > 2 && step < length - 3) {
            int move = 0;

            if (countdown < 1) {
                int choice;

                cg_dungeon_random_range(random, 0, 1, &choice);
                if (choice == 1) {
                    countdown = shifted ? countdown - 1 : 1;
                    move = 1;
                } else if (shifted) {
                    shifted = 0;
                    countdown = 1;
                } else {
                    --countdown;
                }
            } else {
                --countdown;
                move = shifted;
            }
            if (move) {
                size_t index = (size_t)y * map->width + x;
                size_t inside = (size_t)(y - (outside_y - y)) * map->width +
                                (size_t)(x - (outside_x - x));

                map->tiles[index] = 0;
                map->objects[index] = 0;
                if (wall == 0) {
                    map->tiles[inside] = 0;
                } else {
                    map->tiles[inside] = ground;
                    map->objects[inside] = wall;
                }
                shifted = 1;
            }
        }
        previous = endpoint && step == length - 1 ? 1 : exposed;
    }
    return 1;
}

int cg_dungeon_boundary_special(cg_map_file *map, const cg_dungeon_room *room, int direction,
                                 uint16_t ground, uint16_t wall, cg_dungeon_random *random,
                                 int *continuation)
{
    int horizontal;
    int length;
    int start;
    int end;
    int increment;
    int perpendicular;
    int inward;
    int perpendicular_low;
    int perpendicular_high;
    int pivot;
    int target;
    int countdown = 0;
    int shifted = 0;
    int step;

    if (map == NULL || room == NULL || random == NULL || continuation == NULL ||
        random->state == 0 || random->state >= 2147483647u ||
        map->tiles == NULL || map->objects == NULL || map->width < 3 || map->height < 3 ||
        map->cell_count != (size_t)map->width * map->height || direction < 1 || direction > 4 ||
        room->x < 1 || room->y < 1 || room->width < 5 || room->height < 5 ||
        (int64_t)room->x + room->width >= map->width ||
        (int64_t)room->y + room->height >= map->height) return 0;
    horizontal = direction == 1 || direction == 3;
    length = horizontal ? room->width : room->height;
    increment = direction <= 2 ? 1 : -1;
    start = horizontal ? room->x : room->y;
    end = start + length - 1;
    if (increment < 0) {
        int value = start;
        start = end;
        end = value;
    }
    perpendicular = horizontal ? room->y : room->x;
    if (direction == 2) perpendicular += room->width - 1;
    if (direction == 3) perpendicular += room->height - 1;
    inward = direction == 1 || direction == 4 ? 1 : -1;
    perpendicular_low = (horizontal ? room->y : room->x) + 2;
    perpendicular_high = (horizontal ? room->y + room->height : room->x + room->width) -
                         (direction == 1 ? 2 : 3);
    cg_dungeon_random_range(random, (start < end ? start : end) + 2,
                            (start > end ? start : end) - 2, &pivot);
    cg_dungeon_random_range(random, perpendicular_low, perpendicular_high, &target);
    for (step = 0; step < length; ++step) {
        int along = start + step * increment;
        int x = horizontal ? along : perpendicular;
        int y = horizontal ? perpendicular : along;
        int past_pivot = increment > 0 ? along >= pivot : along <= pivot;
        int need_move = inward > 0 ? perpendicular < target : perpendicular > target;
        size_t index = (size_t)y * map->width + x;

        if (past_pivot && need_move) {
            int choice;

            cg_dungeon_random_range(random, 0, 1, &choice);
            if (choice != 0) {
                int remaining;

                for (remaining = step; remaining < length; ++remaining) {
                    int axis = start + remaining * increment;
                    int clear_x = horizontal ? axis : perpendicular;
                    int clear_y = horizontal ? perpendicular : axis;

                    map->tiles[(size_t)clear_y * map->width + clear_x] = 0;
                }
                perpendicular += inward;
                x = horizontal ? along : perpendicular;
                y = horizontal ? perpendicular : along;
                index = (size_t)y * map->width + x;
            }
        } else if (!past_pivot && step > 2 &&
                   (increment > 0 ? along < pivot - 2 : along > pivot + 2)) {
            int move = 0;

            if (countdown < 1) {
                int choice;

                cg_dungeon_random_range(random, 0, 1, &choice);
                if (choice == 1) {
                    countdown = shifted ? countdown - 1 : 1;
                    move = 1;
                } else if (shifted) {
                    shifted = 0;
                    countdown = 1;
                } else {
                    --countdown;
                }
            } else {
                --countdown;
                move = shifted;
            }
            if (move) {
                size_t inside = horizontal ? (size_t)(y + inward) * map->width + x :
                                               (size_t)y * map->width + x + inward;

                map->tiles[index] = 0;
                map->objects[index] = 0;
                if (wall == 0) map->tiles[inside] = 0;
                else {
                    map->tiles[inside] = ground;
                    map->objects[inside] = wall;
                }
                shifted = 1;
                continue;
            }
        }
        if (wall == 0) map->tiles[index] = 0;
        else {
            map->tiles[index] = ground;
            map->objects[index] = wall;
        }
    }
    *continuation = perpendicular;
    return 1;
}

int cg_dungeon_apply_room_boundaries(cg_map_file *map, const cg_dungeon_room *rooms,
                                     size_t room_count, uint16_t ground,
                                     const uint16_t walls[4], uint16_t corner_wall)
{
    size_t i;

    if (map == NULL || map->tiles == NULL || map->objects == NULL || rooms == NULL ||
        walls == NULL || map->width < 3 || map->height < 3 ||
        map->cell_count != (size_t)map->width * map->height) {
        return 0;
    }
    for (i = 0; i < room_count; ++i) {
        const cg_dungeon_room *room = &rooms[i];
        int direction;

        if (room->x < 1 || room->y < 1 || room->width < 1 || room->height < 1 ||
            (int64_t)room->x + room->width >= map->width ||
            (int64_t)room->y + room->height >= map->height) {
            return 0;
        }
        for (direction = 1; direction <= 4; ++direction) {
            if (!cg_dungeon_boundary_segment(map, room, direction, ground,
                                             walls[direction - 1], corner_wall, 0, NULL)) return 0;
        }
    }
    return 1;
}

int cg_dungeon_border_direction(cg_dungeon_mt_random *random, const cg_dungeon_room *room,
                                 const cg_dungeon_room_links *links, int room_kind,
                                 int enabled, int minimum, int *direction)
{
    int choices[4];
    size_t count = 0;
    size_t i;

    if (random == NULL || random->index > 624 || room == NULL || links == NULL ||
        direction == NULL) {
        return 0;
    }
    *direction = 0;
    if (enabled == 0 || room_kind != 0 || room->width < minimum || room->height < minimum) {
        return 1;
    }
    for (i = 0; i < 4; ++i) {
        if (links->directions[i] == 0) {
            choices[count++] = (int)i + 1;
        }
    }
    if (count != 0) {
        if (!cg_dungeon_mt_shuffle(random, choices, count, count * 2)) {
            return 0;
        }
        *direction = choices[0];
    }
    return 1;
}

int cg_dungeon_apply_room_boundaries_varied(cg_map_file *map, const cg_dungeon_room *rooms,
                                            const cg_dungeon_room_links *links,
                                            const int *room_kinds, size_t room_count,
                                            uint16_t ground, const uint16_t walls[4],
                                            uint16_t corner_wall, int enabled, int minimum,
                                            cg_dungeon_random *random,
                                            cg_dungeon_mt_random *shuffle_random)
{
    size_t i;

    if (map == NULL || rooms == NULL || links == NULL || room_kinds == NULL || walls == NULL ||
        random == NULL || shuffle_random == NULL) return 0;
    for (i = 0; i < room_count; ++i) {
        int selected;
        int continuation = 0;
        int start;
        int step;

        if (!cg_dungeon_border_direction(shuffle_random, &rooms[i], &links[i], room_kinds[i],
                                          enabled, minimum, &selected)) return 0;
        start = selected == 0 ? 1 : selected;
        for (step = 0; step < 4; ++step) {
            int direction = (start - 1 + step) % 4 + 1;

            if (selected != 0 && step == 0) {
                if (!cg_dungeon_boundary_special(map, &rooms[i], direction, ground,
                                                 walls[direction - 1], random,
                                                 &continuation)) return 0;
            } else {
                cg_dungeon_room segment = rooms[i];

                if (selected != 0 && step == 1) {
                    if (selected == 1) {
                        segment.height = segment.y + segment.height - continuation;
                        segment.y = continuation;
                    } else if (selected == 2) {
                        segment.width = continuation - segment.x + 1;
                    } else if (selected == 3) {
                        segment.height = continuation - segment.y + 1;
                    } else {
                        segment.width = segment.x + segment.width - continuation;
                        segment.x = continuation;
                    }
                }
                if (!cg_dungeon_boundary_segment(map, &segment, direction, ground,
                                                  walls[direction - 1], corner_wall,
                                                  enabled, random)) return 0;
            }
        }
    }
    return 1;
}

int cg_dungeon_rooms_connected(const cg_dungeon_room_links *links, size_t count,
                               unsigned char *visited, size_t visited_capacity)
{
    size_t i;
    size_t completed = 0;

    if (count == 0) {
        return 1;
    }
    if (links == NULL || visited == NULL || count > 1019 || visited_capacity < count) {
        return -1;
    }
    memset(visited, 0, count);
    visited[0] = 1;
    i = 0;
    while (i < count) {
        if (visited[i] == 1) {
            size_t j;

            if (links[i].count > 1020) {
                return -1;
            }
            for (j = 0; j < links[i].count; ++j) {
                int neighbor = links[i].neighbors[j];

                if (neighbor < 0 || (size_t)neighbor >= count) {
                    return -1;
                }
                if (visited[neighbor] == 0) {
                    visited[neighbor] = 1;
                }
            }
            visited[i] = 2;
            ++completed;
            i = 0;
        } else {
            ++i;
        }
    }
    for (i = 0; i < count; ++i) {
        visited[i] = visited[i] == 2;
    }
    return completed == count;
}

int cg_dungeon_connect_corridor(cg_dungeon_room *rooms, cg_dungeon_room_links *links,
                                 size_t capacity, size_t *count, size_t source,
                                 size_t target, const cg_dungeon_corridor_candidate *candidate,
                                 int map_width, int map_height, uint16_t *tiles,
                                 size_t tile_count, uint16_t tile)
{
    cg_dungeon_room bounds;
    size_t index;
    int x;
    int y;
    int opposite;

    if (rooms == NULL || links == NULL || count == NULL || candidate == NULL ||
        tiles == NULL || source >= *count || target >= *count || source == target ||
        *count >= capacity || *count >= 1019 || candidate->direction < 1 ||
        candidate->direction > 4 || map_width < 1 || map_height < 1 ||
        (size_t)map_width > SIZE_MAX / (size_t)map_height ||
        tile_count != (size_t)map_width * map_height ||
        links[source].count >= 1020 || links[target].count >= 1020) {
        return 0;
    }
    bounds = candidate->bounds;
    if (bounds.x < 0 || bounds.y < 0 || bounds.width < 1 || bounds.height < 1 ||
        (int64_t)bounds.x + bounds.width > map_width ||
        (int64_t)bounds.y + bounds.height > map_height) {
        return 0;
    }
    index = *count;
    opposite = (candidate->direction + 1) % 4;
    rooms[index] = bounds;
    memset(&links[index], 0, sizeof(links[index]));
    links[source].directions[candidate->direction - 1] = 1;
    links[source].neighbors[links[source].count++] = (int)index;
    links[index].neighbors[links[index].count++] = (int)source;
    links[index].neighbors[links[index].count++] = (int)target;
    links[index].directions[candidate->direction - 1] = 1;
    links[index].directions[opposite] = 1;
    links[target].neighbors[links[target].count++] = (int)index;
    links[target].directions[opposite] = 1;
    *count = index + 1;
    for (x = bounds.x; x < bounds.x + bounds.width; ++x) {
        for (y = bounds.y; y < bounds.y + bounds.height; ++y) {
            tiles[(size_t)y * map_width + x] = tile;
        }
    }
    return 1;
}

static int corridor_trace(const cg_dungeon_room *rooms, size_t count,
                          size_t source, int direction, int start, int width,
                          int minimum, int map_width, int map_height,
                          const unsigned char *visited, cg_dungeon_room *bounds)
{
    int vertical;
    int step;
    int64_t initial;
    int64_t ray;
    int64_t limit;
    size_t i;

    if (rooms == NULL || count > INT_MAX || source >= count || direction < 0 ||
        direction > 3 || start < 0 || width < 1 || minimum < 1 ||
        map_width < 1 || map_height < 1) {
        return -1;
    }
    vertical = direction == 0 || direction == 2;
    step = direction == 1 || direction == 2 ? 1 : -1;
    limit = vertical ? map_height : map_width;
    if ((int64_t)start + width > (vertical ? map_width : map_height)) {
        return -1;
    }
    initial = vertical ? rooms[source].y : rooms[source].x;
    if (step > 0) {
        initial += vertical ? rooms[source].height : rooms[source].width;
    }
    initial += step;
    for (ray = initial; ray > 0 && ray < limit; ray += step) {
        for (i = 0; i < count; ++i) {
            int64_t along = vertical ? rooms[i].y : rooms[i].x;
            int64_t along_size = vertical ? rooms[i].height : rooms[i].width;
            int64_t cross = vertical ? rooms[i].x : rooms[i].y;
            int64_t cross_size = vertical ? rooms[i].width : rooms[i].height;
            int64_t lo = cross > start ? cross : start;
            int64_t hi = cross + cross_size < (int64_t)start + width ?
                         cross + cross_size : (int64_t)start + width;

            if (ray >= along && ray < along + along_size && hi > lo) {
                if (ray != initial && hi - lo >= minimum &&
                    (visited == NULL || visited[i] == 0)) {
                    if (bounds != NULL) {
                        int64_t origin = step > 0 ? initial - 1 : ray + 1;
                        int64_t end = step > 0 ? ray : initial + 1;

                        bounds->x = vertical ? start : (int)origin;
                        bounds->y = vertical ? (int)origin : start;
                        bounds->width = vertical ? width : (int)(end - origin);
                        bounds->height = vertical ? (int)(end - origin) : width;
                    }
                    return (int)i;
                }
                break;
            }
        }
        for (i = 0; i < count; ++i) {
            int64_t along = vertical ? rooms[i].y : rooms[i].x;
            int64_t along_size = vertical ? rooms[i].height : rooms[i].width;
            int64_t cross = vertical ? rooms[i].x : rooms[i].y;
            int64_t cross_size = vertical ? rooms[i].width : rooms[i].height;
            int64_t left = (int64_t)start - 1;
            int64_t right = (int64_t)start + width;

            if (ray >= along && ray < along + along_size &&
                ((left >= cross && left < cross + cross_size) ||
                 (right >= cross && right < cross + cross_size))) {
                return -1;
            }
        }
    }
    return -1;
}

int cg_dungeon_corridor_trace(const cg_dungeon_room *rooms, size_t count,
                             size_t source, int direction, int start, int width,
                             int minimum, int map_width, int map_height,
                             cg_dungeon_room *bounds)
{
    return corridor_trace(rooms, count, source, direction, start, width, minimum,
                          map_width, map_height, NULL, bounds);
}

static int corridor_candidates(cg_dungeon_mt_random *random, int start, size_t length,
                               int *values, size_t capacity, size_t *count)
{
    size_t i;

    if (random == NULL || values == NULL || count == NULL || random->index > 624 ||
        length > capacity || (length != 0 && (int64_t)start + (int64_t)length - 1 > INT_MAX)) {
        return 0;
    }
    for (i = 0; i < length; ++i) {
        values[i] = (int)((int64_t)start + (int64_t)i);
    }
    if (length != 0 && !cg_dungeon_mt_shuffle(random, values, length, length)) {
        return 0;
    }
    *count = length;
    return 1;
}

int cg_dungeon_corridor_widths(cg_dungeon_mt_random *random, int room_size,
                               int minimum, int *values, size_t capacity,
                               size_t *count)
{
    size_t length = room_size > 2 ? (size_t)room_size - 2 : 0;

    if (length > 1024) {
        return 0;
    }
    return corridor_candidates(random, minimum, length, values, capacity, count);
}

int cg_dungeon_corridor_positions(cg_dungeon_mt_random *random, int start,
                                  int room_size, int corridor_width, int *values,
                                  size_t capacity, size_t *count)
{
    int64_t last = (int64_t)room_size - corridor_width;
    size_t length;

    if (last >= 2048) {
        return 0;
    }
    length = last < 0 ? 0 : (size_t)last + 1;
    return corridor_candidates(random, start, length, values, capacity, count);
}

int cg_dungeon_room_directions(cg_dungeon_mt_random *random, size_t connections,
                                int directions[4])
{
    size_t i;

    if (random == NULL || directions == NULL || random->index > 624 ||
        connections != 0) {
        return 0;
    }
    for (i = 0; i < 4; ++i) {
        directions[i] = (int)i;
    }
    return cg_dungeon_mt_shuffle(random, directions, 4, 10);
}

static int find_corridor(cg_dungeon_mt_random *random,
                         const cg_dungeon_room *rooms, size_t count,
                         size_t source, size_t connections, const unsigned char *visited,
                         int minimum, int map_width, int map_height,
                         cg_dungeon_corridor_candidate *candidate)
{
    int directions[4];
    int widths[1024];
    int positions[2048];
    size_t d;

    if (random == NULL || rooms == NULL || source >= count || candidate == NULL ||
        minimum < 1 || map_width < 1 || map_height < 1 ||
        !cg_dungeon_room_directions(random, visited == NULL ? connections : 0, directions)) {
        return -1;
    }
    for (d = 0; d < 4; ++d) {
        int direction = directions[d];
        int vertical = direction == 0 || direction == 2;
        int room_size = vertical ? rooms[source].width : rooms[source].height;
        int start = vertical ? rooms[source].x : rooms[source].y;
        size_t width_count;
        size_t w;

        if (!cg_dungeon_corridor_widths(random, room_size, minimum, widths,
                                        sizeof(widths) / sizeof(widths[0]), &width_count)) {
            return -1;
        }
        for (w = 0; w < width_count; ++w) {
            size_t position_count;
            size_t p;

            if (widths[w] > room_size) {
                continue;
            }
            if (!cg_dungeon_corridor_positions(random, start, room_size, widths[w],
                                               positions, sizeof(positions) / sizeof(positions[0]),
                                               &position_count)) {
                return -1;
            }
            for (p = 0; p < position_count; ++p) {
                cg_dungeon_room bounds;
                int target = corridor_trace(rooms, count, source, direction,
                                            positions[p], widths[w], minimum,
                                            map_width, map_height, visited, &bounds);

                if (target >= 0) {
                    candidate->direction = direction + 1;
                    candidate->start = positions[p];
                    candidate->width = widths[w];
                    candidate->bounds = bounds;
                    return target;
                }
            }
        }
    }
    return -1;
}

int cg_dungeon_find_corridor(cg_dungeon_mt_random *random,
                             const cg_dungeon_room *rooms, size_t count,
                             size_t source, size_t connections, int minimum,
                             int map_width, int map_height,
                             cg_dungeon_corridor_candidate *candidate)
{
    return find_corridor(random, rooms, count, source, connections, NULL, minimum,
                         map_width, map_height, candidate);
}

int cg_dungeon_find_bridge(cg_dungeon_mt_random *random,
                           const cg_dungeon_room *rooms, size_t count,
                           size_t source, const unsigned char *visited, int minimum,
                           int map_width, int map_height,
                           cg_dungeon_corridor_candidate *candidate)
{
    if (visited == NULL || source >= count || visited[source] == 0) {
        return -1;
    }
    return find_corridor(random, rooms, count, source, 0, visited, minimum,
                         map_width, map_height, candidate);
}

int cg_dungeon_connect_initial_rooms(cg_dungeon_mt_random *random,
                                     cg_dungeon_room *rooms, cg_dungeon_room_links *links,
                                     size_t capacity, size_t *count, int minimum,
                                     int map_width, int map_height, uint16_t *tiles,
                                     size_t tile_count, uint16_t tile)
{
    size_t current = 0;

    if (random == NULL || random->index > 624 || rooms == NULL || links == NULL ||
        count == NULL || *count > capacity || *count > 1019 || minimum < 1 ||
        map_width < 1 || map_height < 1 || tiles == NULL ||
        (size_t)map_width > SIZE_MAX / (size_t)map_height ||
        tile_count != (size_t)map_width * map_height) {
        return 0;
    }
    while (current < *count) {
        cg_dungeon_corridor_candidate candidate;
        int target = cg_dungeon_find_corridor(random, rooms, *count, current,
                                               links[current].count, minimum,
                                               map_width, map_height, &candidate);

        if (target < 0) {
            ++current;
            continue;
        }
        if (!cg_dungeon_connect_corridor(rooms, links, capacity, count, current,
                                         (size_t)target, &candidate, map_width, map_height,
                                         tiles, tile_count, tile)) {
            return 0;
        }
        current = 0;
    }
    return 1;
}

int cg_dungeon_connect_components(cg_dungeon_mt_random *random,
                                   cg_dungeon_room *rooms, cg_dungeon_room_links *links,
                                   size_t capacity, size_t *count, int minimum,
                                   int map_width, int map_height, uint16_t *tiles,
                                   size_t tile_count, uint16_t tile,
                                   unsigned char *visited, size_t visited_capacity)
{
    int connected;

    if (random == NULL || random->index > 624 || rooms == NULL || links == NULL ||
        count == NULL || *count > capacity || *count > 1019 || minimum < 1 ||
        map_width < 1 || map_height < 1 || tiles == NULL || visited == NULL ||
        visited_capacity < *count || (size_t)map_width > SIZE_MAX / (size_t)map_height ||
        tile_count != (size_t)map_width * map_height) {
        return -1;
    }
    for (;;) {
        size_t source;
        int added = 0;

        connected = cg_dungeon_rooms_connected(links, *count, visited, visited_capacity);
        if (connected != 0) {
            return connected;
        }
        for (source = 0; source < *count; ++source) {
            cg_dungeon_corridor_candidate candidate;
            int target;

            if (visited[source] == 0) {
                continue;
            }
            target = cg_dungeon_find_bridge(random, rooms, *count, source, visited,
                                            minimum, map_width, map_height, &candidate);
            if (target < 0) {
                continue;
            }
            if (visited_capacity <= *count ||
                !cg_dungeon_connect_corridor(rooms, links, capacity, count, source,
                                             (size_t)target, &candidate, map_width, map_height,
                                             tiles, tile_count, tile)) {
                return -1;
            }
            added = 1;
            break;
        }
        if (!added) {
            return 0;
        }
    }
}

int cg_dungeon_place_rooms(cg_dungeon_random *random, int width, int height,
                           int min_width, int max_width, int min_height, int max_height,
                           uint16_t tile, uint16_t *tiles, size_t tile_count,
                           cg_dungeon_room rooms[20], size_t *room_count)
{
    size_t count = 0;
    int attempt;

    if (random == NULL || random->state == 0 || random->state >= 2147483647u ||
        tiles == NULL || rooms == NULL || room_count == NULL ||
        width < 1 || width > 65535 || height < 1 || height > 65535 ||
        min_width < 1 || min_width > 65535 || max_width < 1 || max_width > 65535 ||
        min_height < 1 || min_height > 65535 || max_height < 1 || max_height > 65535 ||
        (size_t)width > SIZE_MAX / (size_t)height ||
        (size_t)width * height > SIZE_MAX / sizeof(*tiles) ||
        tile_count != (size_t)width * height) {
        return 0;
    }
    memset(tiles, 0, tile_count * sizeof(*tiles));
    for (attempt = 0; attempt < 20; ++attempt) {
        int retries = 10;

        do {
            int room_width;
            int room_height;
            int x;
            int y;
            int xx;
            int yy;
            int overlap = 0;

            cg_dungeon_random_range(random, min_width, max_width, &room_width);
            cg_dungeon_random_range(random, min_height, max_height, &room_height);
            cg_dungeon_random_range(random, 3, width - room_width - 3, &x);
            cg_dungeon_random_range(random, 3, height - room_height - 3, &y);
            if (x < 3) {
                x = 3;
            }
            if (y < 3) {
                y = 3;
            }
            if (x + room_width + 3 > width || y + room_height + 3 > height) {
                break;
            }
            for (xx = x - 3; xx < x + room_width + 3 && !overlap; ++xx) {
                for (yy = y - 3; yy < y + room_height + 3; ++yy) {
                    if (tiles[(size_t)yy * width + xx] != 0) {
                        overlap = 1;
                        break;
                    }
                }
            }
            if (overlap) {
                --retries;
                continue;
            }
            rooms[count].x = x;
            rooms[count].y = y;
            rooms[count].width = room_width;
            rooms[count].height = room_height;
            ++count;
            for (xx = x; xx < x + room_width; ++xx) {
                for (yy = y; yy < y + room_height; ++yy) {
                    tiles[(size_t)yy * width + xx] = tile;
                }
            }
            break;
        } while (retries > 0);
    }
    *room_count = count;
    return 1;
}

int cg_dungeon_generate_layout(cg_dungeon_random *room_random,
                               cg_dungeon_mt_random *corridor_random,
                               int width, int height, int min_width, int max_width,
                               int min_height, int max_height, int corridor_minimum,
                               uint16_t tile, uint16_t *tiles, size_t tile_count,
                               cg_dungeon_room *rooms, cg_dungeon_room_links *links,
                               size_t capacity, size_t *count,
                               unsigned char *visited, size_t visited_capacity)
{
    if (room_random == NULL || corridor_random == NULL || corridor_random->index > 624 ||
        rooms == NULL || links == NULL || count == NULL || visited == NULL ||
        capacity < 20 || visited_capacity < (capacity < 1019 ? capacity : 1019) ||
        corridor_minimum < 1) {
        return -1;
    }
    if (!cg_dungeon_place_rooms(room_random, width, height, min_width, max_width,
                                min_height, max_height, tile, tiles, tile_count,
                                rooms, count)) {
        return -1;
    }
    memset(links, 0, *count * sizeof(*links));
    if (!cg_dungeon_connect_initial_rooms(corridor_random, rooms, links, capacity, count,
                                          corridor_minimum, width, height, tiles,
                                          tile_count, tile)) {
        return -1;
    }
    return cg_dungeon_connect_components(corridor_random, rooms, links, capacity, count,
                                         corridor_minimum, width, height, tiles, tile_count,
                                         tile, visited, visited_capacity);
}

int cg_dungeon_generate_layout_retry(cg_dungeon_random *room_random,
                                     cg_dungeon_mt_random *corridor_random,
                                     int width, int height, int min_width, int max_width,
                                     int min_height, int max_height, int corridor_minimum,
                                     uint16_t tile, uint16_t *tiles, size_t tile_count,
                                     cg_dungeon_room *rooms, cg_dungeon_room_links *links,
                                     size_t capacity, size_t *count,
                                     unsigned char *visited, size_t visited_capacity)
{
    int result;

    do {
        result = cg_dungeon_generate_layout(room_random, corridor_random, width, height,
                                            min_width, max_width, min_height, max_height,
                                            corridor_minimum, tile, tiles, tile_count,
                                            rooms, links, capacity, count,
                                            visited, visited_capacity);
    } while (result == 0);
    return result;
}

int cg_dungeon_generate_floor_ordinary(cg_dungeon_floor_context *context,
                                        int min_width, int max_width,
                                        int min_height, int max_height,
                                        cg_dungeon_room *rooms, cg_dungeon_room_links *links,
                                        size_t capacity, unsigned char *visited,
                                        size_t visited_capacity)
{
    cg_map_file *map;
    size_t count;
    int result;

    if (context == NULL || context->random == NULL || context->shuffle_random == NULL ||
        context->map == NULL || context->tiles == NULL || context->border == NULL ||
        context->room_kinds == NULL || context->decorations == NULL || context->groups == NULL ||
        rooms == NULL || links == NULL || visited == NULL ||
        capacity < 20 || capacity > 1019 || visited_capacity < capacity ||
        context->border_minimum < 1) {
        return -1;
    }
    map = context->map;
    if (map->tiles == NULL || map->objects == NULL || map->width == 0 || map->height == 0 ||
        map->cell_count != (size_t)map->width * map->height ||
        map->cell_count > SIZE_MAX / sizeof(*map->objects)) {
        return -1;
    }
    memset(map->objects, 0, map->cell_count * sizeof(*map->objects));
    result = cg_dungeon_generate_layout_retry(context->random, context->shuffle_random,
                                              map->width, map->height, min_width, max_width,
                                              min_height, max_height, context->border_minimum,
                                              context->room_ground, map->tiles, map->cell_count,
                                              rooms, links, capacity, &count,
                                              visited, visited_capacity);
    if (result != 1) return result;
    memset(context->room_kinds, 0, count * sizeof(*context->room_kinds));
    context->rooms = rooms;
    context->room_count = count;
    context->occupied_count = 0;
    if (!cg_dungeon_apply_room_boundaries_varied(map, rooms, links, context->room_kinds, count,
                                                 context->room_ground, context->walls,
                                                 (uint16_t)context->special_wall,
                                                 context->boundary_variation,
                                                 context->border_minimum, context->random,
                                                 context->shuffle_random)) {
        return -1;
    }
    return cg_dungeon_finish_floor(context);
}
