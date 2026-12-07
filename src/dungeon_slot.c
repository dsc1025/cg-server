#include "dungeon_slot.h"

#include <limits.h>
#include <string.h>

int cg_dungeon_slot_reserve(int *slots, size_t count, size_t *index)
{
    size_t i;

    if (slots == NULL || index == NULL) {
        return 0;
    }
    for (i = 1; i < count; ++i) {
        if (slots[i] == -1) {
            slots[i] = -2;
            *index = i;
            return 1;
        }
    }
    return 0;
}

int cg_dungeon_slot_release(int *slots, size_t count, size_t index)
{
    if (slots == NULL || index == 0 || index >= count || slots[index] != -2) {
        return 0;
    }
    slots[index] = -1;
    return 1;
}

static int reserve_slot(int *slots, size_t count, cg_map_registry *registry, size_t *index)
{
    int result;

    if (!cg_map_registry_lock(registry)) return 0;
    result = cg_dungeon_slot_reserve(slots, count, index);
    cg_map_registry_unlock(registry);
    return result;
}

static int release_slot(int *slots, size_t count, cg_map_registry *registry, size_t index)
{
    int result;

    if (!cg_map_registry_lock(registry)) return 0;
    result = cg_dungeon_slot_release(slots, count, index);
    cg_map_registry_unlock(registry);
    return result;
}

static void remove_map_slot(int *slots, cg_map_registry *registry, size_t index)
{
    if (!cg_map_registry_lock(registry)) return;
    cg_map_registry_remove_dungeon(registry, index);
    slots[index] = -1;
    cg_map_registry_unlock(registry);
}

static void remove_warp_map_slot(int *slots, cg_map_registry *registry,
                                    cg_map_warps *warps, int sequence, size_t index)
{
    if (!cg_map_registry_lock(registry)) return;
    cg_map_warps_release_dungeon(warps, sequence, (int)index);
    remove_map_slot(slots, registry, index);
    cg_map_registry_unlock(registry);
}

static cg_map_result publish_slot(int *slots, size_t count, size_t index,
                                      cg_map_registry *registry, cg_map_file *map)
{
    cg_map_result result;

    if (slots == NULL || index == 0 || index >= count || index > INT_MAX ||
        slots[index] != -2 || registry == NULL || map == NULL) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    result = cg_map_registry_add_dungeon(registry, map, index);
    if (result != CG_MAP_OK) {
        return result;
    }
    slots[index] = (int)index;
    return CG_MAP_OK;
}

cg_map_result cg_dungeon_slot_publish(int *slots, size_t count, size_t index,
                                      cg_map_registry *registry, cg_map_file *map)
{
    cg_map_result result;

    if (!cg_map_registry_lock(registry)) return CG_MAP_INVALID_ARGUMENT;
    result = publish_slot(slots, count, index, registry, map);
    cg_map_registry_unlock(registry);
    return result;
}

static int destroy_slot(int *slots, size_t count, size_t index,
                             cg_map_registry *registry, cg_encounter_file *encounters,
                             cg_map_warps *warps)
{
    const cg_map_file *map;
    size_t encounter;
    int sequence;

    if (slots == NULL || registry == NULL || encounters == NULL || index == 0 ||
        index >= count || index > INT_MAX || slots[index] != (int)index) return 0;
    map = cg_map_registry_find(registry, 1, (int)index);
    if (map == NULL || map->encounters == NULL || map->cell_count == 0) return 0;
    encounter = map->encounters[0];
    if (encounters->active == NULL ||
        encounter >= encounters->count || !encounters->active[encounter] ||
        encounters->entries[encounter].fields[2] != 1 ||
        encounters->entries[encounter].fields[3] != (int)index) return 0;
    sequence = map->sequence;
    if (!cg_map_registry_remove_dungeon(registry, index)) return 0;
    if (!cg_encounter_file_release_dungeon(encounters, encounter)) return 0;
    cg_map_warps_release_dungeon(warps, sequence, (int)index);
    slots[index] = -1;
    return 1;
}

static cg_map_result destroy_slots(int *slots, size_t count,
                                         cg_map_registry *registry,
                                         cg_encounter_file *encounters,
                                         cg_tech_area_table *areas, cg_map_warps *warps,
                                         int config_id, int sequence, size_t *removed)
{
    size_t released = 0;
    size_t retained = 0;
    size_t released_encounters;
    size_t i;
    cg_map_result result;

    if (slots == NULL || registry == NULL || encounters == NULL || areas == NULL ||
        warps == NULL || removed == NULL || count > (size_t)INT_MAX + 1 ||
        encounters->base_count > encounters->count ||
        (encounters->count != 0 && encounters->entries == NULL) ||
        (encounters->count > encounters->base_count && encounters->active == NULL) ||
        (areas->count != 0 && areas->entries == NULL) ||
        !cg_map_warps_valid(warps, registry)) return CG_MAP_INVALID_ARGUMENT;
    if (!cg_map_registry_dungeon_slots_valid(registry, slots, count)) return CG_MAP_INVALID_FORMAT;
    result = cg_encounter_file_release_sequence(encounters, config_id, sequence,
                                                  &released_encounters);
    if (result != CG_MAP_OK) return result;
    for (i = 0; i < areas->count; ++i) {
        cg_tech_area *area = &areas->entries[i];

        if (area->active && area->fields[3] == sequence && area->fields[4] == 1) {
            area->active = 0;
        }
    }
    for (i = 0; i < warps->count; ++i) {
        const cg_map_warp *warp = &warps->entries[i];

        if (warp->dynamic && warp->sequence == sequence &&
            (warp->source_group == 1 || warp->destination_group == 1)) continue;
        if (retained != i) warps->entries[retained] = *warp;
        ++retained;
    }
    warps->count = retained;
    for (i = 1; i < count; ++i) {
        const cg_map_file *map = cg_map_registry_find(registry, 1, (int)i);

        if (map == NULL || map->dungeon_config_id != config_id ||
            map->sequence != sequence) continue;
        if (!cg_map_registry_remove_dungeon(registry, i)) return CG_MAP_INVALID_FORMAT;
        slots[i] = -1;
        ++released;
    }
    *removed = released;
    return CG_MAP_OK;
}

