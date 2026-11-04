#include "map_registry.h"
#include "encounter_file.h"

#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

typedef struct {
    cg_map_file **maps;
    size_t count;
    size_t capacity;
} cg_map_group;

struct cg_map_registry {
    cg_map_group groups[6];
};

typedef struct cg_map_directory_parent {
    struct stat info;
    const struct cg_map_directory_parent *parent;
} cg_map_directory_parent;

cg_map_result cg_map_registry_create(cg_map_registry **out)
{
    cg_map_registry *registry;

    if (out == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    registry = calloc(1, sizeof(*registry));
    if (registry == NULL) {
        return CG_MAP_NO_MEMORY;
    }
    *out = registry;
    return CG_MAP_OK;
}

void cg_map_registry_free(cg_map_registry *registry)
{
    size_t group;

    if (registry == NULL) {
        return;
    }
    for (group = 0; group < 6; ++group) {
        size_t i;
        for (i = 0; i < registry->groups[group].count; ++i) {
            cg_map_file_free(registry->groups[group].maps[i]);
        }
        free(registry->groups[group].maps);
    }
    free(registry);
}

cg_map_result cg_map_registry_bind_encounters(cg_map_registry *registry, unsigned int group,
                                               const cg_encounter_file *encounters)
{
    size_t i;

    if (registry == NULL || group >= 6 || encounters == NULL) return CG_MAP_INVALID_ARGUMENT;
    for (i = 0; i < registry->groups[group].count; ++i) {
        cg_map_result result = cg_encounter_file_bind_map(encounters, group,
                                                          registry->groups[group].maps[i]);
        if (result != CG_MAP_OK) return result;
    }
    return CG_MAP_OK;
}

static cg_map_result add_generated(cg_map_registry *registry, unsigned int group,
                                    cg_map_file *map, size_t index)
{
    cg_map_group *maps;
    size_t i;

    if (registry == NULL || map == NULL || index == 0 || index > INT_MAX ||
        map->id != index || map->width == 0 || map->height == 0 ||
        map->cell_count != (size_t)map->width * map->height ||
        map->tiles == NULL || map->objects == NULL ||
        (map->extended && map->collision == NULL)) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    maps = &registry->groups[group];
    for (i = 0; i < maps->count; ++i) {
        if (maps->maps[i]->id == map->id) {
            return CG_MAP_INVALID_FORMAT;
        }
    }
    if (maps->count == maps->capacity) {
        cg_map_file **entries;
        size_t capacity;

        if (maps->capacity > SIZE_MAX / 2 / sizeof(*entries)) {
            return CG_MAP_NO_MEMORY;
        }
        capacity = maps->capacity == 0 ? 16 : maps->capacity * 2;
        entries = realloc(maps->maps, capacity * sizeof(*entries));
        if (entries == NULL) {
            return CG_MAP_NO_MEMORY;
        }
        maps->maps = entries;
        maps->capacity = capacity;
    }
    maps->maps[maps->count++] = map;
    return CG_MAP_OK;
}

cg_map_result cg_map_registry_add_dungeon(cg_map_registry *registry, cg_map_file *map,
                                         size_t index)
{
    return add_generated(registry, 1, map, index);
}

cg_map_result cg_map_registry_add_house(cg_map_registry *registry, cg_map_file *map,
                                       size_t index)
{
    return add_generated(registry, 3, map, index);
}

int cg_map_registry_choose_dungeon(const cg_map_registry *registry, int sequence,
                                     cg_dungeon_random *random, const cg_map_file **out)
{
    const cg_map_group *maps;
    size_t count = 0;
    size_t i;
    int selected;

    if (registry == NULL || random == NULL || random->state == 0 ||
        random->state >= 2147483647u || out == NULL) return -1;
    maps = &registry->groups[1];
    for (i = 0; i < maps->count; ++i) {
        if (maps->maps[i]->sequence == sequence) ++count;
    }
    if (count == 0) return 0;
    if (count > INT_MAX ||
        !cg_dungeon_random_range(random, 0, (int)count - 1, &selected)) return -1;
    for (i = 0; i < maps->count; ++i) {
        const cg_map_file *map = maps->maps[i];
        size_t rank = 0;
        size_t j;

        if (map->sequence != sequence) continue;
        /* Native candidates follow floor IDs, independently of insertion order. */
        for (j = 0; j < maps->count; ++j) {
            if (maps->maps[j]->sequence == sequence && maps->maps[j]->id < map->id) ++rank;
        }
        if (rank == (size_t)selected) {
            *out = map;
            return 1;
        }
    }
    return -1;
}

int cg_map_registry_dungeon_slots_valid(const cg_map_registry *registry,
                                         const int *slots, size_t count)
{
    const cg_map_group *maps;
    size_t i;

    if (registry == NULL || slots == NULL) return 0;
    maps = &registry->groups[1];
    for (i = 0; i < maps->count; ++i) {
        uint32_t id = maps->maps[i]->id;

        if (id == 0 || id > INT_MAX || id >= count || slots[id] != (int)id) return 0;
    }
    return 1;
}

int cg_map_registry_remove_dungeon(cg_map_registry *registry, size_t index)
{
    cg_map_group *maps;
    size_t i;

    if (registry == NULL || index == 0 || index > UINT32_MAX) return 0;
    maps = &registry->groups[1];
    for (i = 0; i < maps->count; ++i) {
        if (maps->maps[i]->id == (uint32_t)index) {
            cg_map_file_free(maps->maps[i]);
            --maps->count;
            if (i < maps->count) {
                memmove(&maps->maps[i], &maps->maps[i + 1],
                        (maps->count - i) * sizeof(*maps->maps));
            }
            return 1;
        }
    }
    return 0;
}

static cg_map_result load_file(cg_map_registry *registry, unsigned int group,
                                const char *path, const cg_map_tiles *tiles,
                                int *file_failed)
{
    cg_map_group *maps;
    cg_map_file *map;
    cg_map_result result;
    size_t i;

    *file_failed = 0;
    if (registry == NULL || group >= 6 || path == NULL || tiles == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    *file_failed = 1;
    result = cg_map_file_load_for_group((int)group, path, &map);
    if (result != CG_MAP_OK) {
        return result;
    }
    maps = &registry->groups[group];
    for (i = 0; i < maps->count; ++i) {
        if (maps->maps[i]->id == map->id) {
            cg_map_file_free(map);
            return CG_MAP_INVALID_FORMAT;
        }
    }
    result = cg_map_file_validate_tiles(map, tiles);
    if (result != CG_MAP_OK) {
        cg_map_file_free(map);
        return result;
    }
    *file_failed = 0;
    if (maps->count == maps->capacity) {
        size_t capacity;
        cg_map_file **entries;

        if (maps->capacity > SIZE_MAX / 2 / sizeof(*entries)) {
            cg_map_file_free(map);
            return CG_MAP_NO_MEMORY;
        }
        capacity = maps->capacity == 0 ? 16 : maps->capacity * 2;
        entries = realloc(maps->maps, capacity * sizeof(*entries));
        if (entries == NULL) {
            cg_map_file_free(map);
            return CG_MAP_NO_MEMORY;
        }
        maps->maps = entries;
        maps->capacity = capacity;
    }
    maps->maps[maps->count++] = map;
    return CG_MAP_OK;
}

cg_map_result cg_map_registry_load(cg_map_registry *registry, unsigned int group,
                                   const char *path, const cg_map_tiles *tiles)
{
    int file_failed;

    return load_file(registry, group, path, tiles, &file_failed);
}

static cg_map_result load_directory(cg_map_registry *registry, unsigned int group,
                                    const char *path, const cg_map_tiles *tiles,
                                    size_t *files, size_t *loaded,
                                    const cg_map_directory_parent *parent)
{
    DIR *directory;
    struct dirent *entry;
    cg_map_directory_parent current;
    const cg_map_directory_parent *ancestor;
    size_t path_length = strlen(path);

    if (stat(path, &current.info) != 0) {
        return CG_MAP_IO_ERROR;
    }
    for (ancestor = parent; ancestor != NULL; ancestor = ancestor->parent) {
        if (current.info.st_dev == ancestor->info.st_dev &&
            current.info.st_ino == ancestor->info.st_ino) {
            return CG_MAP_OK;
        }
    }
    current.parent = parent;
    directory = opendir(path);
    if (directory == NULL) {
        return CG_MAP_IO_ERROR;
    }
    while (*files < 16384) {
        struct stat info;
        size_t name_length;
        size_t separator;
        char *child;
        cg_map_result result;

        errno = 0;
        entry = readdir(directory);
        if (entry == NULL) {
            if (errno != 0) {
                closedir(directory);
                return CG_MAP_IO_ERROR;
            }
            break;
        }
        if (entry->d_name[0] == '.') {
            continue;
        }
        name_length = strlen(entry->d_name);
        separator = path_length != 0 && path[path_length - 1] != '/';
        if (name_length > SIZE_MAX - path_length - separator - 1) {
            closedir(directory);
            return CG_MAP_NO_MEMORY;
        }
        child = malloc(path_length + separator + name_length + 1);
        if (child == NULL) {
            closedir(directory);
            return CG_MAP_NO_MEMORY;
        }
        memcpy(child, path, path_length);
        if (separator != 0) {
            child[path_length] = '/';
        }
        memcpy(child + path_length + separator, entry->d_name, name_length + 1);
        if (stat(child, &info) != 0) {
            free(child);
            continue;
        }
        if (S_ISDIR(info.st_mode)) {
            result = load_directory(registry, group, child, tiles, files, loaded, &current);
        } else {
            FILE *file;
            char magic[6];

            ++*files;
            file = fopen(child, "rb");
            result = CG_MAP_OK;
            if (file != NULL) {
                int is_map = fread(magic, 1, sizeof(magic), file) == sizeof(magic) &&
                             memcmp(magic, "LS2MAP", sizeof(magic)) == 0;
                fclose(file);
                if (is_map) {
                    int file_failed;

                    result = load_file(registry, group, child, tiles, &file_failed);
                    if (result == CG_MAP_OK) {
                        ++*loaded;
                    } else if (file_failed) {
                        result = CG_MAP_OK;
                    }
                }
            }
        }
        free(child);
        if (result != CG_MAP_OK) {
            closedir(directory);
            return result;
        }
    }
    closedir(directory);
    return CG_MAP_OK;
}

cg_map_result cg_map_registry_load_directory(cg_map_registry *registry, unsigned int group,
                                             const char *path, const cg_map_tiles *tiles)
{
    size_t files = 0;
    size_t loaded = 0;
    cg_map_result result;

    if (registry == NULL || group >= 6 || path == NULL || path[0] == '\0' || tiles == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    result = load_directory(registry, group, path, tiles, &files, &loaded, NULL);
    if (result != CG_MAP_OK) {
        return result;
    }
    return loaded != 0 ? CG_MAP_OK : CG_MAP_INVALID_FORMAT;
}

const cg_map_file *cg_map_registry_find(const cg_map_registry *registry,
                                        unsigned int group, int floor)
{
    size_t i;

    if (registry == NULL || group >= 6 || floor < 0) {
        return NULL;
    }
    for (i = 0; i < registry->groups[group].count; ++i) {
        const cg_map_file *map = registry->groups[group].maps[i];
        if (map->id == (uint32_t)floor) {
            return map;
        }
    }
    return NULL;
}

int cg_map_registry_contains(const cg_map_registry *registry, unsigned int group,
                             int floor, int x, int y)
{
    const cg_map_file *map = cg_map_registry_find(registry, group, floor);

    return map != NULL && x >= 0 && y >= 0 && x < map->width && y < map->height;
}

cg_map_result cg_map_registry_set_walkable(cg_map_registry *registry, unsigned int group,
                                           int floor, int x, int y, int value)
{
    size_t i;

    if (registry == NULL || group >= 6 || floor < 0) return CG_MAP_INVALID_ARGUMENT;
    for (i = 0; i < registry->groups[group].count; ++i) {
        cg_map_file *map = registry->groups[group].maps[i];

        if (map->id == (uint32_t)floor) return cg_map_file_set_walkable(map, x, y, value);
    }
    return CG_MAP_INVALID_ARGUMENT;
}

cg_map_result cg_map_registry_set_cell(cg_map_registry *registry, unsigned int group,
                                       int floor, int x, int y, int tile, int object)
{
    size_t i;

    if (registry == NULL || group >= 6 || floor < 0) return CG_MAP_INVALID_ARGUMENT;
    for (i = 0; i < registry->groups[group].count; ++i) {
        cg_map_file *map = registry->groups[group].maps[i];

        if (map->id == (uint32_t)floor) return cg_map_file_set_cell(map, x, y, tile, object);
    }
    return CG_MAP_INVALID_ARGUMENT;
}
