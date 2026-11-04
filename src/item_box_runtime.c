#include "item_box_runtime.h"

#include <limits.h>

static int32_t signed_value(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value :
               -1 - (int32_t)(UINT32_MAX - value);
}

static cg_item_box_runtime_entry *find_entry(cg_item_box_runtime *runtime,
                                               int group, int sequence)
{
    size_t i;

    if (runtime == NULL || (runtime->count != 0 && runtime->entries == NULL)) return NULL;
    for (i = 0; i < runtime->count; ++i) {
        cg_item_box_runtime_entry *entry = &runtime->entries[i];

        if (entry->active != 0 && entry->group == group && entry->sequence == sequence) {
            return entry;
        }
    }
    return NULL;
}

int cg_item_box_runtime_register(cg_item_box_runtime *runtime, int32_t target,
                                   int sequence)
{
    size_t i;

    if (runtime == NULL || (runtime->count != 0 && runtime->entries == NULL)) return 0;
    for (i = 0; i < runtime->count; ++i) {
        cg_item_box_runtime_entry *entry = &runtime->entries[i];

        if (entry->active != 0) continue;
        entry->target = target;
        entry->active = 1;
        entry->sequence = sequence;
        entry->group = 1;
        entry->filled = 0;
        runtime->target_total = signed_value((uint32_t)runtime->target_total +
                                               (uint32_t)target);
        return 1;
    }
    return 0;
}

int cg_item_box_runtime_select(cg_item_box_runtime *runtime, int initial_fill,
                                 cg_dungeon_mt_random *random, size_t *index)
{
    size_t limit;
    size_t candidates = 0;
    size_t i;
    int selected;

    if (runtime == NULL || random == NULL || random->index > 624 || index == NULL ||
        (runtime->count != 0 && runtime->entries == NULL)) return -1;
    if (runtime->target_total <= 0) return 0;
    limit = (size_t)runtime->target_total;
    if (limit > runtime->count || limit > INT_MAX) return -1;
    for (i = 0; i < limit; ++i) {
        cg_item_box_runtime_entry *entry = &runtime->entries[i];

        if (entry->active != 1) continue;
        if (entry->current >= entry->target) {
            entry->filled = 1;
        } else if (initial_fill ? entry->filled != 1 : entry->filled != 0) {
            ++candidates;
        }
    }
    if (candidates == 0) return 0;
    if (!cg_dungeon_mt_range_between(random, 0, (int)candidates - 1, &selected)) return -1;
    for (i = 0; i < limit; ++i) {
        const cg_item_box_runtime_entry *entry = &runtime->entries[i];

        if (entry->active != 1 || entry->current >= entry->target ||
            !(initial_fill ? entry->filled != 1 : entry->filled != 0)) continue;
        if (selected == 0) {
            *index = i;
            return 1;
        }
        --selected;
    }
    return -1;
}

int cg_item_box_runtime_placed(cg_item_box_runtime *runtime, size_t index)
{
    cg_item_box_runtime_entry *entry;

    if (runtime == NULL || runtime->entries == NULL || index >= runtime->count ||
        runtime->entries[index].active == 0) return 0;
    entry = &runtime->entries[index];
    entry->current = signed_value((uint32_t)entry->current + 1u);
    if (entry->current >= entry->target) entry->filled = 1;
    return 1;
}

int cg_item_box_runtime_remove(cg_item_box_runtime *runtime, int group, int sequence)
{
    cg_item_box_runtime_entry *entry = find_entry(runtime, group, sequence);

    if (entry == NULL) return 0;
    entry->current = signed_value((uint32_t)entry->current - 1u);
    runtime->current_total = signed_value((uint32_t)runtime->current_total - 1u);
    return 1;
}

int cg_item_box_runtime_remove_floor(cg_item_box_runtime *runtime, const cg_map_registry *maps,
                                        const cg_dungeon_config_table *configs, int group, int floor)
{
    const cg_map_file *map;
    size_t i;

    if (runtime == NULL || (runtime->count != 0 && runtime->entries == NULL)) return -1;
    if (group != 1) {
        if (group == -1 || floor == -1) return 0;
        return cg_item_box_runtime_remove(runtime, group, floor);
    }
    if (maps == NULL || configs == NULL || (configs->count != 0 && configs->entries == NULL)) return -1;
    map = cg_map_registry_find(maps, 1, floor);
    if (map == NULL || floor < 0 || map->id != (uint32_t)floor) return 0;
    for (i = 0; i < configs->count; ++i) {
        if (configs->entries[i].fields[0] == map->dungeon_config_id) {
            if (map->sequence == -1) return 0;
            return cg_item_box_runtime_remove(runtime, 1, map->sequence);
        }
    }
    return 0;
}

