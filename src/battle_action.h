#ifndef CG_BATTLE_ACTION_H
#define CG_BATTLE_ACTION_H

#include "battle_runtime.h"
#include "battle_target.h"
#include "battle_status.h"
#include "battle_skill.h"
#include "battle_output.h"
#include "battle_ai.h"
#include "battle_enemy.h"
#include "battle_exit.h"

typedef struct {
    cg_battle_runtime *battle;
    const cg_battle_target_context *targets;
    const cg_battle_status_context *status;
    int (*other_status)(void *context, int character, cg_battle_entry *entry, int position,
                        const cg_battle_status_context *status);
    void *context;
    const cg_battle_skill_context *skills;
    const cg_battle_skill_experience_context *experience;
    cg_battle_output *output;
} cg_battle_action_context;

typedef struct {
    int *positions;
    size_t capacity;
    int *count;
} cg_battle_action_position_queue;

/* Native 0x1400dada0: 1 unchanged, 0 confused, -1 invalid. */
int cg_battle_action_confusion(int character, int mode, const cg_battle_action_context *context);
/* Initial action checks and target rewrites in 0x1402f2ab0, before combo/passive processing. */
int cg_battle_action_prepare(const cg_battle_turn_action *action, const cg_battle_action_context *context);
typedef struct {
    const cg_battle_action_context *action;
    const cg_battle_ai_context *weapons;
    float *action_factor;
    float *secondary_factor;
    int *weather;
    int *animation;
} cg_battle_action_begin_context;

/* Returns 1 ready, 0 skipped/blocked, -1 interrupted. */
int cg_battle_action_begin(const cg_battle_turn_action *action, const cg_battle_action_begin_context *context);
int cg_battle_action_passive_cost(int character, const cg_battle_action_context *context);
int cg_battle_action_combinations(cg_battle_turn_order *order, const cg_battle_action_context *context);
int cg_battle_action_prepare_order(cg_battle_turn_order *order, cg_battle_turn_workspace *workspace,
                                      const cg_battle_action_context *context, cg_battle_enemy_store *enemies,
                                      float *action_factor);
int cg_battle_action_pet_obedience_roll(int32_t loyalty, uint32_t (*random)(void *context),
                                           void *context, int *result);
int cg_battle_action_pet_obedience_command(int character, const cg_battle_action_context *context, int *result);

typedef struct {
    const cg_battle_action_context *action;
    const cg_battle_exit_context *exit;
} cg_battle_pet_obedience_context;

/* e4190 without Lua: -1 obey/ineligible, 1 refused, 2 left, -2 interrupted.
   Mode 1 rewrites commands without output or removing a pet. */
int cg_battle_action_pet_obedience(int position, int mode, const cg_battle_pet_obedience_context *context);
/* Returns 1 with action 11 retained, 0 after ordinary-attack fallback, -1 interrupted. */
int cg_battle_action_combination_ready(cg_battle_turn_order *order, size_t index,
                                         const cg_battle_pet_obedience_context *context);

typedef struct {
    const int *jobs;
    size_t job_count;
    int maximum_grade;
    float other_job_rate;
    /* Supplies the native outer skill-slot index; 1 available, otherwise interrupted. */
    int (*pet_skill_slot)(void *context, int character, int *slot);
    void *context;
} cg_battle_action_assassination_context;

typedef struct {
    const cg_battle_action_begin_context *begin;
    const cg_battle_pet_obedience_context *pets;
    const cg_battle_talk_context *talk;
    int (*flush)(void *context);
    void *context;
    cg_battle_enemy_store *enemies;
    const cg_battle_action_assassination_context *assassination;
} cg_battle_action_open_context;

/* Through pre-action talk, weapon checks and assassination; 1 ready, 0 skipped, -1 interrupted. */
int cg_battle_action_open(cg_battle_turn_order *order, size_t index,
                             const cg_battle_action_open_context *context);

typedef struct {
    int positions[11];
    size_t order_indices[10];
    size_t count;
    int credit_index;
} cg_battle_combination_members;

typedef struct {
    const cg_battle_action_context *action;
    int (*flush)(void *context);
    void *context;
    cg_battle_action_position_queue secondary;
    cg_battle_action_position_queue modifiers;
} cg_battle_combination_members_context;

