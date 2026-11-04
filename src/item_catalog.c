#include "item_catalog.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

static void free_groups(cg_item_catalog_bucket groups[8][30])
{
    size_t category;
    size_t rank;

    for (category = 0; category < 8; ++category) {
        for (rank = 0; rank < 30; ++rank) {
            free(groups[category][rank].item_ids);
        }
    }
}

static int item_category(const cg_item_template *item, const int *types, size_t count)
{
    size_t i;

    for (i = 0; i < count; ++i) {
        if (types[i] == item->fields[3]) return cg_item_template_category(item, 1);
    }
    return cg_item_template_category(item, 0);
}

cg_map_result cg_item_catalog_build_index(cg_item_catalog *catalog,
                                            const int *extended_types, size_t type_count)
{
    cg_item_catalog_bucket groups[8][30] = {0};
    size_t i;
    size_t category;
    size_t rank;

    if (catalog == NULL || catalog->templates == NULL ||
        (type_count != 0 && extended_types == NULL) ||
        (catalog->templates->count != 0 && catalog->templates->entries == NULL)) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    for (i = 0; i < catalog->templates->count; ++i) {
        const cg_item_template *item = &catalog->templates->entries[i];
        int group = item_category(item, extended_types, type_count);
        int level = item->fields[11];

        if (group < 0 || level < 1 || level > 30) continue;
        if (groups[group][level - 1].count == SIZE_MAX / sizeof(int)) goto no_memory;
        ++groups[group][level - 1].count;
    }
    for (category = 0; category < 8; ++category) {
        for (rank = 0; rank < 30; ++rank) {
            cg_item_catalog_bucket *bucket = &groups[category][rank];

            if (bucket->count != 0) {
                bucket->item_ids = malloc(bucket->count * sizeof(*bucket->item_ids));
                if (bucket->item_ids == NULL) goto no_memory;
            }
            bucket->count = 0;
        }
    }
    for (i = 0; i < catalog->templates->count; ++i) {
        cg_item_template *item = &catalog->templates->entries[i];
        int group = item_category(item, extended_types, type_count);
        int level = item->fields[11];
        cg_item_catalog_bucket *bucket;

        /* Native index construction leaves this scratch field at 0 or -1. */
        item->fields[70] = -1;
        if (group < 0 || level < 1 || level > 30) continue;
        item->fields[70] = 0;
        bucket = &groups[group][level - 1];
        bucket->item_ids[bucket->count++] = item->fields[0];
    }
    free_groups(catalog->groups);
    memcpy(catalog->groups, groups, sizeof(groups));
    return CG_MAP_OK;

no_memory:
    free_groups(groups);
    return CG_MAP_NO_MEMORY;
}

cg_map_result cg_item_catalog_choose(const cg_item_catalog *catalog, int category,
                                       int maximum_rank, cg_item_template_random random,
                                       void *context, int *item_id)
{
    size_t count = 0;
    size_t rank;
    int selected = 0;

    if (catalog == NULL || item_id == NULL || category < 0 || category >= 8 ||
        maximum_rank < 1) return CG_MAP_INVALID_ARGUMENT;
    if (maximum_rank > 30) maximum_rank = 30;
    for (rank = 0; rank < (size_t)maximum_rank; ++rank) {
        const cg_item_catalog_bucket *bucket = &catalog->groups[category][rank];

        if ((bucket->count != 0 && bucket->item_ids == NULL) ||
            bucket->count > (size_t)INT_MAX - count) return CG_MAP_INVALID_FORMAT;
        count += bucket->count;
    }
    if (count == 0) {
        *item_id = -1;
        return CG_MAP_OK;
    }
    if (count > 1) {
        if (random == NULL) return CG_MAP_INVALID_ARGUMENT;
        selected = random(context, 0, (int)count - 1);
        if (selected < 0 || (size_t)selected >= count) return CG_MAP_INVALID_ARGUMENT;
    }
    for (rank = 0; rank < (size_t)maximum_rank; ++rank) {
        const cg_item_catalog_bucket *bucket = &catalog->groups[category][rank];

        if ((size_t)selected < bucket->count) {
            *item_id = bucket->item_ids[selected];
            return CG_MAP_OK;
        }
        selected -= (int)bucket->count;
    }
    return CG_MAP_INVALID_FORMAT;
}

static cg_map_result box_loot_item(const cg_item_catalog *catalog, int category, int rank,
                                    cg_item_template_random random, void *context, int *item_id)
{
    int roll;

    if (rank > 30) rank = 30;
    if (rank < 1) rank = 0;
    roll = random(context, 1, 100);
    if (roll < 1 || roll > 100) return CG_MAP_INVALID_ARGUMENT;
    if (roll >= 99) rank += 3;
    else if (roll >= 96) rank += 2;
    else if (roll >= 91) ++rank;
    if (rank > 30) rank = 30;
    if (rank == 0) {
        *item_id = -1;
        return CG_MAP_OK;
    }
    return cg_item_catalog_choose(catalog, category, rank, random, context, item_id);
}