int cg_item_box_runtime_release(cg_item_box_runtime *runtime, int group, int sequence)
{
    cg_item_box_runtime_entry *entry = find_entry(runtime, group, sequence);

    if (entry == NULL) return 0;
    entry->active = 0;
    entry->current = 0;
    runtime->target_total = signed_value((uint32_t)runtime->target_total -
                                           (uint32_t)entry->target);
    return 1;
}

int cg_item_box_position(const cg_map_file *map, const cg_map_tiles *tiles,
                           cg_dungeon_mt_random *random, int *x, int *y)
{
    int attempt;

    if (map == NULL || tiles == NULL || random == NULL || random->index > 624 ||
        x == NULL || y == NULL || map->width == 0 || map->height == 0) return -1;
    for (attempt = 0; attempt < 10; ++attempt) {
        int pending_x;
        int pending_y;

        if (!cg_dungeon_mt_range_between(random, 1, (int)map->width - 1, &pending_x) ||
            !cg_dungeon_mt_range_between(random, 1, (int)map->height - 1, &pending_y)) return -1;
        if (!cg_map_cell_walkable(map, tiles, pending_x, pending_y, -1)) continue;
        *x = pending_x;
        *y = pending_y;
        return 1;
    }
    return 0;
}

int cg_item_box_default_spec(int map_level, cg_dungeon_mt_random *random,
                               cg_item_box_spec *out)
{
    cg_item_box_spec pending;
    int value;

    if (out == NULL || !cg_dungeon_mt_range_between(random, 0, 99, &value)) return 0;
    pending.item_id = value == 0 ? 18003 : value < 3 ? 18004 : 18002;
    pending.level = (int)((double)map_level * 0.1 + 1.0);
    *out = pending;
    return 1;
}

int cg_item_box_prepare(cg_item_box_runtime *runtime, const cg_map_registry *registry,
                          const cg_map_tiles *tiles, const cg_dungeon_config_table *configs,
                          int initial_fill, cg_dungeon_random *map_random,
                          cg_dungeon_mt_random *random, cg_item_box_pending *out)
{
    cg_item_box_pending pending;
    cg_item_box_runtime_entry *entry;
    int result;

    if (runtime == NULL || registry == NULL || tiles == NULL || configs == NULL ||
        (configs->count != 0 && configs->entries == NULL) || out == NULL ||
        map_random == NULL || map_random->state == 0 || map_random->state >= 2147483647u ||
        random == NULL || random->index > 624) return -1;
    result = cg_item_box_runtime_select(runtime, initial_fill, random, &pending.index);
    if (result != 1) return result;
    entry = &runtime->entries[pending.index];
    if (entry->group != 1) return 0;
    result = cg_map_registry_choose_dungeon(registry, entry->sequence, map_random, &pending.map);
    if (result < 0) return -1;
    if (result == 0) {
        cg_item_box_runtime_release(runtime, 1, entry->sequence);
        return 0;
    }
    result = cg_item_box_position(pending.map, tiles, random, &pending.x, &pending.y);
    if (result != 1) return result;
    if (cg_dungeon_config_find(configs, pending.map->dungeon_config_id) == NULL) return -1;
    if (!cg_item_box_default_spec(pending.map->encounter_level, random, &pending.spec)) return -1;
    *out = pending;
    return 1;
}

int cg_item_box_tick(cg_item_box_runtime *runtime, const cg_gene_box_rate_table *rates,
                       int32_t now, int32_t *next, int (*generate)(void *user, int initial_fill),
                       void *user)
{
    int created = 0;

    if (runtime == NULL || next == NULL || generate == NULL ||
        (runtime->count != 0 && runtime->entries == NULL) ||
        (rates != NULL && rates->count != 0 && rates->entries == NULL)) return -1;
    if (*next <= now) {
        int wait;

        if (runtime->current_total < runtime->target_total && generate(user, 0)) {
            runtime->current_total = signed_value((uint32_t)runtime->current_total + 1u);
            ++created;
        }
        wait = cg_gene_box_rate_wait(rates, runtime->current_total, runtime->target_total);
        *next = signed_value((uint32_t)now + (uint32_t)wait);
    }
    if (generate(user, 1)) {
        runtime->current_total = signed_value((uint32_t)runtime->current_total + 1u);
        ++created;
    }
    return created;
}
