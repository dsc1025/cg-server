#include "item_material.h"
#include "yaml_data.h"

cg_map_result cg_item_material_mappings_load(const char *path, const char *encoding,
                                             const cg_item_template_table *items,
                                             const cg_item_material_table *materials,
                                             cg_item_material_mappings *mappings)
{
    yaml_document_t document;
    yaml_node_t *root;
    cg_map_result result;

    if (path == NULL || items == NULL || materials == NULL || mappings == NULL ||
        (items->count != 0 && items->entries == NULL) ||
        (materials->count != 0 && materials->entries == NULL) ||
        mappings->count > mappings->capacity ||
        (mappings->capacity != 0 && mappings->entries == NULL)) {
        return CG_MAP_INVALID_ARGUMENT;
    }
    result = cg_yaml_load(path, encoding, &document);
    if (result != CG_MAP_OK) return result;
    root = yaml_document_get_root_node(&document);
    if (root != NULL && root->type == YAML_MAPPING_NODE) {
        yaml_node_pair_t *pair;

        for (pair = root->data.mapping.pairs.start;
             pair != root->data.mapping.pairs.top; ++pair) {
            yaml_node_t *types = yaml_document_get_node(&document, pair->value);
            yaml_node_pair_t *type;
            int item_id;

            if (!cg_yaml_integer(yaml_document_get_node(&document, pair->key), &item_id) ||
                item_id < 0 || cg_item_template_find(items, item_id) == NULL ||
                types == NULL || types->type != YAML_MAPPING_NODE) continue;
            for (type = types->data.mapping.pairs.start;
                 type != types->data.mapping.pairs.top; ++type) {
                int item_type;
                int material_id;

                /* FUN_140263050 abandons this item's remaining entries on invalid data. */
                if (!cg_yaml_integer(yaml_document_get_node(&document, type->key),
                                     &item_type) || item_type < 0 ||
                    !cg_yaml_integer(yaml_document_get_node(&document, type->value),
                                     &material_id) || material_id < 0 ||
                    cg_item_material_find(materials, material_id) == NULL) break;
                result = cg_item_material_mappings_set(mappings, materials, 1,
                                                        item_id, item_type, material_id);
                if (result != CG_MAP_OK) goto done;
            }
        }
    }

done:
    yaml_document_delete(&document);
    return result;
}
