#ifndef CG_PETMAIL_DATA_H
#define CG_PETMAIL_DATA_H

#include "map_file.h"

typedef struct {
    int fields[3];
} cg_petmail_record;

typedef struct {
    cg_petmail_record *entries;
    size_t count;
} cg_petmail_table;

cg_map_result cg_petmail_data_load(const char *path, cg_petmail_table **out);
int cg_petmail_find_index(const cg_petmail_table *table, int id);
uint32_t cg_petmail_mistake_weight_total(const cg_petmail_table *table);
void cg_petmail_data_free(cg_petmail_table *table);

#endif
