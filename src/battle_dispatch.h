#ifndef CG_BATTLE_DISPATCH_H
#define CG_BATTLE_DISPATCH_H

#include "battle_heal.h"
#include "battle_support.h"
#include "battle_position.h"
#include "battle_magic_execution.h"
#include "battle_loot.h"
#include "battle_physical.h"
#include "battle_turn.h"
#include "battle_action.h"

typedef struct {
    const cg_battle_physical_preparation_context *preparation;
    const cg_battle_skill_experience_context *experience;
    const cg_battle_physical_groups_context *groups;
    const cg_battle_physical_command_tail_context *tail;
    cg_battle_physical_preparation_result *prepared;
    cg_battle_turn_workspace *workspace;
    int counter_limit;
} cg_battle_dispatch_physical_context;

typedef struct {
    cg_battle_runtime *battle;
    const cg_battle_character_access *characters;
    const cg_battle_actor_access *actors;
    const cg_battle_heal_execution_context *heal;
    const cg_battle_support_context *support;
    cg_battle_output *output;
    float *action_factor;
    float *secondary_factor;
    int *charge_actor;
    int *close_action;
    const cg_battle_position_context *position;
    const cg_battle_magic_execution_context *magic;
    cg_battle_magic_command_result *magic_result;
    const cg_battle_steal_execution_context *steal;
    cg_battle_steal_command_result *steal_result;
    const cg_battle_dispatch_physical_context *physical;
    cg_battle_physical_command_attacks_result *physical_result;
    int rider_break_animation;
    const cg_battle_equipment_change_context *equipment_change;
    cg_battle_equipment_change_result *equipment_change_result;
    const cg_battle_escape_execution_context *escape;
    cg_battle_escape_execution_result *escape_result;
    const cg_battle_entry_context *pet_entry;
    const cg_battle_exit_context *pet_exit;
    cg_battle_pet_change_result *pet_change_result;
    const cg_battle_item_command_context *item;
    int (*guard_message)(void *context, int battle, int character, int position);
    void *guard_context;
    const cg_battle_direct_death_context *direct_death;
    cg_battle_direct_death_result *direct_death_result;
    int32_t *chance_scratch;
    cg_battle_chance_result *chance_result;
    const cg_battle_aid_context *aid;
    cg_battle_aid_result *aid_result;
    const cg_battle_aid_context *surgery;
    cg_battle_aid_result *surgery_result;
    const cg_battle_instant_context *instant;
    int32_t *instant_scratch;
    cg_battle_instant_result *instant_result;
    const cg_battle_extort_context *extort;
    cg_battle_extort_result *extort_result;
    cg_battle_enemy_store *mark_enemies;
    int32_t *mark_scratch;
    cg_battle_chance_result *mark_result;
    cg_battle_enemy_store *modifier_enemies;
    int32_t *modifier_scratch;
    const cg_battle_status_skill_context *status_skill;
    int32_t *status_option_scratch;
    int32_t *status_resistance_scratch;
    const cg_battle_cure_context *cure;
    const cg_battle_revive_context *revive;
    int32_t *field_scratch;
    const cg_battle_reverse_context *reverse;
    int32_t *reverse_scratch;
    cg_battle_enemy_store *percent_enemies;
    int32_t *percent_scratch;
    const cg_battle_magic_attack_calculation_context *magic_attack_formula;
    cg_battle_magic_attack_command_result *magic_attack_result;
    const cg_battle_forced_death_context *forced_death;
    const cg_battle_sabotage_command_context *sabotage;
    const cg_battle_sacrifice_context *sacrifice;
    const cg_battle_sacrifice_damage_context *sacrifice_damage;
    const cg_battle_summon_context *summon;
    const cg_battle_sacrifice_damage_context *direct_damage;
    const cg_battle_random_effect_context *random_effect;
    const cg_battle_clear_side_context *clear_side;
    const cg_battle_guardian_appearance_context *guardian_appearance;
    const cg_battle_action_treatment_context *treatment;
    int32_t *treatment_hits;
    const cg_battle_substitute_context *substitute;
    const cg_battle_riding_cleanup_context *riding;
    const cg_battle_riding_mount_context *mount;
    const cg_battle_erosion_context *erosion;
    const cg_battle_banish_context *banish;
    const cg_battle_target_context *item_targets;
} cg_battle_dispatch_context;

