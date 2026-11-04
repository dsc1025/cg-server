#ifndef CG_DEBUGGER_DATA_H
#define CG_DEBUGGER_DATA_H

#include "map_file.h"

typedef struct {
    char (*names)[32];
    size_t count;
} cg_debugger_table;

cg_map_result cg_debugger_load(const char *path, cg_debugger_table **out);
int cg_debugger_contains(const cg_debugger_table *table, const char *name);
void cg_debugger_free(cg_debugger_table *table);

#endif
