#ifndef CG_YAML_DATA_H
#define CG_YAML_DATA_H

#include "map_file.h"

#include <yaml.h>

/* A non-NULL encoding names the source encoding to convert to UTF-8. */
cg_map_result cg_yaml_load(const char *path, const char *encoding,
                            yaml_document_t *document);
int cg_yaml_integer(const yaml_node_t *node, int *value);

#endif