int cg_dungeon_slot_destroy(int *slots, size_t count, size_t index,
                             cg_map_registry *registry, cg_encounter_file *encounters,
                             cg_map_warps *warps)
{
    int result;

    if (!cg_map_registry_lock(registry)) return 0;
    if (!cg_encounter_file_lock(encounters)) {
        cg_map_registry_unlock(registry);
        return 0;
    }
    result = destroy_slot(slots, count, index, registry, encounters, warps);
    cg_encounter_file_unlock(encounters);
    cg_map_registry_unlock(registry);
    return result;
}

cg_map_result cg_dungeon_slots_destroy(int *slots, size_t count, cg_map_registry *registry,
                                         cg_encounter_file *encounters, cg_tech_area_table *areas,
                                         cg_map_warps *warps, int config_id, int sequence, size_t *removed)
{
    cg_map_result result;

    if (!cg_map_registry_lock(registry)) return CG_MAP_INVALID_ARGUMENT;
    if (!cg_encounter_file_lock(encounters)) {
        cg_map_registry_unlock(registry);
        return CG_MAP_INVALID_ARGUMENT;
    }
    result = destroy_slots(slots, count, registry, encounters, areas, warps, config_id, sequence, removed);
    cg_encounter_file_unlock(encounters);
    cg_map_registry_unlock(registry);
    return result;
}

int cg_dungeon_slot_generate_template(int *slots, size_t slot_count,
                                       cg_map_registry *registry, int template_floor,
                                       const cg_encounter_file *encounters,
                                       cg_tech_area_table *areas, int sequence, size_t *index)
{
    const cg_map_file *source;
    cg_map_file *map;
    size_t slot;
    size_t i;

    if (slots == NULL || registry == NULL || encounters == NULL || areas == NULL ||
        index == NULL || template_floor < 0 || encounters->count > UINT16_MAX ||
        (encounters->count != 0 && encounters->entries == NULL)) return -1;
    source = cg_map_registry_find(registry, 0, template_floor);
    if (source == NULL) return -1;
    if (!reserve_slot(slots, slot_count, registry, &slot)) return 0;
    if (slot > INT_MAX ||
        cg_map_file_clone_dungeon(source, (uint32_t)slot, &map) != CG_MAP_OK) {
        release_slot(slots, slot_count, registry, slot);
        return -1;
    }
    map->sequence = sequence;
    if (source->encounters == NULL) {
        for (i = 0; i < map->cell_count; ++i) {
            const cg_encounter_record *record = cg_encounter_file_find_at(
                encounters, registry, 0, template_floor,
                (int)(i % map->width), (int)(i / map->width));

            if (record != NULL) {
                map->encounters[i] = (uint16_t)(record - encounters->entries);
            }
        }
    }
    if (!cg_map_registry_lock(registry)) {
        cg_map_file_free(map);
        release_slot(slots, slot_count, registry, slot);
        return -1;
    }
    if (cg_tech_area_clone_floor(areas, template_floor, sequence, (int)slot) < 0) {
        cg_map_registry_unlock(registry);
        cg_map_file_free(map);
        release_slot(slots, slot_count, registry, slot);
        return -1;
    }
    if (cg_dungeon_slot_publish(slots, slot_count, slot, registry, map) != CG_MAP_OK) {
        cg_tech_area_release_floor(areas, sequence, (int)slot);
        cg_map_registry_unlock(registry);
        cg_map_file_free(map);
        release_slot(slots, slot_count, registry, slot);
        return -1;
    }
    cg_map_registry_unlock(registry);
    *index = slot;
    return 1;
}

