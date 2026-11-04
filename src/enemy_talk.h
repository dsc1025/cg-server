#ifndef CG_ENEMY_TALK_H
#define CG_ENEMY_TALK_H

#include "message_file.h"

typedef struct {
    int fields[26];
} cg_enemy_talk;

typedef struct {
    cg_enemy_talk *entries;
    size_t count;
} cg_enemy_talk_table;

typedef struct {
    const char *text;
    int style_16;
    int style_21;
} cg_enemy_talk_message;

typedef int (*cg_enemy_talk_condition)(void *context, int condition, size_t slot);

cg_map_result cg_enemy_talk_load(const char *path, cg_enemy_talk_table **out);
void cg_enemy_talk_free(cg_enemy_talk_table *table);
int cg_enemy_talk_find_index(const cg_enemy_talk_table *table, int id);
size_t cg_enemy_talk_collect(const cg_enemy_talk *talk, int event,
                             cg_enemy_talk_condition condition, void *context,
                             const cg_message_file *messages, cg_enemy_talk_message out[5]);

#endif
