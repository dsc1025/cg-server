#ifndef CG_GUILD_MONSTER_DATA_H
#define CG_GUILD_MONSTER_DATA_H

#include "map_file.h"

typedef struct {
    int fields[14];
} cg_guild_monster;

typedef struct {
    int fields[15];
} cg_guild_monster_rank;

typedef struct {
    int fields[11];
} cg_guild_monster_item;

typedef struct {
    int fields[4];
} cg_guild_monster_favorite;

typedef struct {
    cg_guild_monster *entries;
    size_t count;
} cg_guild_monster_table;

typedef struct {
    cg_guild_monster_rank *entries;
    size_t count;
} cg_guild_monster_rank_table;

typedef struct {
    cg_guild_monster_item *entries;
    size_t count;
} cg_guild_monster_item_table;

typedef struct {
    int parameters[2];
    cg_guild_monster_favorite *entries;
    size_t count;
} cg_guild_monster_favorite_table;

typedef struct {
    int fields[2];
    char text[64];
} cg_guild_monster_text;

typedef struct {
    cg_guild_monster_text *entries;
    size_t group_count;
    size_t group_capacity;
} cg_guild_monster_text_table;

cg_map_result cg_guild_monster_load(const char *path, cg_guild_monster_table **out);
cg_map_result cg_guild_monster_rank_load(const char *path, cg_guild_monster_rank_table **out);
cg_map_result cg_guild_monster_item_load(const char *path, cg_guild_monster_item_table **out);
cg_map_result cg_guild_monster_favorite_load(const char *path,
                                            cg_guild_monster_favorite_table **out);
cg_map_result cg_guild_monster_text_load(const char *path, cg_guild_monster_text_table **out);
void cg_guild_monster_free(cg_guild_monster_table *table);
void cg_guild_monster_rank_free(cg_guild_monster_rank_table *table);
void cg_guild_monster_item_free(cg_guild_monster_item_table *table);
void cg_guild_monster_favorite_free(cg_guild_monster_favorite_table *table);
void cg_guild_monster_text_free(cg_guild_monster_text_table *table);

#endif
