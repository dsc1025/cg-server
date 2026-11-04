#ifndef CG_ENEMY_AI_H
#define CG_ENEMY_AI_H

#include "map_file.h"
#include "tech_data.h"

typedef struct {
    int fields[41];
} cg_enemy_ai;

typedef struct {
    cg_enemy_ai *entries;
    size_t count;
} cg_enemy_ai_table;

typedef struct {
    int condition;
    int target;
    int action;
    int parameter;
} cg_enemy_ai_rule;

typedef struct {
    int hp;
    int maximum_hp;
    int fp;
    int maximum_fp;
} cg_enemy_ai_self_state;

typedef struct {
    int valid;
    int active;
    uint32_t flags;
    int hp;
    int maximum_hp;
    int kind;
    int status[6];
    int position;
    int has_extended_state;
    int extended_state[7];
    int action;
    int tech_id;
    int weapon_type;
    uint32_t weapon_flags;
    int action_state;
    int image;
} cg_enemy_ai_member;

typedef struct {
    cg_enemy_ai_member members[2][10];
    int self_side;
    int round;
    int counters[2];
    int side_markers[2];
    uint32_t timestamp;
    uint32_t battle_flags;
    int block_count;
} cg_enemy_ai_battle_state;

typedef struct {
    int action;
    int target;
    int tech_id;
} cg_enemy_ai_command;

typedef int (*cg_enemy_ai_random)(void *context, int minimum, int maximum);

cg_map_result cg_enemy_ai_load(const char *path, cg_enemy_ai_table **out);
void cg_enemy_ai_free(cg_enemy_ai_table *table);
int cg_enemy_ai_find_index(const cg_enemy_ai_table *table, int id);
int cg_enemy_ai_get_rule(const cg_enemy_ai *ai, size_t slot, cg_enemy_ai_rule *rule);
int cg_enemy_ai_basic_condition(int type, int parameter, const cg_enemy_ai_self_state *state,
                                 cg_enemy_ai_random random, void *context);
int cg_enemy_ai_battle_condition(int type, int parameter,
                                  const cg_enemy_ai_self_state *self,
                                  const cg_enemy_ai_battle_state *battle,
                                  cg_enemy_ai_random random, void *context);
/* Condition gate without the separate AI-rule probability roll. */
int cg_enemy_ai_test_condition(int type, const cg_enemy_ai_self_state *self,
                                const cg_enemy_ai_battle_state *battle,
                                cg_enemy_ai_random random, void *context);
int cg_enemy_ai_select_target(int type, const cg_enemy_ai_battle_state *battle,
                               int actor_position, cg_enemy_ai_random random, void *context);
int cg_enemy_ai_choose(const cg_enemy_ai *ai, const cg_enemy_ai_self_state *self,
                        const cg_enemy_ai_battle_state *battle, int actor_position,
                        int previous_rule_one_based, const cg_tech_table *techs,
                        const cg_skill_table *skills, cg_enemy_ai_random random, void *context,
                        cg_enemy_ai_command *command);

#endif
