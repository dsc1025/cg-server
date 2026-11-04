#include "head_cover.h"
#include "yaml_data.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

cg_map_result cg_head_cover_load(const char *path, cg_head_cover_table **out)
{
    char line[256];
    cg_head_cover_table *table;
    size_t capacity = 0;
    FILE *file;

    if (path == NULL || out == NULL) return CG_MAP_INVALID_ARGUMENT;
    file = fopen(path, "rb");
    if (file == NULL) return CG_MAP_IO_ERROR;
    table = calloc(1, sizeof(*table));
    if (table == NULL) {
        fclose(file);
        return CG_MAP_NO_MEMORY;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        cg_head_cover pending;
        char *second;
        char *end;
        size_t i;

        if (line[0] == '#' || line[0] == '\n') continue;
        line[strcspn(line, "\r\n")] = '\0';
        pending.item_id = atoi(line);
        second = strchr(line, '\t');
        second = second == NULL ? line : second + 1;
        end = strchr(second, '\t');
        if (end != NULL) *end = '\0';
        pending.image_id = atoi(second);
        for (i = 0; i < table->count; ++i) {
            if (table->entries[i].item_id == pending.item_id) break;
        }
        if (i < table->count) {
            table->entries[i] = pending;
            continue;
        }
        if (table->count == capacity) {
            cg_head_cover *entries;
            size_t next_capacity;

            if (capacity > SIZE_MAX / 2 / sizeof(*entries)) goto no_memory;
            next_capacity = capacity == 0 ? 64 : capacity * 2;
            entries = realloc(table->entries, next_capacity * sizeof(*entries));
            if (entries == NULL) goto no_memory;
            table->entries = entries;
            capacity = next_capacity;
        }
        table->entries[table->count++] = pending;
    }
    if (ferror(file)) {
        fclose(file);
        cg_head_cover_free(table);
        return CG_MAP_IO_ERROR;
    }
    fclose(file);
    *out = table;
    return CG_MAP_OK;

no_memory:
    fclose(file);
    cg_head_cover_free(table);
    return CG_MAP_NO_MEMORY;
}

int cg_head_cover_find(const cg_head_cover_table *table, int item_id, int *image_id)
{
    size_t i;

    if (table == NULL || image_id == NULL) return 0;
    for (i = 0; i < table->count; ++i) {
        if (table->entries[i].item_id == item_id) {
            *image_id = table->entries[i].image_id;
            return 1;
        }
    }
    return 0;
}

int cg_head_cover_default(int item_id, int *image_id)
{
    static const int images[28] = {
        114206, 114196, 114173, 114174, 114208, 114189, 114190,
        114191, 114192, 114193, 114177, 114185, 114186, 114187,
        114188, 114207, 114204, 114175, 114197, 114184, 114181,
        114182, 114202, 114180, 114203, 114210, 114178, 114195
    };

    if (image_id == NULL) return 0;
    if (item_id >= 607700 && item_id <= 607754) {
        *image_id = 114170 + item_id - 607700;
        return 1;
    }
    if (item_id >= 650100 && item_id <= 650127) {
        *image_id = images[item_id - 650100];
        return 1;
    }
    return 0;
}

void cg_head_cover_free(cg_head_cover_table *table)
{
    if (table == NULL) return;
    free(table->entries);
    free(table);
}

