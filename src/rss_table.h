#ifndef CG_RSS_TABLE_H
#define CG_RSS_TABLE_H

#include "map_file.h"
#include "dungeon_mt_random.h"

typedef struct {
    int fields[32];
} cg_rss_record;

typedef struct {
    cg_rss_record *entries;
    size_t count;
} cg_rss_table;

cg_map_result cg_rss_load(const char *path, cg_rss_table **out);
const cg_rss_record *cg_rss_find(const cg_rss_table *table, int id);
int cg_rss_choose(const cg_rss_table *table, int id, cg_dungeon_mt_random *random,
                    int *value);
int cg_rss_choose_for_resistance(const cg_rss_table *table, int resistance,
                                   int level_index, cg_dungeon_mt_random *random,
                                   int *value);
void cg_rss_free(cg_rss_table *table);

#endif
