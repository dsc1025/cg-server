#ifndef CG_BATTLE_AI_H
#define CG_BATTLE_AI_H

#include "battle_talk.h"
#include "enemy_data.h"

typedef struct {
    cg_enemy_ai_self_state self;
    int weapon_type;
    uint32_t weapon_flags;
    int image;
    int talk_id;
    int previous_rule;
    int ai_id;
    int two_actions;
    char name[33];
} cg_battle_ai_actor;

typedef struct cg_battle_ai_context {
    cg_battle_runtime *battle;
    const cg_battle_character_access *characters;
    const cg_battle_actor_access *actors;
    const cg_enemy_base_table *bases;
    uint32_t timestamp;
    uint32_t (*type_mask)(void *context, int type);
    int (*other)(void *context, int number, cg_battle_ai_actor *actor);
    int (*rule_selected)(void *context, int number, int rule);
    void *context;
    const uint32_t *clock;
} cg_battle_ai_context;

typedef struct cg_battle_level_average_context {
    cg_battle_runtime *battle;
    const cg_battle_ai_context *ai;
    const cg_battle_talk_context *talk;
    int ignore_level_one;
    int (*emit)(void *context, int position, const char *text, int color, int mode);
    void *context;
} cg_battle_level_average_context;

int cg_battle_ai_level_averages(const cg_battle_level_average_context *context);

typedef struct cg_battle_enemy_command_context {
    cg_battle_ai_context actors;
    const cg_enemy_ai_table *tactics;
    const cg_tech_table *techs;
    const cg_skill_table *skills;
    cg_enemy_ai_random random;
    void *random_context;
} cg_battle_enemy_command_context;

int cg_battle_ai_read_actor(int number, const cg_battle_ai_context *context, cg_battle_ai_actor *out);
int cg_battle_ai_ranged(void *context, int number);
/* Condition helpers scan raw roster characters, without replacing mounted players. */
int cg_battle_ai_snapshot(int self_side, const cg_battle_ai_context *context, cg_enemy_ai_battle_state *out);
int cg_battle_ai_talk_event(int number, int condition_side, int event, const cg_battle_ai_context *context,
                            const cg_battle_talk_context *talk);
int cg_battle_ai_talk_encounter(int number, int condition_side, const cg_battle_ai_context *context,
                                   const cg_battle_talk_context *talk,
                                   int (*emit)(void *context, int position, const char *text, int color, int mode),
                                   void *emit_context);
int cg_battle_ai_talk_side(int event, const cg_battle_ai_context *context, const cg_battle_talk_context *talk);
int cg_battle_ai_talk_before_action(int number, int condition_side, const cg_battle_ai_context *context,
                                    const cg_battle_talk_context *talk,
                                    int (*flush)(void *context), void *flush_context);
int cg_battle_ai_talk_after_action(int number, int condition_side, const cg_battle_ai_context *context,
                                    const cg_battle_talk_context *talk,
                                    int (*flush)(void *context), void *flush_context);
int cg_battle_ai_talk_death(int number, int condition_side, const cg_battle_ai_context *context,
                            const cg_battle_talk_context *talk);
/* Native 0x1400edc60 plus target/action conversion in 0x14028d740.
   command is in/out: unknown target/action forms retain their incoming values.
   Returns the selected zero-based rule, -1 no rule, -2 invalid. */
int cg_battle_ai_choose_enemy(int number, const cg_enemy_ai_table *tactics,
                                const cg_tech_table *techs, const cg_skill_table *skills,
                                cg_enemy_ai_random random, void *random_context,
                                const cg_battle_ai_context *context, cg_enemy_ai_command *command);
/* Native 0x14028d740 without EnemyCommandEvent Lua callbacks; position < 1 selects the full side.
   Returns 1 on success (including an inactive enemy side), -1 invalid. */
int cg_battle_ai_enemy_commands(int position, const cg_battle_enemy_command_context *context);
/* 2c6e90 for special positions 50/51; the native missing-AI path reads unwritten locals. */
int cg_battle_ai_guardian_command(int position, const cg_battle_enemy_command_context *context);

#endif