int cg_battle_action_combination_members(const cg_battle_turn_order *order, size_t index, int target,
                                            const cg_battle_combination_members_context *context,
                                            cg_battle_combination_members *result);

typedef struct {
    const cg_battle_action_context *action;
    const cg_battle_enemy_command_context *enemy_commands;
    cg_battle_enemy_store *enemies;
    float *action_factor;
    int (*recalculate)(void *context, int character);
    void *context;
} cg_battle_action_secondary_context;

int cg_battle_action_promote_secondary(int character, const cg_battle_action_secondary_context *context,
                                          int *attacks);
int cg_battle_action_promote_order(const cg_battle_turn_order *order, size_t after, int character, int clear_target,
                                      cg_battle_turn_workspace *workspace,
                                      const cg_battle_action_secondary_context *context);
int cg_battle_action_combination_advance(const cg_battle_turn_order *order, size_t index, int finished,
                                            cg_battle_turn_workspace *workspace,
                                            const cg_battle_action_secondary_context *context, size_t *next);
int cg_battle_action_finish_secondary(const cg_battle_turn_order *order, size_t after, int character, int finished,
                                         cg_battle_turn_workspace *workspace,
                                         const cg_battle_action_secondary_context *context);

typedef struct {
    const cg_battle_action_context *action;
    cg_battle_enemy_store *enemies;
    const cg_battle_damage_context *damage;
    uint32_t current_time;
    int32_t maximum_hours;
    int (*expired)(void *context, int character);
    void *context;
} cg_battle_action_fever_context;

int cg_battle_action_fever(int position, int mode, const cg_battle_action_fever_context *context, int32_t *amount);
int cg_battle_action_riding_prepare(const cg_battle_action_fever_context *context,
                                       const cg_character_judge_execution_context *updates, int *duration_count);

typedef struct {
    const cg_battle_action_fever_context *fever;
    int (*appearance)(void *context, int character);
    void *context;
} cg_battle_action_treatment_context;

int cg_battle_action_treatment(int position, int enable, const cg_battle_action_treatment_context *context);

typedef struct {
    const cg_battle_action_treatment_context *treatment;
    const cg_battle_riding_cleanup_context *riding;
    int32_t *position_counts;
} cg_battle_action_end_context;

typedef struct {
    int riding_separated;
    int substitutes_expired;
    int treatments_disabled;
} cg_battle_action_end_result;

/* Final raw-roster pass, before event-2 talk and output flushing. */
int cg_battle_action_end(const cg_battle_action_end_context *context, cg_battle_action_end_result *result);

typedef struct {
    const cg_battle_action_context *action;
    cg_battle_output *deferred;
    cg_battle_action_position_queue updates;
    cg_battle_action_position_queue secondary;
    cg_battle_action_position_queue modifiers;
    const cg_battle_riding_cleanup_context *riding;
    const cg_battle_action_fever_context *fever;
    const int32_t *hit_counts;
    int32_t *position_counts;
    int charge_actor;
    int original_position;
    const cg_battle_ai_context *ai;
    const cg_battle_talk_context *talk;
    int (*flush)(void *context);
    void *context;
    const cg_battle_enemy_generation_access *guardians;
} cg_battle_action_finish_context;

typedef struct {
    int updates;
    int secondary_expired;
    int modifiers_expired;
    size_t secondary_processed;
    size_t modifiers_processed;
    int talk;
    int fever_calls;
    int riding_separated;
} cg_battle_action_finish_result;

/* Common output/effect/talk tail, before end-of-battle checks and secondary promotion. */
int cg_battle_action_finish(int character, int close_action, const cg_battle_action_finish_context *context,
                               cg_battle_action_finish_result *result);

typedef struct {
    const cg_battle_action_secondary_context *secondary;
    cg_battle_turn_workspace *workspace;
    const cg_battle_clear_side_context *clear_side;
    int (*flush)(void *context);
    void *context;
} cg_battle_action_close_context;

typedef struct {
    int stop;
    int promoted;
} cg_battle_action_close_result;

/* stop: 0 continue, 1 END, 2 cleared for the next wave. */
int cg_battle_action_close(const cg_battle_turn_order *order, size_t after, int character, int suppress_secondary,
                              const cg_battle_action_close_context *context, cg_battle_action_close_result *result);

#endif
