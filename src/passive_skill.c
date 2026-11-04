#include "passive_skill.h"
#include "yaml_data.h"

#include <stdlib.h>
#include <string.h>

static int compare_ids(const void *first, const void *second)
{
    int a = *(const int *)first;
    int b = *(const int *)second;

    return (a > b) - (a < b);
}

cg_map_result cg_passive_skill_load(const char *path, const char *encoding,
                                     cg_passive_skill_table **out)
{
    yaml_document_t document;
    yaml_node_t *root;
    yaml_node_t *sequence = NULL;
    cg_passive_skill_table *table;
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

        for (pair = root->data.mapping.pairs.start;
             pair != root->data.mapping.pairs.top; ++pair) {
            yaml_node_t *key = yaml_document_get_node(&document, pair->key);

            if (key != NULL && key->type == YAML_SCALAR_NODE &&
                key->data.scalar.length == 12 &&
                memcmp(key->data.scalar.value, "PassiveSkill", 12) == 0) {
                sequence = yaml_document_get_node(&document, pair->value);
                break;
            }
        }
    }
    if (sequence != NULL && sequence->type == YAML_SEQUENCE_NODE) {
        yaml_node_item_t *item;
        size_t capacity = (size_t)(sequence->data.sequence.items.top -
                                   sequence->data.sequence.items.start);
        size_t i;
        size_t unique = 0;

        if (capacity > SIZE_MAX / sizeof(*table->ids)) goto no_memory;
        if (capacity != 0) {
            table->ids = malloc(capacity * sizeof(*table->ids));
            if (table->ids == NULL) goto no_memory;
        }
        for (item = sequence->data.sequence.items.start;
             item != sequence->data.sequence.items.top; ++item) {
            int id;

            if (cg_yaml_integer(yaml_document_get_node(&document, *item), &id) && id >= 0) {
                table->ids[table->count++] = id;
            }
        }
        if (table->count > 1) qsort(table->ids, table->count, sizeof(*table->ids), compare_ids);
        for (i = 0; i < table->count; ++i) {
            if (unique == 0 || table->ids[i] != table->ids[unique - 1]) {
                table->ids[unique++] = table->ids[i];
            }
        }
        table->count = unique;
    }
    yaml_document_delete(&document);
    *out = table;
    return CG_MAP_OK;

no_memory:
    yaml_document_delete(&document);
    cg_passive_skill_free(table);
    return CG_MAP_NO_MEMORY;
}

int cg_passive_skill_contains(const cg_passive_skill_table *table, int id)
{
    size_t lower = 0;
    size_t upper;

    if (table == NULL) return 0;
    upper = table->count;
    while (lower < upper) {
        size_t middle = lower + (upper - lower) / 2;

        if (table->ids[middle] < id) lower = middle + 1;
        else upper = middle;
    }
    return lower < table->count && table->ids[lower] == id;
}

void cg_passive_skill_free(cg_passive_skill_table *table)
{
    if (table == NULL) return;
    free(table->ids);
    free(table);
}