cg_map_result cg_head_gear_load(const char *path, cg_head_gear_table **out)
{
    static const char *const keys[] = {"front", "back", "pet0", "pet1", "pet2"};
    yaml_document_t document;
    yaml_node_t *root;
    cg_head_gear_table *table;
    cg_map_result result;
    size_t capacity = 0;
    size_t category;

    if (path == NULL || out == NULL) return CG_MAP_INVALID_ARGUMENT;
    result = cg_yaml_load(path, NULL, &document);
    if (result != CG_MAP_OK) return result;
    table = calloc(1, sizeof(*table));
    if (table == NULL) {
        yaml_document_delete(&document);
        return CG_MAP_NO_MEMORY;
    }
    root = yaml_document_get_root_node(&document);
    if (root != NULL && root->type == YAML_MAPPING_NODE) {
        for (category = 0; category < sizeof(keys) / sizeof(keys[0]); ++category) {
            yaml_node_pair_t *pair;
            yaml_node_t *sequence = NULL;
            yaml_node_item_t *item;

            for (pair = root->data.mapping.pairs.start;
                 pair != root->data.mapping.pairs.top; ++pair) {
                yaml_node_t *key = yaml_document_get_node(&document, pair->key);

                if (key != NULL && key->type == YAML_SCALAR_NODE &&
                    key->data.scalar.length == strlen(keys[category]) &&
                    memcmp(key->data.scalar.value, keys[category], key->data.scalar.length) == 0) {
                    sequence = yaml_document_get_node(&document, pair->value);
                    break;
                }
            }
            if (sequence == NULL || sequence->type != YAML_SEQUENCE_NODE) continue;
            for (item = sequence->data.sequence.items.start;
                 item != sequence->data.sequence.items.top; ++item) {
                int id;
                size_t i;

                if (!cg_yaml_integer(yaml_document_get_node(&document, *item), &id) || id <= 0) {
                    continue;
                }
                for (i = 0; i < table->count; ++i) {
                    if (table->entries[i].id == id) break;
                }
                if (i == table->count) {
                    if (table->count == capacity) {
                        cg_head_gear *entries;
                        size_t next_capacity;

                        if (capacity > SIZE_MAX / 2 / sizeof(*entries)) goto no_memory;
                        next_capacity = capacity == 0 ? 64 : capacity * 2;
                        entries = realloc(table->entries, next_capacity * sizeof(*entries));
                        if (entries == NULL) goto no_memory;
                        table->entries = entries;
                        capacity = next_capacity;
                    }
                    table->entries[table->count++].id = id;
                }
                table->entries[i].category = (int)category + 1;
            }
        }
    }
    yaml_document_delete(&document);
    *out = table;
    return CG_MAP_OK;

no_memory:
    yaml_document_delete(&document);
    cg_head_gear_free(table);
    return CG_MAP_NO_MEMORY;
}

int cg_head_gear_category(const cg_head_gear_table *table, int id)
{
    size_t i;

    if (table == NULL) return 0;
    for (i = 0; i < table->count; ++i) {
        if (table->entries[i].id == id) return table->entries[i].category;
    }
    return 0;
}

int cg_head_cover_select(const cg_head_cover_table *covers, const cg_head_gear_table *gear,
                            int mode, const int32_t *item_ids, const int *enabled,
                            size_t count, int32_t effects[3])
{
    int32_t pending[3] = {-1, -1, -1};
    size_t front = 0;
    size_t back = 3;
    size_t i;

    if (effects == NULL || count > 8 ||
        (count != 0 && (item_ids == NULL || enabled == NULL)) ||
        (covers != NULL && covers->count != 0 && covers->entries == NULL) ||
        (gear != NULL && gear->count != 0 && gear->entries == NULL)) return 0;
    for (i = 0; i < count && front < back; ++i) {
        int image;
        int found;

        if (!enabled[i]) continue;
        found = covers == NULL ? cg_head_cover_default(item_ids[i], &image) :
                                    cg_head_cover_find(covers, item_ids[i], &image);
        if (!found || image <= 0) continue;
        if (mode != 2) pending[0] = image;
        else if (front == 0 && cg_head_gear_category(gear, image) > 0) pending[--back] = image;
        else pending[front++] = image;
    }
    memcpy(effects, pending, sizeof(pending));
    return 1;
}

void cg_head_gear_free(cg_head_gear_table *table)
{
    if (table == NULL) return;
    free(table->entries);
    free(table);
}