enum {
    CG_BATTLE_DISPATCH_UNIMPLEMENTED = -2,
    CG_BATTLE_DISPATCH_INVALID = -1,
    CG_BATTLE_DISPATCH_SKIPPED = 0,
    CG_BATTLE_DISPATCH_EXECUTED = 1
};

/* Reconstructed branches of 0x1402ee690, after turn/action preparation. */
int cg_battle_dispatch_action(int position, const cg_battle_dispatch_context *context);
int cg_battle_dispatch_character(int character, int position, const cg_battle_dispatch_context *context);
/* Action 3000 shares the turn's 20-position hit-count array. */
int cg_battle_dispatch_bind_treatment(cg_battle_dispatch_context *context,
                                         const cg_battle_action_treatment_context *treatment,
                                         int32_t hit_counts[20]);

typedef struct {
    const cg_battle_physical_header_context *header;
    const cg_battle_combination_members_context *members;
    const cg_battle_combination_execution_context *execution;
    const cg_battle_action_secondary_context *secondary;
    const cg_battle_action_fever_context *fever;
    cg_battle_turn_workspace *workspace;
} cg_battle_dispatch_combination_context;

typedef struct {
    cg_battle_combination_members members;
    cg_battle_combination_execution_result execution;
    int target;
    int retry;
    size_t next_index;
    int suppress_secondary;
} cg_battle_dispatch_combination_result;

/* Returns 2 for ordinary-attack retry, 1 executed, 0 skipped, -1 interrupted. */
int cg_battle_dispatch_combination(const cg_battle_turn_order *order, size_t index, int target,
                                      const cg_battle_dispatch_combination_context *context,
                                      cg_battle_dispatch_combination_result *result);
int cg_battle_dispatch_bind_sabotage_counter(cg_battle_physical_counter_execution_context *counter,
                                                cg_battle_sabotage_command_context *sabotage);

typedef struct {
    int character;
    int action;
    int target;
    int tech;
} cg_battle_dispatch_queued_action;

int cg_battle_dispatch_queued(const cg_battle_dispatch_queued_action *action,
                                const cg_battle_dispatch_context *context);
int cg_battle_dispatch_queue(const cg_battle_dispatch_queued_action *actions, size_t capacity,
                                int *count, const cg_battle_dispatch_context *context, size_t *processed);
/* Ordinary turn action after secondary-factor preparation; action 11's
   combination sequence belongs to its separate turn-driver branch. */
int cg_battle_dispatch_turn_action(int character, int position, const cg_battle_dispatch_context *context,
                                    const cg_battle_dispatch_queued_action *actions, size_t capacity,
                                    int *count, size_t *processed);
/* Prepared order entry, including action 11; returns 2 when the driver must retry this entry. */
int cg_battle_dispatch_order_action(const cg_battle_turn_order *order, size_t index,
                                      const cg_battle_dispatch_context *context,
                                      const cg_battle_dispatch_combination_context *combination,
                                      cg_battle_dispatch_combination_result *combined,
                                      const cg_battle_dispatch_queued_action *actions, size_t capacity,
                                      int *count, size_t *processed);

typedef struct {
    const cg_battle_action_open_context *open;
    const cg_battle_dispatch_context *dispatch;
    const cg_battle_dispatch_combination_context *combination;
    const cg_battle_action_finish_context *finish;
    const cg_battle_action_close_context *close;
    int32_t *hit_counts;
    const cg_battle_dispatch_queued_action *queued;
    size_t queued_capacity;
    int *queued_count;
} cg_battle_dispatch_step_context;

