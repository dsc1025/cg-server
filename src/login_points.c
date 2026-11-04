#include "login_points.h"
#include "yaml_data.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

cg_map_result cg_login_points_load(const char *path, const char *encoding,
                                    cg_login_point_table **out)
{
    yaml_document_t document;
    yaml_node_t *root;
    cg_login_point_table *table;
    cg_map_result result;

    if (path == NULL || out == NULL) return CG_MAP_INVALID_ARGUMENT;
    result = cg_yaml_load(path, encoding, &document);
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
            cg_login_point_group pending = {0};
            size_t count;
            size_t i;

            if (key == NULL || key->type != YAML_SCALAR_NODE) {
                result = CG_MAP_INVALID_FORMAT;
                goto done;
            }
            if (key->data.scalar.length == 4 &&
                strcmp((const char *)key->tag, YAML_NULL_TAG) != 0 &&
                memcmp(key->data.scalar.value, "init", 4) == 0) {
                pending.id = -1;
            } else if (!cg_yaml_integer(key, &pending.id) || pending.id < -1) {
                continue;
            }
            if (sequence == NULL || sequence->type != YAML_SEQUENCE_NODE) continue;
            count = (size_t)(sequence->data.sequence.items.top -
                             sequence->data.sequence.items.start);
            if (count > SIZE_MAX / sizeof(*pending.points)) {
                result = CG_MAP_NO_MEMORY;
                goto done;
            }
            if (count != 0) {
                pending.points = malloc(count * sizeof(*pending.points));
                if (pending.points == NULL) {
                    result = CG_MAP_NO_MEMORY;
                    goto done;
                }
            }
            for (item = sequence->data.sequence.items.start;
                 item != sequence->data.sequence.items.top; ++item) {
                yaml_node_t *row = yaml_document_get_node(&document, *item);
                int values[4] = {0, 1000, 141, 148};
                cg_login_point *point;
                size_t field;

                if (row == NULL || row->type != YAML_SEQUENCE_NODE ||
                    row->data.sequence.items.top - row->data.sequence.items.start != 4) {
                    continue;
                }
                for (field = 0; field < 4; ++field) {
                    cg_yaml_integer(yaml_document_get_node(&document,
                                    row->data.sequence.items.start[field]), &values[field]);
                }
                point = &pending.points[pending.count++];
                point->map_group = values[0];
                point->floor = values[1];
                point->x = values[2];
                point->y = values[3];
            }
            for (i = 0; i < table->count; ++i) {
                if (table->entries[i].id == pending.id) break;
            }
            if (i == table->count) ++table->count;
            else free(table->entries[i].points);
            table->entries[i] = pending;
        }
    }

done:
    yaml_document_delete(&document);
    if (result != CG_MAP_OK) {
        cg_login_points_free(table);
        return result;
    }
    *out = table;
    return CG_MAP_OK;
}

const cg_login_point_group *cg_login_points_find(const cg_login_point_table *table, int id)
{
    size_t i;

    if (table == NULL) return NULL;
    for (i = 0; i < table->count; ++i) {
        if (table->entries[i].id == id) return &table->entries[i];
    }
    return NULL;
}

int cg_login_points_select(const cg_login_point_table *table, int use_saved_point,
                            int group_id, int initial_first_only,
                            cg_login_point_random random, void *context,
                            cg_login_point *point)
{
    const cg_login_point_group *group;
    size_t selected = 0;

    if (table == NULL || point == NULL) return 0;
    if (use_saved_point) {
        group = cg_login_points_find(table, group_id);
        if (group == NULL) group = cg_login_points_find(table, 0);
    } else {
        group = cg_login_points_find(table, -1);
    }
    if (group == NULL || group->count == 0 || group->points == NULL) return 0;
    if (group->count > 1 && (use_saved_point || !initial_first_only)) {
        int value;

        if (random == NULL || group->count - 1 > INT_MAX) return 0;
        value = random(context, 0, (int)(group->count - 1));
        if (value < 0 || (size_t)value >= group->count) return 0;
        selected = (size_t)value;
    }
    *point = group->points[selected];
    return 1;
}

void cg_login_points_free(cg_login_point_table *table)
{
    size_t i;

    if (table == NULL) return;
    for (i = 0; i < table->count; ++i) free(table->entries[i].points);
    free(table->entries);
    free(table);
}
