#ifndef CG_BATTLE_TALK_H
#define CG_BATTLE_TALK_H

#include "battle_runtime.h"
#include "battle_output.h"
#include "enemy_talk.h"

typedef struct {
    int kind;
    int talk_id;
    int previous_rule;
    char name[33];
    cg_enemy_ai_self_state self;
} cg_battle_talk_actor;

typedef struct {
    const cg_battle_runtime *battle;
    const cg_enemy_ai_battle_state *state;
    const cg_enemy_talk_table *talks;
    const cg_message_file *messages;
    cg_enemy_ai_random random;
    void *random_context;
    cg_battle_output *output;
} cg_battle_talk_context;

/* Per-actor events 1..25: 1 emitted, 0 no event, -1 invalid. */
int cg_battle_talk_event(int position, int event, const cg_battle_talk_actor *actor,
                        const cg_battle_talk_context *context);
/* Native 0x1400eb0f0 event 25 / 0x1400ea780; 1 emitted, 0 no event, -1 invalid. */
int cg_battle_talk_death(int position, const cg_battle_talk_actor *actor,
                        const cg_battle_talk_context *context);
int cg_battle_talk_encounter(int position, const cg_battle_talk_actor *actor,
                                const cg_battle_talk_context *context,
                                int (*emit)(void *context, int position, const char *text, int color, int mode),
                                void *emit_context);

#endif