typedef struct {
    int dispatched;
    int retry;
    size_t next_index;
    size_t queued_processed;
    cg_battle_dispatch_combination_result combination;
    cg_battle_action_finish_result finish;
    cg_battle_action_close_result close;
} cg_battle_dispatch_step_result;

/* 0 skipped, 1 finished, 2 retry this entry; negative dispatcher status on interruption. */
int cg_battle_dispatch_step(cg_battle_turn_order *order, size_t index,
                               const cg_battle_dispatch_step_context *context, cg_battle_dispatch_step_result *result);

typedef struct {
    size_t attempts;
    size_t completed;
    size_t skipped;
    size_t retries;
    size_t next_index;
    int stop;
    cg_battle_dispatch_step_result last;
} cg_battle_dispatch_order_result;

/* Prepared/sorted action loop only; turn preparation and final roster processing remain outside. */
int cg_battle_dispatch_order(cg_battle_turn_order *order, const cg_battle_dispatch_step_context *context,
                                cg_battle_dispatch_order_result *result);

typedef struct {
    const cg_battle_action_end_context *end;
    const cg_battle_ai_context *ai;
    const cg_battle_talk_context *talk;
    const cg_battle_runtime_context *runtime;
    cg_battle_output *transcript;
    int (*flush)(void *context);
    void *flush_context;
    int (*deliver)(void *context, int character, const char *text);
    void *deliver_context;
} cg_battle_dispatch_finalize_context;

typedef struct {
    cg_battle_action_end_result end;
    int talk;
    size_t recipients;
    size_t watchers;
} cg_battle_dispatch_finalize_result;

int cg_battle_dispatch_finalize(const cg_battle_turn_order *order,
                                   const cg_battle_dispatch_finalize_context *context,
                                   cg_battle_dispatch_finalize_result *result);

int cg_battle_dispatch_bind_output(cg_battle_output_flush_context *storage,
                                      cg_battle_action_open_context *open, cg_battle_action_finish_context *finish,
                                      cg_battle_action_close_context *close, cg_battle_dispatch_finalize_context *finalize,
                                      cg_battle_combination_members_context *members);

typedef struct {
    const cg_battle_guild_context *guild;
    const cg_battle_enemy_generation_access *generation;
    const cg_battle_guild_source_context *source;
    const cg_battle_enemy_command_context *commands;
} cg_battle_dispatch_guardian_context;

typedef struct {
    const cg_battle_turn_context *collection;
    const cg_battle_dispatch_step_context *step;
    const cg_battle_dispatch_finalize_context *finalize;
    int override_mode;
    int mode_chance;
    const cg_battle_dispatch_guardian_context *guardians;
    const cg_character_judge_execution_context *riding_experience;
} cg_battle_dispatch_turn_context;

typedef struct {
    int opening_talk;
    int guardians;
    int riding_duration;
    int riding_experience;
    int updates;
    cg_battle_dispatch_order_result order;
    cg_battle_dispatch_finalize_result finalize;
} cg_battle_dispatch_turn_result;

int cg_battle_dispatch_turn(cg_battle_turn_order *order, const cg_battle_dispatch_turn_context *context,
                               cg_battle_dispatch_turn_result *result);

typedef struct cg_battle_dispatch_execution_context {
    const cg_battle_dispatch_turn_context *turn;
    cg_battle_turn_order *order;
    cg_battle_dispatch_turn_result *result;
    cg_battle_action_fever_context *fever;
    cg_battle_skill_experience_context *experience;
    uint32_t current_time;
    /* Keeps borrowed AI clocks current when the outer execution context is copied. */
    uint32_t *time_mirror;
} cg_battle_dispatch_execution_context;

int cg_battle_dispatch_set_time(cg_battle_dispatch_execution_context *context, uint32_t current_time);
int cg_battle_dispatch_bind_ai_clock(cg_battle_dispatch_execution_context *context, cg_battle_ai_context *ai);

/* cg_battle_runtime_context.execute adapter; context owns the per-battle storage. */
int cg_battle_dispatch_execute(void *context, int battle);

#endif