cg_map_result cg_item_catalog_box_loot(const cg_item_catalog *catalog, int box_id, int members, int rank,
                                        cg_item_template_random random, void *context, int item_ids[64], size_t *count)
{
    static const int counts[3][5][3] = {
        {{5, 5, 0}, {4, 6, 0}, {3, 7, 0}, {2, 8, 0}, {1, 9, 0}},
        {{0, 8, 2}, {0, 8, 2}, {0, 8, 2}, {0, 8, 2}, {0, 8, 2}},
        {{0, 8, 1}, {0, 8, 2}, {0, 8, 3}, {0, 8, 4}, {0, 8, 5}}
    };
    const int *selected;
    int pending[64];
    int kind = box_id == 18004 ? 1 : box_id == 18003 ? 2 : 0;
    size_t used = 0;
    int i;
    int roll;
    int category;
    cg_map_result result;

    if (catalog == NULL || random == NULL || item_ids == NULL || count == NULL || members < 1 || members > 5) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    selected = counts[kind][members - 1];
    /* All three native entries are 18983; retain the random selection. */
    for (i = 0; i < selected[0]; ++i) {
        roll = random(context, 0, 2);
        if (roll < 0 || roll > 2) return CG_MAP_INVALID_ARGUMENT;
        pending[used++] = 18983;
    }
    for (i = 0; i < selected[1]; ++i) {
        roll = random(context, 1, 61);
        if (roll < 1 || roll > 61) return CG_MAP_INVALID_ARGUMENT;
        category = roll <= 40 ? (roll - 1) / 10 : roll == 41 ? 4 : roll <= 51 ? 5 : -1;
        if (category < 0) pending[used++] = -1;
        else {
            result = box_loot_item(catalog, category, rank, random, context, pending + used);
            if (result != CG_MAP_OK) return result;
            ++used;
        }
    }
    for (i = 0; i < selected[2]; ++i) {
        result = box_loot_item(catalog, 6, rank, random, context, pending + used);
        if (result != CG_MAP_OK) return result;
        ++used;
    }
    memcpy(item_ids, pending, used * sizeof(*pending));
    *count = used;
    return CG_MAP_OK;
}

static int32_t box_signed_value(uint32_t value)
{
    if (value <= INT32_MAX) return (int32_t)value;
    return -1 - (int32_t)(UINT32_MAX - value);
}

cg_map_result cg_item_catalog_box_select(const int *item_ids, size_t count, int32_t rank,
                                            cg_item_template_random random, void *context,
                                            int *item_id, int32_t *gold)
{
    int selected;
    int candidate;
    int roll;
    int extra;
    int32_t bound;
    int32_t amount = 0;
    int32_t minimum;
    int32_t maximum;
    size_t scanned;
    size_t i;

    if ((count != 0 && item_ids == NULL) || count >= 64 || random == NULL ||
        item_id == NULL || gold == NULL) return CG_MAP_INVALID_ARGUMENT;
    if (count != 0) {
        selected = random(context, 0, (int)count);
        if (selected < 0 || (size_t)selected > count) return CG_MAP_INVALID_ARGUMENT;
        for (scanned = 0; scanned < count; ++scanned) {
            candidate = (size_t)selected == count ? 0 : item_ids[selected];
            if (candidate > 0) {
                *item_id = candidate;
                *gold = 0;
                return CG_MAP_OK;
            }
            if (candidate < 0) {
                bound = box_signed_value((uint32_t)rank * 50u);
                minimum = bound < 0 ? bound : 0;
                maximum = bound > 0 ? bound : 0;
                /* Native gold draws continue for the remaining scan attempts. */
                for (i = scanned; i < count; ++i) {
                    roll = random(context, 100, 200);
                    if (roll < 100 || roll > 200) return CG_MAP_INVALID_ARGUMENT;
                    amount = 0;
                    if (rank != 0) {
                        extra = random(context, minimum, maximum);
                        if (extra < minimum || extra > maximum) return CG_MAP_INVALID_ARGUMENT;
                        amount = box_signed_value((uint32_t)rank * (uint32_t)roll + (uint32_t)extra);
                    }
                }
                break;
            }
            ++selected;
            if ((size_t)selected >= count) selected = 0;
        }
    }
    roll = random(context, 0, 2);
    if (roll < 0 || roll > 2) return CG_MAP_INVALID_ARGUMENT;
    *item_id = 18983;
    *gold = amount;
    return CG_MAP_OK;
}

cg_map_result cg_item_catalog_load(const cg_item_catalog_paths *paths,
                                    const cg_skill_table *skills, cg_item_catalog **out)
{
    cg_item_catalog *catalog;
    cg_map_result result;

    if (paths == NULL || skills == NULL || out == NULL || paths->templates == NULL ||
        paths->recipes == NULL || paths->materials == NULL || paths->mappings == NULL ||
        paths->auto_items == NULL ||
        (skills->count != 0 && skills->entries == NULL)) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    catalog = calloc(1, sizeof(*catalog));
    if (catalog == NULL) return CG_MAP_NO_MEMORY;
    result = cg_item_template_load(paths->templates, &catalog->templates);
    if (result != CG_MAP_OK) goto fail;
    result = cg_item_auto_load(paths->auto_items, &catalog->auto_items);
    if (result != CG_MAP_OK) goto fail;
    result = cg_item_catalog_build_index(catalog, NULL, 0);
    if (result != CG_MAP_OK) goto fail;
    result = cg_item_recipes_load(paths->recipes, skills, catalog->templates,
                                    &catalog->recipes);
    if (result != CG_MAP_OK) goto fail;
    result = cg_item_material_load(paths->materials, &catalog->materials);
    if (result != CG_MAP_OK) goto fail;
    result = cg_item_material_mappings_load(paths->mappings, paths->mappings_encoding,
                                             catalog->templates, catalog->materials,
                                             &catalog->mappings);
    if (result != CG_MAP_OK) goto fail;
    *out = catalog;
    return CG_MAP_OK;

fail:
    cg_item_catalog_free(catalog);
    return result;
}

void cg_item_catalog_free(cg_item_catalog *catalog)
{
    if (catalog == NULL) return;
    free_groups(catalog->groups);
    cg_item_material_mappings_free(&catalog->mappings);
    cg_item_material_free(catalog->materials);
    cg_item_recipes_free(catalog->recipes);
    cg_item_auto_free(catalog->auto_items);
    cg_item_template_free(catalog->templates);
    free(catalog);
}
