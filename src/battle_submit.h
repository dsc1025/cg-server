#ifndef CG_BATTLE_SUBMIT_H
#define CG_BATTLE_SUBMIT_H

#include "battle_actor.h"
#include "battle_roster.h"
#include "battle_target.h"
#include "battle_skill.h"

typedef struct {
    const cg_battle_actor_access *actors;
    const cg_battle_character_access *characters;
    const cg_battle_roster *roster;
    const cg_tech_table *techs;
    const cg_skill_table *skills;
    int maximum_items;
    uint32_t (*type_mask)(void *context, int type);
    int (*item_category)(void *context, int type);
    int disable_on_cheat;
    void (*disable)(void *context, int owner);
    void *context;
    int (*work_result)(void *context, int character, int32_t success, int32_t type, const char *details);
    void *work_result_context;
    /* NULL retains the shared callback context. */
    void *disable_context;
} cg_battle_submit_context;

/* Native 0x1402e7450 command validation and state writes, excluding Lua action events. */
int cg_battle_submit(int number, int action, int target, int tech,
                        const cg_battle_submit_context *context);

/* Direct native handlers and battle Rider/RiderPet; context is cg_battle_submit_context.
   Compatible with the suit command resolver; unsupported handlers return NULL. */
cg_battle_skill_command_handler cg_battle_submit_skill_handler(void *context, int tech_index);

/* cg_character_skill_execution_context.invoke adapter; context is the submit context. */
int cg_battle_submit_execute_skill(void *context, cg_character_runtime *owner,
                                    int skill_slot, int tech_slot, int target,
                                    const cg_tech_record *tech, const char *argument);
int cg_battle_submit_bind_skill_execution(cg_character_skill_execution_context *execution,
                                            cg_battle_submit_context *submit);

typedef struct {
    const cg_battle_submit_context *submit;
    const cg_character_skill_execution_context *execution;
    const cg_battle_skill_context *skills;
} cg_battle_submit_skill_input_context;

/* Decoded S| skill_slot|tech_slot|target and W| pet_skill_slot|target. */
int cg_battle_submit_player_skill(void *context, int character, const char *command);
int cg_battle_submit_pet_skill(void *context, int character, const char *command);
int cg_battle_submit_skill_input(void *context, int character, const char *command);

/* Decoded Rg payload's simple commands; caller performs c63d0 readiness after handling.
   Returns 1 handled, 0 invalid actor, -1 invalid/interrupted, -2 other command branch. */
int cg_battle_submit_simple(int number, const char *command, const cg_battle_submit_context *context);

typedef struct {
    const cg_battle_submit_context *submit;
    const cg_battle_target_context *targets;
    int (*replacement)(void *context, int character, int tech, int target);
    void *context;
} cg_battle_submit_attack_context;

/* H| target: mounted actor, reachability, cf9f0 replacement, then ordinary attack. */
int cg_battle_submit_attack(int number, const char *command, const cg_battle_submit_attack_context *context);
int cg_battle_submit_bind_attack_suits(cg_battle_submit_attack_context *attack,
                                          cg_battle_skill_suit_command_context *suits);

#endif