static int fixed_encounter_level(const cg_dungeon_config *config, int floor_count, int *out)
{
    int rounded;
    int64_t difference;
    int64_t level;
    float increment;
    float position;

    if (config == NULL || out == NULL || floor_count <= 0 || floor_count == INT_MAX) return 0;
    difference = (int64_t)config->fields[48] - config->fields[47];
    if (difference < INT_MIN || difference > INT_MAX) return 0;
    increment = (float)(int)difference / (float)floor_count;
    level = config->fields[47];
    if (increment != 0.0f) {
        position = (float)(floor_count + 1) * increment;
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
    *out = (int)level;
    return 1;
}

int cg_dungeon_slot_prepare_fixed(int *slots, size_t slot_count, cg_map_registry *registry,
                                    cg_dungeon_fixed_floor_kind kind,
                                    const cg_dungeon_config *config, int sequence,
                                    int floor_count, const unsigned char base_name[64],
                                    const cg_dungeon_border *border,
                                    cg_dungeon_mt_random *random, cg_map_file **out,
                                    size_t *index)
{
    cg_map_file *map;
    size_t slot;
    int encounter_level;
    unsigned char name[64];

    if (slots == NULL || registry == NULL || base_name == NULL || out == NULL || index == NULL ||
        (kind != CG_DUNGEON_NPC_FLOOR && kind != CG_DUNGEON_BOSS_FLOOR) ||
        !fixed_encounter_level(config, floor_count, &encounter_level)) return -1;
    if (!cg_dungeon_config_name(config, base_name, floor_count + 1, sizeof(name), name)) return -1;
    if (!reserve_slot(slots, slot_count, registry, &slot)) return 0;
    if (slot > INT_MAX) {
        release_slot(slots, slot_count, registry, slot);
        return -1;
    }
    if (cg_dungeon_fixed_floor_create(kind, config, (uint32_t)slot, sequence, encounter_level,
                                        UINT16_MAX, name, border, random,
                                        &map) != CG_MAP_OK) {
        release_slot(slots, slot_count, registry, slot);
        return -1;
    }
    if (cg_dungeon_slot_publish(slots, slot_count, slot, registry, map) != CG_MAP_OK) {
        cg_map_file_free(map);
        release_slot(slots, slot_count, registry, slot);
        return -1;
    }
    (void)cg_map_registry_save_dungeon(registry, slot);
    *out = map;
    *index = slot;
    return 1;
}

static int bind_fixed_encounter(cg_map_file *map, cg_dungeon_fixed_floor_kind kind,
                                          const cg_dungeon_config *config,
                                          cg_encounter_file *encounters, int floor_count)
{
    size_t source;
    size_t encounter;
    size_t i;
    int level;

    if (map == NULL || config == NULL || encounters == NULL ||
        (encounters->count != 0 && encounters->entries == NULL) ||
        (kind != CG_DUNGEON_NPC_FLOOR && kind != CG_DUNGEON_BOSS_FLOOR) ||
        map->id == 0 || map->id > INT_MAX || map->extended ||
        map->dungeon_config_id != config->fields[0] || map->encounters == NULL ||
        map->width != (kind == CG_DUNGEON_NPC_FLOOR ? 10 : 18) ||
        map->height != (kind == CG_DUNGEON_NPC_FLOOR ? 10 : 22) ||
        map->cell_count != (size_t)map->width * map->height ||
        !fixed_encounter_level(config, floor_count, &level)) return 0;
    for (i = 0; i < map->cell_count; ++i) {
        if (map->encounters[i] != UINT16_MAX) return 0;
    }
    for (i = 0; i < encounters->count; ++i) {
        const cg_encounter_record *record = &encounters->entries[i];

        if ((encounters->active == NULL || encounters->active[i]) &&
            record->fields[0] == config->fields[0] && record->fields[1] == map->sequence &&
            record->fields[2] == 1 && record->fields[3] == (int)map->id) return 0;
    }
    if (!cg_encounter_file_find_id(encounters, config->fields[46], &source)) return 0;
    if (kind == CG_DUNGEON_NPC_FLOOR && level == 0) level = 1;
    if (!cg_encounter_file_clone_dungeon(encounters, source, config->fields[0], map->sequence,
                                         (int)map->id, level, 1, map->width, map->height,
                                         &encounter)) return 0;
    for (i = 0; i < map->cell_count; ++i) map->encounters[i] = (uint16_t)encounter;
    return 1;
}

int cg_dungeon_slot_bind_fixed_encounter(cg_map_file *map, cg_dungeon_fixed_floor_kind kind,
                                          const cg_dungeon_config *config, cg_encounter_file *encounters,
                                          int floor_count)
{
    int result;

    if (!cg_encounter_file_lock(encounters)) return 0;
    result = bind_fixed_encounter(map, kind, config, encounters, floor_count);
    cg_encounter_file_unlock(encounters);
    return result;
}

static int bind_published_fixed_encounter(cg_map_registry *registry, cg_map_file *map,
                                            cg_dungeon_fixed_floor_kind kind,
                                            const cg_dungeon_config *config,
                                            cg_encounter_file *encounters, int floor_count)
{
    int result;

    if (!cg_map_registry_lock(registry)) return 0;
    result = cg_dungeon_slot_bind_fixed_encounter(map, kind, config, encounters, floor_count);
    cg_map_registry_unlock(registry);
    return result;
}

int cg_dungeon_slot_generate_fixed_map(int *slots, size_t slot_count, cg_map_registry *registry,
                                     cg_dungeon_fixed_floor_kind kind,
                                     const cg_dungeon_config *config,
                                     cg_encounter_file *encounters, int sequence,
                                     int floor_count, const unsigned char base_name[64],
                                     const cg_dungeon_border *border,
                                     cg_dungeon_mt_random *random, size_t *index)
{
    cg_map_file *map;
    size_t slot;
    int result;

    if (encounters == NULL || index == NULL ||
        (encounters->count != 0 && encounters->entries == NULL)) return -1;
    result = cg_dungeon_slot_prepare_fixed(slots, slot_count, registry, kind, config,
                                            sequence, floor_count, base_name, border, random,
                                            &map, &slot);
    if (result != 1) return result;
    if (!bind_published_fixed_encounter(registry, map, kind, config, encounters, floor_count)) {
        remove_map_slot(slots, registry, slot);
        return -1;
    }
    *index = slot;
    return 1;
}

static cg_map_result connect_fixed(const cg_map_registry *registry,
                                             cg_dungeon_fixed_floor_kind kind,
                                             const cg_dungeon_config *config,
                                             size_t index, cg_map_warps *warps,
                                             int destination_floor, int destination_x,
                                             int destination_y)
{
    const cg_map_file *map;
    cg_map_warp connection = {0};

    if (registry == NULL || config == NULL || index == 0 || index > INT_MAX ||
        warps == NULL || !cg_map_warps_valid(warps, registry) ||
        (kind != CG_DUNGEON_NPC_FLOOR && kind != CG_DUNGEON_BOSS_FLOOR)) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    map = cg_map_registry_find(registry, 1, (int)index);
    if (map == NULL || map->dungeon_config_id != config->fields[0] ||
        map->width != (kind == CG_DUNGEON_NPC_FLOOR ? 10 : 18) ||
        map->height != (kind == CG_DUNGEON_NPC_FLOOR ? 10 : 22)) return CG_MAP_INVALID_ARGUMENT;
    if (kind == CG_DUNGEON_NPC_FLOOR && config->fields[95] != 1 &&
        config->fields[95] != 2) return CG_MAP_OK;
    connection.source_group = 1;
    connection.source_floor = (int)index;
    connection.source_x = kind == CG_DUNGEON_NPC_FLOOR ? 9 : 10;
    connection.source_y = kind == CG_DUNGEON_NPC_FLOOR ? 5 : 19;
    connection.destination_group = kind == CG_DUNGEON_NPC_FLOOR ? 0 : 1;
    connection.destination_floor = destination_floor;
    connection.destination_x = destination_x;
    connection.destination_y = destination_y;
    if (kind == CG_DUNGEON_NPC_FLOOR) {
        connection.source_flag = config->fields[114];
        connection.source_image = config->fields[30];
        connection.destination_image = config->fields[29];
        if (connection.source_image > 200000) connection.source_image -= 200000;
        if (connection.destination_image > 200000) connection.destination_image -= 200000;
    } else {
        connection.source_image = config->fields[18] == 0 ?
                                  config->fields[32] : config->fields[31];
        connection.destination_image = config->fields[18] == 0 ?
                                       config->fields[31] : config->fields[32];
    }
    return cg_map_warps_add(warps, registry, &connection, map->sequence,
                              kind == CG_DUNGEON_BOSS_FLOOR);
}

cg_map_result cg_dungeon_slot_connect_fixed(const cg_map_registry *registry,
                                             cg_dungeon_fixed_floor_kind kind,
                                             const cg_dungeon_config *config,
                                             size_t index, cg_map_warps *warps,
                                             int destination_floor, int destination_x,
                                             int destination_y)
{
    cg_map_result result;

    if (!cg_map_registry_lock(registry)) return CG_MAP_INVALID_ARGUMENT;
    result = connect_fixed(registry, kind, config, index, warps, destination_floor, destination_x, destination_y);
    cg_map_registry_unlock(registry);
    return result;
}

int cg_dungeon_slot_generate_npc_floor(int *slots, size_t slot_count,
                                        cg_map_registry *registry,
                                        const cg_dungeon_config *config,
                                        cg_encounter_file *encounters, int sequence,
                                        int floor_count, const unsigned char base_name[64],
                                        cg_map_warps *warps, int destination_floor,
                                        int destination_x, int destination_y,
                                        const cg_dungeon_fixed_npc_hooks *hooks, void *user,
                                        size_t *index)
{
    cg_map_file *map;
    size_t slot;
    int create_npc;
    int result;

    if (index == NULL) return -1;
    *index = 0;
    if (config == NULL || config->fields[95] > 3 || encounters == NULL ||
        warps == NULL ||
        !cg_map_warps_valid(warps, registry) ||
        (encounters->count != 0 && encounters->entries == NULL)) return -1;
    create_npc = config->fields[95] == 1 || config->fields[95] == 3;
    if (create_npc && (hooks == NULL || hooks->create == NULL || hooks->destroy == NULL)) {
        return -1;
    }
    result = cg_dungeon_slot_prepare_fixed(slots, slot_count, registry, CG_DUNGEON_NPC_FLOOR,
                                            config, sequence, floor_count, base_name,
                                            NULL, NULL, &map, &slot);
    if (result != 1) return result;
    result = -1;
    if (create_npc && !hooks->create(user, CG_DUNGEON_NPC_FLOOR, config, map)) goto fail;
    if (cg_dungeon_slot_connect_fixed(registry, CG_DUNGEON_NPC_FLOOR, config, slot, warps,
                                        destination_floor, destination_x,
                                        destination_y) != CG_MAP_OK) goto fail;
    if (!bind_published_fixed_encounter(registry, map, CG_DUNGEON_NPC_FLOOR, config,
                                               encounters, floor_count)) {
        result = CG_DUNGEON_ENCOUNTER_FALLBACK;
        goto fail;
    }
    *index = slot;
    return 1;

fail:
    if (create_npc) hooks->destroy(user, map);
    remove_warp_map_slot(slots, registry, warps, sequence, slot);
    return result;
}

int cg_dungeon_slot_generate_boss_floor(int *slots, size_t slot_count,
                                         cg_map_registry *registry,
                                         const cg_dungeon_config *config,
                                         cg_encounter_file *encounters, int sequence,
                                         int floor_count, const unsigned char base_name[64],
                                         const cg_dungeon_border *border,
                                         cg_dungeon_mt_random *random, cg_map_warps *warps,
                                         int previous_floor, int previous_x, int previous_y,
                                         int condition_item,
                                         const cg_dungeon_fixed_npc_hooks *hooks, void *user,
                                         size_t *index)
{
    cg_map_file *map;
    cg_map_warp connection = {0};
    size_t slot;
    int npc_attempted = 0;
    int result;

    if (index == NULL) return -1;
    *index = 0;
    if (config == NULL || config->fields[94] == 0 || encounters == NULL ||
        border == NULL || random == NULL || warps == NULL ||
        !cg_map_warps_valid(warps, registry) ||
        (encounters->count != 0 && encounters->entries == NULL) ||
        hooks == NULL || hooks->create == NULL || hooks->destroy == NULL) return -1;
    result = cg_dungeon_slot_prepare_fixed(slots, slot_count, registry, CG_DUNGEON_BOSS_FLOOR,
                                            config, sequence, floor_count, base_name,
                                            border, random, &map, &slot);
    if (result != 1) return result;
    result = -1;
    if (cg_dungeon_slot_connect_fixed(registry, CG_DUNGEON_BOSS_FLOOR, config, slot, warps,
                                        previous_floor, previous_x, previous_y) != CG_MAP_OK) {
        goto fail;
    }
    npc_attempted = 1;
    if (!hooks->create(user, CG_DUNGEON_BOSS_FLOOR, config, map)) goto fail;
    connection.source_group = 1;
    connection.source_floor = (int)slot;
    connection.source_x = 10;
    connection.source_y = 15;
    connection.destination_group = 1;
    connection.destination_floor = (int)slot;
    connection.destination_x = 12;
    connection.destination_y = 7;
    connection.source_image = 0x19263;
    connection.destination_image = 0x19263;
    connection.condition_item = condition_item;
    connection.condition_flags[0] = 1;
    connection.condition_flags[1] = 1;
    if (cg_map_warps_add(warps, registry, &connection, sequence, 1) != CG_MAP_OK) goto fail;
    if (!bind_published_fixed_encounter(registry, map, CG_DUNGEON_BOSS_FLOOR, config,
                                               encounters, floor_count)) {
        result = CG_DUNGEON_ENCOUNTER_FALLBACK;
        goto fail;
    }
    *index = slot;
    return 1;

fail:
    if (npc_attempted) hooks->destroy(user, map);
    remove_warp_map_slot(slots, registry, warps, sequence, slot);
    return result;
}

int cg_dungeon_slot_generate_fixed(int *slots, size_t slot_count, cg_map_registry *registry,
                                     cg_dungeon_fixed_floor_kind kind,
                                     const cg_dungeon_config *config,
                                     cg_encounter_file *encounters, int sequence,
                                     int floor_count, const unsigned char base_name[64],
                                     const cg_dungeon_border *border,
                                     cg_dungeon_mt_random *random, cg_map_warps *warps,
                                     int destination_floor, int destination_x, int destination_y,
                                     size_t *index)
{
    size_t slot;
    int result;

    if (index == NULL || warps == NULL || !cg_map_warps_valid(warps, registry)) return -1;
    result = cg_dungeon_slot_generate_fixed_map(slots, slot_count, registry, kind, config,
                                                 encounters, sequence, floor_count, base_name,
                                                 border, random, &slot);
    if (result != 1) return result;
    if (cg_dungeon_slot_connect_fixed(registry, kind, config, slot, warps, destination_floor,
                                        destination_x, destination_y) != CG_MAP_OK) {
        cg_dungeon_slot_destroy(slots, slot_count, slot, registry, encounters, warps);
        return -1;
    }
    *index = slot;
    return 1;
}

int cg_dungeon_slot_generate_configured_template(int *slots, size_t slot_count,
                                                  cg_map_registry *registry,
                                                  const cg_dungeon_config *config,
                                                  cg_dungeon_random *random,
                                                  const cg_encounter_file *encounters,
                                                  cg_tech_area_table *areas,
                                                  const cg_dungeon_runtime_table *runtime,
                                                  int32_t *counter, int *sequence,
                                                  cg_map_warps *warps, int outside_x, int outside_y,
                                                  cg_dungeon_template *selected, size_t *index)
{
    cg_dungeon_template pending;
    cg_map_warp connection = {0};
    size_t slot;
    int result;

    if (index == NULL) return -1;
    *index = 0;
    if (slots == NULL || registry == NULL || config == NULL || random == NULL ||
        encounters == NULL || areas == NULL || warps == NULL || runtime == NULL ||
        counter == NULL || sequence == NULL ||
        (runtime->count != 0 && runtime->entries == NULL) ||
        selected == NULL ||
        !cg_map_warps_valid(warps, registry) ||
        encounters->count > UINT16_MAX ||
        (encounters->count != 0 && encounters->entries == NULL)) return -1;
    if (!cg_dungeon_template_choose(config, random, &pending)) return -1;
    *selected = pending;
    if (!cg_map_registry_lock(registry)) return -1;
    result = cg_dungeon_sequence_reserve(runtime, counter, sequence);
    cg_map_registry_unlock(registry);
    if (result != 1) return -1;
    result = cg_dungeon_slot_generate_template(slots, slot_count, registry, pending.floor,
                                                encounters, areas, *sequence, &slot);
    if (result != 1) return result;
    *index = slot;
    connection.source_group = 1;
    connection.source_floor = (int)slot;
    connection.source_x = pending.x;
    connection.source_y = pending.y;
    connection.destination_floor = config->fields[6];
    connection.destination_x = outside_x;
    connection.destination_y = outside_y;
    connection.source_image = 0x19263;
    connection.destination_image = 0x19263;
    connection.source_flag = config->fields[114];
    if (cg_map_warps_add(warps, registry, &connection, *sequence, 0) != CG_MAP_OK) {
        return -1;
    }
    connection.source_x = pending.x + 1;
    connection.source_y = pending.y + 1;
    connection.destination_group = 1;
    connection.destination_floor = (int)slot;
    connection.destination_x = pending.x;
    connection.destination_y = pending.y;
    connection.source_flag = 0;
    if (cg_map_warps_add(warps, registry, &connection, *sequence, 0) != CG_MAP_OK) {
        return -1;
    }
    return 1;
}

int cg_dungeon_slot_generate_template_npc(int *slots, size_t slot_count,
                                           cg_map_registry *registry,
                                           const cg_dungeon_config *config,
                                           cg_dungeon_random *random,
                                           const cg_encounter_file *encounters,
                                           cg_tech_area_table *areas,
                                           const cg_dungeon_runtime_table *runtime,
                                           int32_t *counter, int *sequence,
                                           cg_map_warps *warps, int outside_x, int outside_y,
                                           const cg_dungeon_template_npc_hooks *hooks,
                                           void *user, cg_dungeon_template *selected,
                                           size_t *index)
{
    const cg_map_file *map;
    size_t slot;
    int result;

    if (index == NULL) return -1;
    *index = 0;
    if (config == NULL || config->fields[95] <= 3 || selected == NULL ||
        hooks == NULL || hooks->create == NULL) return -1;
    result = cg_dungeon_slot_generate_configured_template(slots, slot_count, registry,
                config, random, encounters, areas, runtime, counter, sequence, warps,
                outside_x, outside_y,
                selected, &slot);
    if (slot == 0) return result;
    *index = slot;
    if (result != 1) return result;
    if (!cg_map_registry_lock(registry)) return -1;
    map = cg_map_registry_find(registry, 1, (int)slot);
    result = map != NULL && hooks->create(user, config, map, selected);
    if (result) (void)cg_map_registry_save_dungeon(registry, slot);
    cg_map_registry_unlock(registry);
    return result ? 1 : -1;
}

static int destroy_template(int *slots, size_t slot_count, size_t index,
                                      cg_map_registry *registry, cg_tech_area_table *areas,
                                      cg_map_warps *warps)
{
    const cg_map_file *map;
    int sequence;

    if (slots == NULL || registry == NULL || areas == NULL || index == 0 ||
        index >= slot_count || index > INT_MAX || slots[index] != (int)index) return 0;
    map = cg_map_registry_find(registry, 1, (int)index);
    if (map == NULL || map->source_floor < 0) return 0;
    sequence = map->sequence;
    if (!cg_map_registry_remove_dungeon(registry, index)) return 0;
    cg_tech_area_release_floor(areas, sequence, (int)index);
    cg_map_warps_release_dungeon(warps, sequence, (int)index);
    slots[index] = -1;
    return 1;
}

int cg_dungeon_slot_destroy_template(int *slots, size_t slot_count, size_t index,
                                      cg_map_registry *registry, cg_tech_area_table *areas,
                                      cg_map_warps *warps)
{
    int result;

    if (!cg_map_registry_lock(registry)) return 0;
    result = destroy_template(slots, slot_count, index, registry, areas, warps);
    cg_map_registry_unlock(registry);
    return result;
}

static int generate_ordinary_map(int *slots, size_t slot_count,
                                           cg_map_registry *registry,
                                           const cg_dungeon_config *config,
                                           cg_encounter_file *encounters, int sequence,
                                           int floor_index, cg_dungeon_plan *plan,
                                           cg_dungeon_floor_context *context,
                                           const unsigned char base_name[64],
                                           cg_dungeon_room *rooms, cg_dungeon_room_links *links,
                                           size_t capacity, unsigned char *visited,
                                           size_t visited_capacity, size_t *index,
                                           int *retry)
{
    cg_map_file *map;
    size_t slot;
    size_t source_encounter;
    size_t encounter;
    uint16_t old_encounter;
    size_t i;
    int width;
    int height;
    int min_width;
    int max_width;
    int min_height;
    int max_height;
    int encounter_value1;
    int encounter_value2;
    int floor_count;
    float encounter_level;
    int result;
    unsigned char name[64];

    if (retry != NULL) *retry = 0;
    if (slots == NULL || registry == NULL || config == NULL || encounters == NULL ||
        plan == NULL || plan->group_count > 10 || context == NULL ||
        context->map != NULL || context->random == NULL || context->shuffle_random == NULL ||
        context->tiles == NULL || context->border == NULL || context->room_kinds == NULL ||
        base_name == NULL ||
        rooms == NULL || links == NULL || visited == NULL || index == NULL ||
        capacity < 20 || capacity > 1019 || visited_capacity < capacity) {
        return -1;
    }
    floor_count = plan->floor_count;
    if (!cg_encounter_file_find_id(encounters, config->fields[46], &source_encounter)) {
        return -1;
    }
    if (!cg_dungeon_config_encounter(config, floor_index, floor_count,
                                      &encounter_value1, &encounter_value2)) {
        return -1;
    }
    if (!cg_dungeon_config_name(config, base_name, floor_index + 1, 32, name)) return -1;
    if (!cg_dungeon_distribute_decorations(context->random, plan->groups,
                                            plan->forced_remaining, plan->group_count,
                                            floor_index, floor_count)) return -1;
    context->decorations = plan->decorations;
    context->decoration_count = 10;
    context->groups = plan->groups;
    context->group_count = plan->group_count;
    if (!cg_dungeon_config_floor(config, context->random, context, &width, &height,
                                  &min_width, &max_width, &min_height, &max_height) ||
        width < 1 || width > UINT16_MAX || height < 1 || height > UINT16_MAX ||
        context->border_minimum < 1) {
        return -1;
    }
    if (!cg_encounter_file_clone_dungeon(encounters, source_encounter, config->fields[0],
                                         sequence, 0, encounter_value1, encounter_value2,
                                         10, 10, &encounter)) {
        return -1;
    }
    old_encounter = context->encounter_index;
    context->encounter_index = (uint16_t)encounter;
    if (retry != NULL) *retry = 1;
    if (!reserve_slot(slots, slot_count, registry, &slot)) {
        cg_encounter_file_release_dungeon(encounters, encounter);
        context->encounter_index = old_encounter;
        return 0;
    }
    if (slot > INT_MAX ||
        cg_map_file_create_dungeon((uint32_t)slot, (uint16_t)width, (uint16_t)height,
                                   &map) != CG_MAP_OK) {
        release_slot(slots, slot_count, registry, slot);
        cg_encounter_file_release_dungeon(encounters, encounter);
        context->encounter_index = old_encounter;
        return -1;
    }
    context->map = map;
    for (i = 0; i < 9; ++i) {
        context->special_enabled[i] = plan->special_floors[i] == floor_index + 1;
    }
    map->dungeon_config_id = config->fields[0];
    map->sequence = sequence;
    result = cg_dungeon_generate_floor_ordinary(context, min_width, max_width,
                                                 min_height, max_height,
                                                 rooms, links, capacity, visited, visited_capacity);
    if (result == 1) {
        encounter_level = (float)encounter_value1 +
                          (float)((int64_t)config->fields[48] - config->fields[47]) /
                          (float)floor_count;
        map->encounter_level = (double)encounter_level < (double)INT_MIN ||
                               (double)encounter_level >= (double)INT_MAX + 1.0 ?
                               INT_MIN : (int)encounter_level;
        memcpy(map->name, name, sizeof(map->name));
        map->name[sizeof(map->name) - 1] = '\0';
        if (!cg_encounter_file_set_dungeon_floor(encounters, encounter, (int)slot,
                                                  map->width, map->height) ||
            cg_dungeon_slot_publish(slots, slot_count, slot, registry, map) != CG_MAP_OK) {
            result = -1;
        }
    }
    if (result != 1) {
        context->map = NULL;
        cg_map_file_free(map);
        release_slot(slots, slot_count, registry, slot);
        cg_encounter_file_release_dungeon(encounters, encounter);
        context->encounter_index = old_encounter;
        return result;
    }
    (void)cg_map_registry_save_dungeon(registry, slot);
    *index = slot;
    return 1;
}

int cg_dungeon_slot_generate_ordinary_map(int *slots, size_t slot_count,
                                           cg_map_registry *registry,
                                           const cg_dungeon_config *config,
                                           cg_encounter_file *encounters, int sequence,
                                           int floor_index, cg_dungeon_plan *plan,
                                           cg_dungeon_floor_context *context,
                                           const unsigned char base_name[64],
                                           cg_dungeon_room *rooms, cg_dungeon_room_links *links,
                                           size_t capacity, unsigned char *visited,
                                           size_t visited_capacity, size_t *index)
{
    return generate_ordinary_map(slots, slot_count, registry, config, encounters, sequence,
                                   floor_index, plan, context, base_name, rooms, links,
                                   capacity, visited, visited_capacity, index, NULL);
}

int cg_dungeon_slot_generate_ordinary_retry(int *slots, size_t slot_count,
                                             cg_map_registry *registry,
                                             const cg_dungeon_config *config,
                                             cg_encounter_file *encounters, int sequence,
                                             int floor_index, cg_dungeon_plan *plan,
                                             cg_dungeon_floor_context *context,
                                             const unsigned char base_name[64],
                                             cg_map_warps *warps, int debug,
                                             int previous_floor, int previous_x, int previous_y,
                                             cg_dungeon_room *rooms, cg_dungeon_room_links *links,
                                             size_t capacity, unsigned char *visited,
                                             size_t visited_capacity, size_t *index)
{
    int failures;

    if (index == NULL || warps == NULL || !cg_map_warps_valid(warps, registry)) return -1;
    for (failures = 0; failures < 11; ++failures) {
        size_t slot;
        int retry;
        int result = generate_ordinary_map(slots, slot_count, registry, config, encounters,
                                             sequence, floor_index, plan, context, base_name,
                                             rooms, links, capacity, visited, visited_capacity,
                                             &slot, &retry);

        if (result != 1) {
            if (!retry) return -1;
            continue;
        }
        if (cg_dungeon_slot_connect_ordinary(registry, config, plan, context, floor_index,
                                               warps, previous_floor, previous_x,
                                               previous_y) == CG_MAP_OK ||
            (floor_index != 0 && debug == 0)) {
            *index = slot;
            return 1;
        }
        context->map = NULL;
    }
    return 0;
}

int cg_dungeon_slot_generate_ordinary_floors(int *slots, size_t slot_count,
                                              cg_map_registry *registry,
                                              const cg_dungeon_config *config,
                                              cg_encounter_file *encounters, int sequence,
                                              cg_dungeon_plan *plan,
                                              cg_dungeon_floor_context *context,
                                              const unsigned char base_name[64],
                                              cg_map_warps *warps, int debug,
                                              cg_dungeon_floor_ready ready, void *user,
                                              cg_dungeon_room *rooms,
                                              cg_dungeon_room_links *links,
                                              size_t capacity, unsigned char *visited,
                                              size_t visited_capacity, size_t *last_index)
{
    int previous_floor = 0;
    int previous_x = 0;
    int previous_y = 0;
    int floor_index;
    size_t slot = 0;

    if (plan == NULL || plan->floor_count <= 0 || context == NULL || context->map != NULL ||
        ready == NULL || last_index == NULL) return -1;
    for (floor_index = 0; floor_index < plan->floor_count; ++floor_index) {
        int result = cg_dungeon_slot_generate_ordinary_retry(slots, slot_count, registry,
                         config, encounters, sequence, floor_index, plan, context, base_name,
                         warps, debug, previous_floor, previous_x, previous_y, rooms, links,
                         capacity, visited, visited_capacity, &slot);

        if (result != 1) return result;
        previous_floor = (int)slot;
        previous_x = context->stairs[2];
        previous_y = context->stairs[3];
        ready(user, floor_index, config, plan, context);
        if (floor_index == plan->floor_count - 1) {
            cg_dungeon_slot_connect_exit(registry, config, plan, context, floor_index, warps);
        } else {
            context->map = NULL;
        }
    }
    *last_index = slot;
    return 1;
}

int cg_dungeon_slot_generate_ordinary(int *slots, size_t slot_count, cg_map_registry *registry,
                                       const cg_dungeon_config *config,
                                       cg_encounter_file *encounters, int sequence,
                                       int floor_index, cg_dungeon_plan *plan,
                                       cg_dungeon_floor_context *context,
                                       const unsigned char base_name[64],
                                       cg_map_warps *warps, int previous_floor,
                                       int previous_x, int previous_y,
                                       cg_dungeon_room *rooms, cg_dungeon_room_links *links,
                                       size_t capacity, unsigned char *visited,
                                       size_t visited_capacity, size_t *index)
{
    size_t slot;
    uint16_t old_encounter;
    int result;

    if (context == NULL || index == NULL || warps == NULL || !cg_map_warps_valid(warps, registry)) return -1;
    old_encounter = context->encounter_index;
    result = cg_dungeon_slot_generate_ordinary_map(slots, slot_count, registry, config,
                                                    encounters, sequence, floor_index, plan,
                                                    context, base_name, rooms, links, capacity,
                                                    visited, visited_capacity, &slot);
    if (result != 1) return result;
    result = cg_dungeon_slot_connect_ordinary(registry, config, plan, context, floor_index,
                                               warps, previous_floor, previous_x,
                                               previous_y) == CG_MAP_OK;
    if (result) {
        result = cg_dungeon_slot_connect_exit(registry, config, plan, context, floor_index,
                                                warps) == CG_MAP_OK;
    }
    if (!result) {
        cg_dungeon_slot_destroy(slots, slot_count, slot, registry, encounters, warps);
        context->map = NULL;
        context->encounter_index = old_encounter;
        return -1;
    }
    *index = slot;
    return 1;
}

static int ordinary_connection_valid(const cg_map_registry *registry,
                                      const cg_dungeon_config *config,
                                      const cg_dungeon_plan *plan,
                                      const cg_dungeon_floor_context *context,
                                      int floor_index, const cg_map_warps *warps)
{
    return registry != NULL && config != NULL && plan != NULL && context != NULL &&
           context->map != NULL && context->map->id > 0 && context->map->id <= INT_MAX &&
           context->map->dungeon_config_id == config->fields[0] &&
           floor_index >= 0 && floor_index < plan->floor_count && warps != NULL &&
           warps->count <= warps->capacity &&
           (warps->capacity == 0 || warps->entries != NULL) &&
           cg_map_registry_find(registry, 1, (int)context->map->id) == context->map;
}

static cg_map_result connect_ordinary(const cg_map_registry *registry,
                                                const cg_dungeon_config *config,
                                                const cg_dungeon_plan *plan,
                                                const cg_dungeon_floor_context *context,
                                                int floor_index, cg_map_warps *warps,
                                                int previous_floor, int previous_x,
                                                int previous_y)
{
    cg_map_warp connection = {0};

    if (!ordinary_connection_valid(registry, config, plan, context, floor_index, warps)) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    connection.source_group = 1;
    connection.source_floor = (int)context->map->id;
    connection.source_x = context->stairs[0];
    connection.source_y = context->stairs[1];
    connection.destination_group = floor_index == 0 ? (unsigned int)config->fields[5] : 1;
    connection.destination_floor = floor_index == 0 ? config->fields[6] : previous_floor;
    connection.destination_x = floor_index == 0 ? plan->positions[0] : previous_x;
    connection.destination_y = floor_index == 0 ? plan->positions[1] : previous_y;
    if (floor_index == 0) {
        connection.source_flag = config->fields[114];
        connection.destination_flag = config->fields[52];
        connection.source_image = config->fields[28];
        connection.destination_image = config->fields[27];
        if (connection.source_image > 200000) connection.source_image -= 200000;
        if (connection.destination_image > 200000) connection.destination_image -= 200000;
    } else {
        connection.source_image = config->fields[18] == 0 ?
                                  config->fields[32] : config->fields[31];
        connection.destination_image = config->fields[18] == 0 ?
                                       config->fields[31] : config->fields[32];
    }
    return cg_map_warps_add(warps, registry, &connection, context->map->sequence, 1);
}

cg_map_result cg_dungeon_slot_connect_ordinary(const cg_map_registry *registry,
                                                const cg_dungeon_config *config,
                                                const cg_dungeon_plan *plan,
                                                const cg_dungeon_floor_context *context,
                                                int floor_index, cg_map_warps *warps,
                                                int previous_floor, int previous_x,
                                                int previous_y)
{
    cg_map_result result;

    if (!cg_map_registry_lock(registry)) return CG_MAP_INVALID_ARGUMENT;
    result = connect_ordinary(registry, config, plan, context, floor_index, warps, previous_floor, previous_x, previous_y);
    cg_map_registry_unlock(registry);
    return result;
}

static cg_map_result connect_exit(const cg_map_registry *registry,
                                            const cg_dungeon_config *config,
                                            const cg_dungeon_plan *plan,
                                            const cg_dungeon_floor_context *context,
                                            int floor_index, cg_map_warps *warps)
{
    cg_map_warp connection = {0};

    if (!ordinary_connection_valid(registry, config, plan, context, floor_index, warps)) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    if (floor_index != plan->floor_count - 1 || config->fields[12] == 0 ||
        config->fields[94] != 0) return CG_MAP_OK;
    connection.source_group = 1;
    connection.source_floor = (int)context->map->id;
    connection.source_x = context->stairs[2];
    connection.source_y = context->stairs[3];
    connection.destination_group = (unsigned int)config->fields[11];
    connection.destination_floor = config->fields[12];
    connection.destination_x = plan->positions[2];
    connection.destination_y = plan->positions[3];
    connection.source_flag = config->fields[114];
    connection.destination_flag = config->fields[52];
    connection.source_image = config->fields[30];
    connection.destination_image = config->fields[29];
    if (connection.source_image > 200000) connection.source_image -= 200000;
    if (connection.destination_image > 200000) connection.destination_image -= 200000;
    return cg_map_warps_add(warps, registry, &connection, context->map->sequence, 1);
}

cg_map_result cg_dungeon_slot_connect_exit(const cg_map_registry *registry,
                                            const cg_dungeon_config *config,
                                            const cg_dungeon_plan *plan,
                                            const cg_dungeon_floor_context *context,
                                            int floor_index, cg_map_warps *warps)
{
    cg_map_result result;

    if (!cg_map_registry_lock(registry)) return CG_MAP_INVALID_ARGUMENT;
    result = connect_exit(registry, config, plan, context, floor_index, warps);
    cg_map_registry_unlock(registry);
    return result;
}
