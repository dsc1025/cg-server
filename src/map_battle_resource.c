#include "map_battle_resource.h"

#include <stdlib.h>
#include <string.h>

static const uint32_t older_resources[8][5] = {
    {22140, 22141, 22142, 22143, 22143},
    {22140, 22141, 22142, 22143, 22143},
    {22135, 22136, 22137, 22138, 22139},
    {22131, 22131, 22131, 22131, 22131},
    {22131, 22131, 22131, 22131, 22131},
    {22145, 22146, 22147, 22148, 22149},
    {22145, 22146, 22147, 22148, 22149},
    {22145, 22146, 22147, 22148, 22149}
};

static const uint32_t newer_resources[8][6] = {
    {22972, 22973, 22972, 22973, 22972, 22973},
    {22972, 22973, 22972, 22973, 22972, 22973},
    {22970, 22971, 22970, 22971, 22970, 22971},
    {22979, 22979, 22979, 22979, 22979, 22979},
    {22979, 22979, 22979, 22979, 22979, 22979},
    {22974, 22975, 22976, 22974, 22975, 22976},
    {22974, 22975, 22976, 22974, 22975, 22976},
    {22977, 22977, 22977, 22977, 22977, 22977}
};

cg_map_result cg_map_duel_policy_parse(int option, const char *list, int floors[100],
                                        cg_map_duel_policy *out)
{
    static const char defaults[] = "1401,33221,43131,59545,59553";
    char text[4096];
    int pending[100];
    size_t count = 0;
    size_t length;
    size_t i;
    char *field;

    if (floors == NULL || out == NULL) return CG_MAP_INVALID_ARGUMENT;
    if (list == NULL || option == 0) list = defaults;
    length = strlen(list);
    if (length >= sizeof(text)) length = sizeof(text) - 1;
    memcpy(text, list, length);
    text[length] = '\0';
    for (i = 0; i < 100; ++i) pending[i] = -1;
    field = text;
    if (*field != '\0') {
        for (;;) {
            char *next = strchr(field, ',');

            if (next != NULL) *next++ = '\0';
            if (*field == '\0' || count == 100) return CG_MAP_INVALID_FORMAT;
            pending[count++] = atoi(field);
            if (next == NULL) break;
            field = next;
        }
    }
    memcpy(floors, pending, sizeof(pending));
    out->option = option;
    out->floors = floors;
    out->count = count;
    return CG_MAP_OK;
}

int cg_map_duel_floor(const cg_map_duel_policy *policy, int floor)
{
    static const int defaults[5] = {1401, 33221, 43131, 59545, 59553};
    const int *floors = defaults;
    size_t count = sizeof(defaults) / sizeof(*defaults);
    int option = 1;
    int found = 0;
    size_t i;

    if (policy != NULL && policy->option != 0) {
        if (policy->count != 0 && policy->floors == NULL) return 0;
        floors = policy->floors;
        count = policy->count;
        option = policy->option;
    }
    for (i = 0; i < count; ++i) {
        if (floors[i] == floor) {
            found = 1;
            break;
        }
    }
    return option < 0 ? !found : found;
}

int cg_map_duel_scene_select(const cg_map_registry *registry, const cg_map_tiles *tiles,
                                 unsigned int group, int floor, int x, int y,
                                 cg_map_resource_random random, void *context, uint32_t *resource)
{
    const cg_map_file *map;
    int resources[3];
    int index;

    if (registry == NULL || tiles == NULL || resource == NULL) return 0;
    map = cg_map_registry_find(registry, group, floor);
    if (map == NULL || !cg_map_cell_battle_resources(map, tiles, x, y, resources)) {
        *resource = UINT32_MAX;
        return 1;
    }
    if (random == NULL) return 0;
    index = random(context, 0, 2);
    if (index < 0 || index > 2) return 0;
    *resource = (uint32_t)resources[index];
    return 1;
}

int cg_map_battle_resource_select(const cg_map_registry *registry, unsigned int group,
                                   int floor, int category, int client_version,
                                   const cg_map_duel_policy *policy,
                                   cg_map_resource_random random,
                                   void *context, uint32_t *resource)
{
    const cg_map_file *map;
    uint32_t selected = 18019;
    int newer = client_version > 2;
    int index;
    int row;
    int special_floor;

    if (registry == NULL || resource == NULL) return 0;
    if (policy != NULL && policy->option != 0 &&
        policy->count != 0 && policy->floors == NULL) return 0;
    special_floor = cg_map_duel_floor(policy, floor);
    map = cg_map_registry_find(registry, group, floor);
    if (map != NULL && map->extended && category != 2) {
        *resource = special_floor ? 22978 : map->battle_resource;
        return 1;
    }
    if (random == NULL) return 0;
    index = random(context, 0, newer ? 5 : 4);
    if (index < 0 || index > (newer ? 5 : 4)) return 0;
    switch (category) {
    case 1:
        row = floor < 10000 ||
              (newer && ((uint32_t)floor - 33000 < 999 ||
                         (uint32_t)floor - 43000 < 1999)) ? 2 : 1;
        break;
    case 2:
        if (newer && special_floor) {
            *resource = 22978;
            return 1;
        }
        row = 3;
        break;
    case 3:
        row = 4;
        break;
    case 4:
        row = 5;
        break;
    case 5:
        row = 6;
        break;
    case 6:
        row = 7;
        break;
    default:
        row = -1;
        break;
    }
    if (group == 1 && (category == 1 || category == 4 || row == -1)) row = 0;
    if (row >= 0) {
        selected = newer ? newer_resources[row][index] : older_resources[row][index];
    }
    *resource = selected;
    return 1;
}
