#include "skill_group.h"
#include "yaml_data.h"

#include <stdlib.h>

static int compare_skill_ids(const void *first, const void *second)
{
    int a = *(const int *)first;
    int b = *(const int *)second;

    return (a > b) - (a < b);
}

cg_map_result cg_skill_group_load(const char *path, const cg_skill_table *skills,
                                   cg_skill_group_table **out)
{
    yaml_document_t document;
    yaml_node_t *root;
    cg_skill_group_table *table;
    cg_map_result result = CG_MAP_OK;

    if (path == NULL || skills == NULL || out == NULL ||
        (skills->count != 0 && skills->entries == NULL)) return CG_MAP_INVALID_ARGUMENT;
    result = cg_yaml_load(path, NULL, &document);
    if (result != CG_MAP_OK) return result;
    table = calloc(1, sizeof(*table));
    if (table == NULL) {
        yaml_document_delete(&document);
        return CG_MAP_NO_MEMORY;
    }
    root = yaml_document_get_root_node(&document);
    if (root != NULL && root->type == YAML_MAPPING_NODE) {
        yaml_node_pair_t *pair;
        size_t capacity = (size_t)(root->data.mapping.pairs.top -
                                   root->data.mapping.pairs.start);

        if (capacity > SIZE_MAX / sizeof(*table->entries)) {
            result = CG_MAP_NO_MEMORY;
            goto done;
        }
        if (capacity != 0) {
            table->entries = calloc(capacity, sizeof(*table->entries));
            if (table->entries == NULL) {
                result = CG_MAP_NO_MEMORY;
                goto done;
            }
        }
        for (pair = root->data.mapping.pairs.start;
             pair != root->data.mapping.pairs.top; ++pair) {
            yaml_node_t *key = yaml_document_get_node(&document, pair->key);
            yaml_node_t *sequence = yaml_document_get_node(&document, pair->value);
            yaml_node_item_t *item;
            cg_skill_group pending = {0};
            size_t count;
            size_t i;
            size_t unique;

            if (!cg_yaml_integer(key, &pending.id) || pending.id < 0 ||
                sequence == NULL || sequence->type != YAML_SEQUENCE_NODE) continue;
            count = (size_t)(sequence->data.sequence.items.top -
                             sequence->data.sequence.items.start);
            if (count > SIZE_MAX / sizeof(*pending.skill_ids)) {
                result = CG_MAP_NO_MEMORY;
                goto done;
            }
            if (count != 0) {
                pending.skill_ids = malloc(count * sizeof(*pending.skill_ids));
                if (pending.skill_ids == NULL) {
                    result = CG_MAP_NO_MEMORY;
                    goto done;
                }
            }
            for (item = sequence->data.sequence.items.start;
                 item != sequence->data.sequence.items.top; ++item) {
                int id;

                if (cg_yaml_integer(yaml_document_get_node(&document, *item), &id) &&
                    cg_skill_find_index(skills, id) >= 0) {
                    pending.skill_ids[pending.count++] = id;
                }
            }
            if (pending.count > 1) {
                qsort(pending.skill_ids, pending.count, sizeof(*pending.skill_ids),
                      compare_skill_ids);
            }
            unique = 0;
            for (i = 0; i < pending.count; ++i) {
                if (unique == 0 || pending.skill_ids[i] != pending.skill_ids[unique - 1]) {
                    pending.skill_ids[unique++] = pending.skill_ids[i];
                }
            }
            pending.count = unique;
            for (i = 0; i < table->count; ++i) {
                if (table->entries[i].id == pending.id) break;
            }
            if (i == table->count) ++table->count;
            else free(table->entries[i].skill_ids);
            table->entries[i] = pending;
        }
    }

done:
    yaml_document_delete(&document);
    if (result != CG_MAP_OK) {
        cg_skill_group_free(table);
        return result;
    }
    *out = table;
    return CG_MAP_OK;
}

const cg_skill_group *cg_skill_group_find(const cg_skill_group_table *table, int id)
{
    size_t i;

    if (table == NULL) return NULL;
    for (i = 0; i < table->count; ++i) {
        if (table->entries[i].id == id) return &table->entries[i];
    }
    return NULL;
}

int cg_skill_group_contains(const cg_skill_group_table *table, int group_id, int skill_id)
{
    const cg_skill_group *group = cg_skill_group_find(table, group_id);
    size_t lower = 0;
    size_t upper;

    if (group == NULL) return 0;
    upper = group->count;
    while (lower < upper) {
        size_t middle = lower + (upper - lower) / 2;

        if (group->skill_ids[middle] < skill_id) lower = middle + 1;
        else upper = middle;
    }
    return lower < group->count && group->skill_ids[lower] == skill_id;
}

void cg_skill_group_free(cg_skill_group_table *table)
{
    size_t i;

    if (table == NULL) return;
    for (i = 0; i < table->count; ++i) free(table->entries[i].skill_ids);
    free(table->entries);
    free(table);
}
