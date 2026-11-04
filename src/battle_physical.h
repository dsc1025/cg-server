#ifndef CG_BATTLE_PHYSICAL_H
#define CG_BATTLE_PHYSICAL_H

#include "battle_enemy.h"
#include "battle_tribe.h"
#include "battle_settlement.h"
#include "battle_equipment.h"
#include "experience_data.h"

typedef struct cg_battle_experience_execution_context cg_battle_experience_execution_context;
typedef struct cg_battle_gold_finish_context cg_battle_gold_finish_context;

typedef struct {
    cg_battle_runtime *battle;
    const cg_battle_target_context *targets;
    const cg_battle_skill_context *skills;
    const cg_battle_ai_context *ai;
    cg_battle_enemy_store *enemies;
    cg_item_pool *items;
} cg_battle_physical_actor_context;

typedef struct {
    int pet;
    int rider;
    int positions[41];
    int count;
    int valid_targets;
    int32_t hp_before;
} cg_battle_riding_attack_preparation;

/* e31a0 action 2508 target/dice phase, excluding Lua target filtering.
   Skill 263 also writes the pet's temporary attack value. */
int cg_battle_physical_riding_prepare(int position, const cg_battle_physical_actor_context *context,
                                          float *action_factor,
                                          cg_battle_riding_attack_preparation *result);
/* e31a0 header and saved HP after successful target preparation. Payment and
   the combined-reflection/separation tail follow after the target loop. */
int cg_battle_physical_riding_start(int position, int animation,
                                        const cg_battle_physical_actor_context *context,
                                        cg_battle_output *output, float *action_factor,
                                        cg_battle_riding_attack_preparation *result);

typedef struct {
    uint32_t flags;
    int32_t display_damage;
    int reflected;
    int wake;
    int aftermath;
    int critical_injury;
} cg_battle_riding_hit_classification;

/* e31a0 after d47d0 and d1db0; death/injury/status additions follow. */
int cg_battle_physical_riding_classify(int outcome, int defender_skill, int type_comparison,
                                          int32_t effect, int32_t damage,
                                          cg_battle_riding_hit_classification *result);

int cg_battle_physical_escape_rate(int position, const cg_battle_physical_actor_context *context, int32_t *rate);
typedef struct {
    int character;
    int32_t attempts;
    int32_t rate;
    int draw;
    int success;
    int forced;
} cg_battle_escape_attempt_result;

/* Returns 1 rolled/automatic/forced, -1 invalid. */
int cg_battle_physical_escape_attempt(int position, const cg_battle_physical_actor_context *context,
                                        cg_battle_output *output, cg_battle_escape_attempt_result *result);

typedef struct {
    const cg_battle_physical_actor_context *actors;
    const cg_battle_escape_item_context *items;
    cg_battle_output *output;
    int (*skill_message)(void *context, int character, const cg_battle_escape_skill_result *skill);
    void *context;
} cg_battle_escape_decision_context;

typedef struct {
    cg_battle_escape_attempt_result attempt;
    cg_battle_escape_item_result item;
    cg_battle_escape_skill_result skill;
    int character;
    int skill_draw;
    int code;
    int finished;
} cg_battle_escape_decision_result;

/* Code 3 remains distinct until escape settlement. */
int cg_battle_physical_escape_decide(int position, const cg_battle_escape_decision_context *context,
                                    cg_battle_escape_decision_result *result);

typedef struct {
    const cg_battle_escape_decision_context *decision;
    const cg_battle_exit_context *exit;
    const cg_battle_skill_experience_context *experience;
    const cg_battle_fame_context *fame;
    const cg_character_party_leave_context *party;
    int (*message)(void *context, int battle, int character, int success, int32_t rate);
    int (*score_updated)(void *context, const cg_battle_duel_update *score);
    void *context;
    int maximum_enemy_items;
} cg_battle_escape_execution_context;

typedef struct {
    cg_battle_escape_decision_result decision;
    cg_battle_exit_result pet;
    cg_battle_exit_result player;
    cg_battle_duel_escape_result duel;
    cg_battle_duel_update score;
    int score_notify;
    int code;
    int finished;
} cg_battle_escape_execution_result;

int cg_battle_physical_escape_execute(int position, const cg_battle_escape_execution_context *context,
                                        cg_battle_escape_execution_result *result);

typedef struct {
    int target;
    int32_t before;
    int32_t after;
    int32_t amount;
} cg_battle_fp_hit_result;

int cg_battle_physical_fp_apply(int target, int32_t amount,
                                const cg_battle_physical_actor_context *context, cg_battle_fp_hit_result *result);

typedef struct {
    int target;
    int32_t before;
    int32_t after;
    int32_t amount;
} cg_battle_experience_hit_result;

int cg_battle_physical_experience_apply(int target, int32_t rate,
                                        const cg_battle_physical_actor_context *context,
                                        cg_battle_experience_hit_result *result);
int cg_battle_physical_experience_wake(cg_battle_entry *entry, uint32_t *flags);
int cg_battle_physical_experience_flags(int cover_position, int type_state, int32_t level_experience,
                                        uint32_t *flags);

/* d50d0 entry gates before calculation. The native dead predicate reads data
   flag bit 0; HP alone is not this gate. Returns 1 allowed, 0 skipped, -1 invalid. */
int cg_battle_physical_attack_allowed(int position, int target_position,
                                        const cg_battle_physical_actor_context *context,
                                        int *attacker, int *defender);
/* c7c60 weather display. flags is the weather type's native property byte.
   base is the persistent 991550 value; mode 2 changes display only. */
int cg_battle_physical_weather_display(int weather, uint32_t flags, int mode,
                                        int32_t *base, int32_t *display);

typedef struct {
    const cg_battle_physical_actor_context *actors;
    cg_battle_output *output;
    const int *weather;
    int32_t *weather_base;
    int mode;
    int (*weather_flags)(void *context, int weather, uint32_t *flags);
    void *context;
} cg_battle_physical_header_context;

int cg_battle_physical_weather_resolve(int weapon, const cg_battle_physical_header_context *context,
                                        int *weather);

/* c7c60 target gate, persistent weather state and header. Retargeting is only
   a gate and does not replace target_position. Returns native 100, the target
   position for format-4's early return, or -1 invalid/unavailable. */
int cg_battle_physical_header(int position, int target_position, int format,
                                const cg_battle_physical_header_context *context);

typedef struct {
    const cg_battle_physical_actor_context *actors;
    const cg_battle_dummy_context *dummy;
} cg_battle_physical_gate_context;

/* Concrete barrier, guard and dummy callbacks. storage and borrowed contexts
   must remain valid while gates is used; physical_apply handles HP sync. */
int cg_battle_physical_bind_gates(const cg_battle_physical_actor_context *actors,
                                    const cg_battle_dummy_context *dummy,
                                    cg_battle_physical_gate_context *storage, cg_battle_hit_context *gates);

typedef struct {
    cg_battle_strike_actor actor;
    cg_battle_effects effects;
} cg_battle_physical_actor;

typedef struct {
    int actor;
    int target;
    int32_t rate;
    int draw;
    int against_steal;
} cg_battle_physical_counter_trigger_result;

/* e5020 through its post-roll 0x80 gate, without Lua rate overrides.
   Returns 1 triggered, 0 rejected, -1 invalid/interrupted; no attack is run. */
int cg_battle_physical_counter_trigger(int position, int target_position,
                                        const cg_battle_physical_actor_context *context,
                                        cg_battle_physical_counter_trigger_result *result);

typedef struct {
    int actor;
    int target;
    int action;
    int changed;
    int32_t attack_bonus;
    int32_t critical_bonus;
    int32_t accuracy_bonus;
    int32_t factor_percent;
} cg_battle_physical_counter_override;

/* e5020 temporary fields around strike calculation. The target's defense
   bonus remains zero after restore, matching the native assignment. */
int cg_battle_physical_counter_prepare(int actor, int target,
                                        const cg_battle_physical_actor_context *context,
                                        float *damage_factor, int *weather,
                                        cg_battle_physical_counter_override *saved);
int cg_battle_physical_counter_restore(const cg_battle_physical_counter_override *saved,
                                        const cg_battle_physical_actor_context *context,
                                        float *damage_factor, int32_t *damage);

typedef struct {
    const cg_battle_physical_actor_context *actors;
    cg_battle_physical_actor *storage;
} cg_battle_physical_cover_read_context;

typedef struct {
    const cg_battle_physical_actor_context *actors;
    const cg_battle_strike_context *strike;
    const cg_battle_tribe_context *tribes;
    const cg_battle_cover_context *cover;
    int32_t *position_values;
    float loyalty_job_rate;
    float *damage_factor;
    int *weather;
    float *secondary_factor;
    int32_t *dodge_rate;
} cg_battle_physical_calculation_context;

typedef struct {
    const cg_battle_physical_calculation_context *calculation;
    const cg_battle_equipment_flag_context *equipment;
    const cg_battle_equipment_attack_count_context *attack_count;
    int32_t *scratch;
    int combo_pet_mode;
    const int *combo_pet_bases;
    size_t combo_pet_base_count;
    const cg_battle_experience_execution_context *experience_hit;
    const cg_battle_gold_finish_context *gold_hit;
} cg_battle_physical_preparation_context;

typedef struct {
    int *positions;
    int format;
    int finished;
    int rejected;
} cg_battle_physical_preparation_result;

int cg_battle_physical_command_charge(int character, int position, int target, int32_t source_job,
                                        const cg_battle_physical_actor_context *actors,
                                        const cg_battle_skill_experience_context *experience,
                                        const cg_battle_fame_context *fame, int *started, int *fame_accepted);

/* c5350 preparation dispatcher. Caller binds at least 41 target slots and
   seeds positions/format. Returns the
   native command-group count (0..40), -1 rejected/invalid/interrupted.
   rejected distinguishes a native skill gate from an adapter interruption.
   Lua target edits are excluded. */
int cg_battle_physical_prepare(int position, int count,
                                const cg_battle_physical_preparation_context *context,
                                cg_battle_physical_preparation_result *result);
int cg_battle_physical_normal_prepare(int character, int position,
                                        const cg_battle_physical_preparation_context *context,
                                        cg_battle_physical_preparation_result *result);

/* c5350 action-24 preparation, excluding Lua target edits. The native result
   is one command group, independent of the generated target-list length.
   Returns 1 prepared, -1 invalid/interrupted; prior random/state changes remain. */
int cg_battle_physical_combo_prepare(int position, int target, int count,
                                    const cg_battle_physical_preparation_context *context,
                                    cg_battle_physical_preparation_result *result);
/* c5350 DD/weather skill branches, including 2506/4002 weather-6 MIN/MAX.
   Returns 1 prepared,
   -1 invalid/interrupted, -2 other action; Lua target edits are excluded. */
int cg_battle_physical_skill_prepare(int position, int target,
                                    const cg_battle_physical_preparation_context *context,
                                    cg_battle_physical_preparation_result *result);
/* c5350 action 16: player level gate, raw MD/default parity, target generation
   and spread before DD. Weather changes only the output format here. */
int cg_battle_physical_multihit_prepare(int position, int target, int count,
                                        const cg_battle_physical_preparation_context *context,
                                        cg_battle_physical_preparation_result *result);
int cg_battle_physical_sweep_prepare(int position, int target,
                                    const cg_battle_physical_preparation_context *context,
                                    cg_battle_physical_preparation_result *result);

typedef struct {
    cg_battle_physical_actor attacker;
    cg_battle_physical_actor original;
    cg_battle_physical_actor covered;
    cg_battle_strike_result strike;
} cg_battle_physical_calculation_result;

int cg_battle_physical_combination_calculate(int attacker, int defender,
                                               const cg_battle_physical_calculation_context *context,
                                               cg_battle_physical_calculation_result *result);

typedef struct {
    cg_battle_hit_actor attacker;
    cg_battle_hit_actor defender;
    cg_battle_combination_hit_result hit;
} cg_battle_physical_combination_hit_result;

int cg_battle_physical_combination_hp(cg_battle_physical_calculation_result *calculated,
                                         int members, float member_rate, int last,
                                         cg_battle_combination_hit_state *state,
                                         const cg_battle_physical_actor_context *actors,
                                         const cg_battle_hit_context *gates,
                                         cg_battle_physical_combination_hit_result *result);
int cg_battle_physical_combination_status(cg_battle_physical_calculation_result *calculated,
                                             cg_battle_physical_combination_hit_result *hit, int last,
                                             cg_battle_combination_hit_state *state,
                                             const cg_battle_physical_calculation_context *calculation,
                                             const cg_battle_injury_context *injury, uint32_t *flags);

int cg_battle_physical_gold_apply(const cg_battle_physical_calculation_result *calculated,
                                    const cg_battle_physical_actor_context *actors,
                                    const cg_battle_hit_context *gates, cg_battle_gold_hit_result *result,
                                    int *blocked);
int cg_battle_physical_gold_status(int action, cg_battle_entry *entry, int wake,
                                    uint32_t *flags, int *code);

typedef struct {
    uint32_t flags;
    int32_t display_amount;
    int wake;
    int aftermath;
} cg_battle_gold_classification;

int cg_battle_physical_gold_classify(int outcome, int cover_position, int defender_skill,
                                    int blocked, int resource_applied, int type_state, int32_t damage,
                                    cg_battle_gold_classification *result);

typedef struct {
    const cg_battle_physical_calculation_context *calculation;
    const cg_battle_hit_context *gates;
    const cg_battle_gold_hit_notifications *notifications;
} cg_battle_gold_execution_context;

typedef struct {
    cg_battle_physical_calculation_result calculated;
    cg_battle_gold_hit_result resource;
    cg_battle_gold_classification classification;
    int blocked;
    int applied;
    int code;
    int performed;
    int finished;
} cg_battle_gold_execution_result;

int cg_battle_physical_gold_execute_resource(int position, int target,
                                            const cg_battle_gold_execution_context *context,
                                            cg_battle_gold_execution_result *result);

/* e5020 strike phase after counter_trigger succeeds. No cover, pet-loyalty or
   ordinary target-count update; result storage must remain fixed for HP/output. */
int cg_battle_physical_counter_calculate(const cg_battle_physical_counter_trigger_result *trigger,
                                            const cg_battle_physical_calculation_context *context,
                                            float *damage_factor, int *weather,
                                            cg_battle_physical_calculation_result *result);
/* 2e3b20 collateral calculation; dodge_rate is the preceding global snapshot.
   No normal position count, cover, loyalty or forced-damage adjustment. */
int cg_battle_physical_collateral_calculate(int attacker, int defender, int32_t dodge_rate,
                                            const cg_battle_physical_calculation_context *context,
                                            cg_battle_physical_calculation_result *result);
/* 2e1d50 source count and self-cover selection. A cover already in the hit
   history, or an empty history, falls back to self. Returns 1 resolved, -1
   invalid/interrupted; cover_position -1 denotes self. */
int cg_battle_physical_self_target(int position, const int *history, int count,
                                    const cg_battle_physical_calculation_context *context,
                                    int *cover_position, int *defender);
int cg_battle_physical_experience_target(int position, int target,
                                        const cg_battle_physical_calculation_context *context,
                                        int *cover_position, int *defender);
int cg_battle_physical_experience_damage(int position, int target,
                                        const cg_battle_physical_calculation_context *context,
                                        cg_battle_experience_hit_result *result, int *cover_position);

struct cg_battle_experience_execution_context {
    const cg_battle_physical_calculation_context *calculation;
    const cg_experience_table *levels;
    int use_custom_levels;
    int maximum_level;
    int (*notify)(void *context, int battle, const cg_battle_experience_hit_result *result);
    void *context;
};

typedef struct {
    cg_battle_experience_hit_result resource;
    uint32_t flags;
    int cover_position;
    int level_experience;
    int performed;
    int finished;
} cg_battle_experience_execution_result;

int cg_battle_physical_experience_execute_hit(int position, int target,
                                            const cg_battle_experience_execution_context *context,
                                            cg_battle_experience_execution_result *result);

typedef struct {
    cg_battle_hit_actor attacker;
    cg_battle_hit_actor defender;
    cg_battle_physical_resolution resolution;
    int32_t dodge_rate;
    int32_t damage;
    int32_t flags;
    int hit_result;
    cg_battle_entry *original_status_entry;
} cg_battle_physical_hit_result;

typedef struct {
    cg_battle_fp_hit_result resource;
    uint32_t effect;
    int applied;
} cg_battle_fp_effect_result;

int cg_battle_physical_fp_amount(const cg_battle_physical_calculation_result *calculated,
                                    const cg_battle_physical_calculation_context *context, int32_t *amount);
int cg_battle_physical_fp_effect(cg_battle_physical_calculation_result *calculated, int32_t amount,
                                    const cg_battle_physical_actor_context *context,
                                    const cg_battle_hit_context *gates, cg_battle_fp_effect_result *result);

typedef struct {
    cg_battle_physical_calculation_result calculated;
    cg_battle_fp_effect_result resource;
    cg_battle_physical_hit_result hit;
    uint32_t flags;
    int code;
    int performed;
    int finished;
} cg_battle_fp_execution_result;

int cg_battle_physical_fp_execute_resource(int position, int target_position,
                                            const cg_battle_physical_calculation_context *calculation,
                                            const cg_battle_hit_context *gates, cg_battle_fp_execution_result *result);

/* Action 80 HP phase, including no-HP branches. Message, status and death
   phases are separate. Returns 1 handled, -1 invalid/interrupted. */
int cg_battle_physical_life_drain_hp(cg_battle_physical_calculation_result *calculated,
                                            const cg_battle_physical_actor_context *context,
                                            const cg_battle_hit_context *gates,
                                            cg_battle_physical_hit_result *result, int32_t *recovered);
int cg_battle_physical_life_drain_flags(const cg_battle_physical_calculation_result *calculated,
                                        const cg_battle_physical_calculation_context *context, uint32_t *flags);
/* flags retains the preceding life_drain_flags equipment bits. */
int cg_battle_physical_life_drain_status(const cg_battle_physical_calculation_result *calculated,
                                        cg_battle_physical_hit_result *hit,
                                        const cg_battle_physical_actor_context *context,
                                        const cg_battle_injury_context *injury, uint32_t *flags, int *code);

/* 2e3b20 HP phase, before the attack message. HP reflection is synchronized,
   but subsequent collateral handling still refers to the original defender. */
int cg_battle_physical_collateral_apply(cg_battle_physical_calculation_result *calculated,
                                        const cg_battle_physical_actor_context *context,
                                        const cg_battle_hit_context *gates, const cg_battle_injury_context *injury,
                                        cg_battle_physical_hit_result *result);
/* Critical injury after the collateral message; does not wake sleep. */
int cg_battle_physical_collateral_injury(cg_battle_physical_hit_result *hit);

/* e5020 HP/critical-injury phase: mode 1 calls d47d0 even on a miss, without
   dummy, sleep-wake or normal attack counters. Reflected critical injury uses
   the counter actor as both victim and injury source, matching the native call.
   Returns 1 processed, 0 outcome-2 early exit, -1 invalid/interrupted. */
int cg_battle_physical_counter_apply(cg_battle_physical_calculation_result *calculated,
                                        const cg_battle_physical_actor_context *context,
                                        const cg_battle_hit_context *gates,
                                        const cg_battle_injury_context *injury,
                                        cg_battle_physical_hit_result *result);
/* e5020 packet classification, including equipment tribe bits on misses.
   Returns 1 classified, 0 outcome-2 exit, -1 invalid. */
int cg_battle_physical_counter_flags(const cg_battle_physical_calculation_result *calculated,
                                        const cg_battle_physical_hit_result *hit,
                                        const cg_battle_physical_calculation_context *context, uint32_t *flags);
/* e5020 kill fame, severe selection and counter-specific death preparation.
   The counter actor remains the source even when reflection kills it. A severe
   override updates hit_result for the later native roster marker. */
int cg_battle_physical_counter_settle(cg_battle_physical_hit_result *hit, uint32_t display_flags,
                                        const cg_battle_physical_actor_context *actors,
                                        const cg_battle_death_resolution_context *death,
                                        const cg_battle_magic_death_notifications *notifications,
                                        cg_battle_physical_death_result *result);

typedef struct {
    const cg_battle_equipment_wear_context *wear;
    const cg_battle_equipment_floor_context *floors;
    const cg_battle_equipment_wear_output_context *hints;
    const cg_battle_equipment_protection_context *protection;
    const cg_battle_equipment_flag_context *types;
    const cg_battle_equipment_aftermath_context *aftermath;
} cg_battle_physical_equipment_context;

typedef struct {
    uint32_t flags;
    cg_battle_equipment_wear_scan scans[2];
    size_t count;
    cg_battle_equipment_restore_result restored;
    cg_battle_equipment_flag_result durability;
} cg_battle_physical_equipment_result;

int cg_battle_physical_combination_output(int position, uint32_t flags,
                                             const cg_battle_physical_combination_hit_result *hit,
                                             const cg_battle_physical_actor_context *actors,
                                             const cg_battle_physical_equipment_context *equipment,
                                             cg_battle_output *output,
                                             cg_battle_physical_equipment_result *restored,
                                             cg_battle_equipment_aftermath_result *aftermath);

typedef struct {
    const cg_battle_physical_calculation_context *calculation;
    const cg_battle_hit_context *gates;
    const cg_battle_injury_context *injury;
    const cg_battle_death_resolution_context *death;
    const cg_battle_magic_death_notifications *notifications;
    const cg_battle_physical_equipment_context *equipment;
    cg_battle_output *output;
    float *damage_factor;
    int *weather;
    int messages_enabled;
    int (*message_prepare)(void *context, const cg_battle_physical_counter_trigger_result *trigger,
                            const cg_battle_physical_hit_result *hit, char *text, size_t capacity);
    int (*broadcast)(void *context, int battle, const char *text);
    void *context;
} cg_battle_physical_counter_execution_context;

typedef struct {
    cg_battle_physical_counter_trigger_result trigger;
    cg_battle_physical_calculation_result calculated;
    cg_battle_physical_hit_result hit;
    cg_battle_physical_death_result death;
    cg_battle_physical_equipment_result equipment;
    cg_battle_equipment_aftermath_result aftermath;
    char message[512];
    int performed;
    int finished;
} cg_battle_physical_counter_execution_result;

/* e5020 sequence. Returns 1 for another counter opportunity, 0 for rejection/
   target death, -1 invalid/interrupted. Result storage must remain fixed. */
int cg_battle_physical_counter_execute(int position, int target_position,
                                        const cg_battle_physical_counter_execution_context *context,
                                        cg_battle_physical_counter_execution_result *result);
/* Steal counter callback; context is the counter execution context above. */
int cg_battle_physical_counter_callback(void *context, int position, int target_position);
/* 2ee690 ordinary physical-command tail, before e5020's own trigger gates.
   weather_flags is the current weather type's property mask. */
int cg_battle_physical_command_counter_allowed(int action, int weather, uint32_t weather_flags);

typedef struct {
    cg_battle_physical_counter_execution_result last;
    int position;
    int attempts;
    int continuations;
    int finished;
} cg_battle_physical_command_counter_result;

/* 2ee690 ordinary command's counter loop. target_position is the mutable last
   target-list entry; successful continuations exchange it with result.position.
   limit is native 924214. Returns 1 completed, -1 invalid/interrupted. */
int cg_battle_physical_command_counters(int position, int *target_position, int limit,
                                        const cg_battle_physical_header_context *header,
                                        const cg_battle_physical_counter_execution_context *counter,
                                        cg_battle_physical_command_counter_result *result);
/* Binds concrete counter execution without replacing the optional attack's
   callback context. Both configurations must reference the same battle/state. */
int cg_battle_physical_bind_steal_counter(cg_battle_physical_counter_execution_context *counter,
                                            cg_battle_steal_execution_context *steal);
int cg_battle_physical_bind_extort_counter(cg_battle_physical_counter_execution_context *counter,
                                            cg_battle_extort_context *extort);

/* e5020 equipment phases around the attack fragment. Reflection keeps the
   counter actor as source; durability flags are ORed rather than added. */
int cg_battle_physical_counter_equipment_restore(const cg_battle_physical_hit_result *hit,
                                                const cg_battle_physical_death_result *death,
                                                const cg_battle_physical_actor_context *actors,
                                                const cg_battle_physical_equipment_context *equipment,
                                                cg_battle_physical_equipment_result *result);
int cg_battle_physical_counter_equipment_aftermath(const cg_battle_physical_hit_result *hit,
                                                    const cg_battle_physical_death_result *death,
                                                    const cg_battle_physical_actor_context *actors,
                                                    const cg_battle_physical_equipment_context *equipment,
                                                    cg_battle_equipment_aftermath_result *result);

typedef struct {
    int32_t chance;
    int32_t duration;
    int32_t trigger_rate;
    int32_t parameter;
} cg_battle_physical_provoke_options;

typedef struct {
    int ailment;
    int32_t chance;
    int32_t duration;
} cg_battle_physical_status_options;

typedef struct {
    int parse_status;
    int32_t ailment;
    int32_t chance;
    int32_t rate;
    int32_t damage_bonus;
} cg_battle_physical_projectile_options;

typedef struct {
    int status;
    int applied;
    int preserve_sleep;
} cg_battle_physical_projectile_result;

/* d50d0 projectile phase after strike/forced-damage calculation and before HP.
   Strike damage supplies the duration argument before the item bonus is added;
   cached effects are refreshed before the later HP phase.
   Returns 1 processed, 0 other attack, -1 invalid/interrupted. */
int cg_battle_physical_projectile_prepare(cg_battle_physical_calculation_result *calculated,
                                            const cg_enemy_ai_table *tactics,
                                            const cg_battle_physical_actor_context *actors,
                                            const cg_battle_status_application_context *application,
                                            int32_t *scratch, cg_battle_physical_projectile_result *result);

/* d50d0 reads item string 3. A one-byte string skips option parsing, while
   an empty string still enters the native parsing branch. Invalid item IDs
   use empty text and the native field-getter fallback -1. */
int cg_battle_physical_projectile_options_read(cg_item_pool *items, int item,
                                                cg_battle_physical_projectile_options *options);

/* d50d0 action 74/32 SR/CH/MD/SK options, after hit/target eligibility.
   ailment -1 means no selected status. scratch is retained by malformed SR/CH.
   packet_flags includes the critical bit used by skill 1003. */
int cg_battle_physical_status_options_read(int attacker, int weather, uint32_t packet_flags,
                                            const cg_battle_physical_actor_context *context,
                                            int32_t *scratch, cg_battle_physical_status_options *options);
/* d50d0 action 74/32 living-target status block, after death settlement. target and
   effects_entry are resolved separately from HP/cover, as in the native caller.
   Returns 1 inflicted, 0 ineligible/rejected, -1 invalid/interrupted. */
int cg_battle_physical_status_attack(int target, cg_battle_entry *effects_entry,
                                        cg_battle_physical_hit_result *hit, int weather,
                                        const cg_enemy_ai_table *tactics,
                                        const cg_battle_physical_actor_context *actors,
                                        const cg_battle_status_application_context *application,
                                        int32_t *scratch, uint32_t *packet_flags);

/* Resolves weapon metadata, concrete stats and the current roster effects.
   out must remain at the same address through damage/cover processing.
   Returns 1 read, 0 invalid; no character state is changed. */
int cg_battle_physical_actor_read(int number, const cg_battle_physical_actor_context *context,
                                    cg_battle_physical_actor *out);
/* Adapter for strike_cover_context.read; storage must outlive the strike. */
int cg_battle_physical_cover_read(void *context, int number, cg_battle_strike_actor *out);
/* d3cd0 consumes flag 0x80 and records cover in the original defender's 0x810.
   Writes only those actor fields, retaining other current state. */
int cg_battle_physical_strike_write(const cg_battle_strike_actor *actor,
                                    const cg_battle_physical_actor_context *context);
/* Concrete d3cd0 calculation/state phase and native 2e0c10 damage adjustment.
   position_values has twenty entries;
   result must remain at the same address until HP/death/output processing ends.
   cover_position -2 disables cover. Returns 1 calculated, -1 interrupted;
   earlier counters/loyalty/state/random changes remain on interruption. */
int cg_battle_physical_calculate(int attacker, int defender, int mode, int32_t damage, int cover_position,
                                    const cg_battle_physical_calculation_context *context,
                                    cg_battle_physical_calculation_result *result);
int cg_battle_physical_pierce_calculate(int attacker, int defender,
                                        const cg_battle_physical_calculation_context *context,
                                        cg_battle_physical_calculation_result *result);
/* d2660 dummy check, d47d0 and d50d0 critical-injury/status phase. gates requires
   a dummy_doll callback, called on the original target even on a miss.
   Uses the selected cover actor
   for HP and the original target's effects for post-hit status handling.
   position_values is the same twenty-position array used during calculation.
   calculated/result storage must remain fixed through subsequent death/output.
   Returns 1 applied, -1 interrupted; concrete HP/counters/effects are written. */
int cg_battle_physical_apply(cg_battle_physical_calculation_result *calculated, int mode,
                                int32_t flags, int preserve_sleep, int32_t position_values[20],
                                const cg_battle_physical_actor_context *context,
                                const cg_battle_hit_context *gates, const cg_battle_injury_context *injury,
                                cg_battle_physical_hit_result *result);
/* Split form for d50d0's message ordering: HP, attack message, then critical
   injury and sleep/guard handling. The same fixed storage is required in both
   calls; do not call apply_status again after the combined apply above. */
int cg_battle_physical_apply_hp(cg_battle_physical_calculation_result *calculated, int mode,
                                int32_t flags, int preserve_sleep, int32_t position_values[20],
                                const cg_battle_physical_actor_context *context,
                                const cg_battle_hit_context *gates, const cg_battle_injury_context *injury,
                                cg_battle_physical_hit_result *result);
int cg_battle_physical_apply_status(cg_battle_physical_calculation_result *calculated,
                                    cg_battle_physical_hit_result *result);

typedef struct {
    const cg_battle_physical_calculation_context *calculation;
    const cg_battle_hit_context *gates;
    const cg_battle_injury_context *injury;
    const cg_enemy_ai_table *tactics;
    const cg_battle_status_application_context *application;
    int (*message)(void *context, int battle, const cg_battle_physical_hit_result *hit);
    void *context;
} cg_battle_physical_hit_execution_context;

typedef struct {
    cg_battle_physical_calculation_result calculated;
    cg_battle_physical_hit_result hit;
    cg_battle_riding_hit_classification classification;
    int performed;
} cg_battle_riding_hit_result;

/* e31a0 calculation/HP/classification only. Does not apply ordinary damage
   modifiers, dummy dolls, critical injury, death or output aftermath. */
int cg_battle_physical_riding_hit(int position, int target,
                                     const cg_battle_physical_hit_execution_context *context,
                                     cg_battle_riding_hit_result *result);
/* e31a0 critical-injury check and sleep wake-up, before death handling. */
int cg_battle_physical_riding_status(const cg_battle_physical_hit_execution_context *context,
                                        cg_battle_riding_hit_result *result);
int cg_battle_physical_riding_equipment(cg_battle_riding_hit_result *hit,
                                           const cg_battle_physical_death_result *death,
                                           const cg_battle_physical_actor_context *actors,
                                           const cg_battle_physical_equipment_context *equipment,
                                           cg_battle_physical_equipment_result *result);

typedef struct {
    cg_battle_physical_calculation_result calculated;
    cg_battle_physical_projectile_result projectile;
    cg_battle_physical_hit_result hit;
    uint32_t flags;
    uint32_t extra_value;
    int performed;
    int finished;
} cg_battle_physical_hit_execution_result;

/* d50d0 entry through packet classification, before death and post-hit skills.
   Returns 1 processed, 0 rejected, -1 interrupted. Storage must remain fixed
   through subsequent settlement/output; scratch retains parser state. */
int cg_battle_physical_execute_hit(int position, int target_position,
                                    const cg_battle_physical_hit_execution_context *context,
                                    int32_t *scratch, cg_battle_physical_hit_execution_result *result);

typedef struct {
    const cg_battle_physical_hit_execution_context *hit;
    const cg_battle_death_resolution_context *death;
    const cg_battle_magic_death_notifications *notifications;
    int weather;
} cg_battle_physical_resolution_context;

int cg_battle_physical_riding_settle(cg_battle_riding_hit_result *hit,
                                        const cg_battle_physical_resolution_context *context,
                                        cg_battle_physical_death_result *result);

typedef struct {
    const cg_battle_physical_resolution_context *resolution;
    const cg_battle_physical_equipment_context *equipment;
    cg_battle_output *output;
} cg_battle_riding_targets_context;

typedef struct {
    int processed;
    int skipped;
    int reflected_positions[20];
    int reflection_count;
    int32_t reflected_damage;
    cg_battle_riding_hit_result last;
    cg_battle_physical_death_result death;
    cg_battle_physical_equipment_result equipment;
    cg_battle_equipment_aftermath_result aftermath;
} cg_battle_riding_targets_result;

/* e31a0 target loop after riding_start; payment and combined reflection follow. */
int cg_battle_physical_riding_targets(const cg_battle_riding_attack_preparation *prepared,
                                          const cg_battle_riding_targets_context *context,
                                          cg_battle_riding_targets_result *result);

typedef struct {
    cg_battle_physical_actor source;
    cg_battle_hit_actor hit;
    int32_t damage;
    int32_t effect;
    int32_t hp_before;
    int32_t hp_after;
    int outcome;
    uint32_t flags;
} cg_battle_riding_reflection_result;

/* e31a0 combined reflection resource phase, after payment/HP restoration.
   Leaves the pet's rider reference cleared; explicit pair separation follows. */
int cg_battle_physical_riding_reflection(const cg_battle_riding_attack_preparation *prepared,
                                            const cg_battle_riding_targets_result *targets,
                                            const cg_battle_physical_hit_execution_context *context,
                                            cg_battle_riding_reflection_result *result);

typedef struct {
    const cg_battle_riding_targets_context *targets;
    const cg_battle_skill_experience_context *experience;
    const cg_battle_riding_cleanup_context *riding;
} cg_battle_riding_separation_context;

typedef struct {
    cg_battle_riding_reflection_result reflection;
    cg_battle_riding_separation_result separated;
} cg_battle_riding_separation;

/* e31a0 payment, saved-HP restoration, combined reflection and pair split.
   Pet death accounting/exit and the final FF remain with the command tail. */
int cg_battle_physical_riding_separate(const cg_battle_riding_attack_preparation *prepared,
                                           const cg_battle_riding_targets_result *targets,
                                           const cg_battle_riding_separation_context *context,
                                           cg_battle_riding_separation *result);

typedef struct {
    const cg_battle_riding_separation_context *separation;
    int animation;
    float *action_factor;
} cg_battle_riding_command_context;

typedef struct {
    cg_battle_riding_attack_preparation prepared;
    cg_battle_riding_targets_result targets;
    cg_battle_riding_separation separation;
    int finished;
} cg_battle_riding_command_result;

/* Returns 1 complete, 0 rejected, -1 interrupted. */
int cg_battle_physical_riding_command(int position, const cg_battle_riding_command_context *context,
                                         cg_battle_riding_command_result *result);

typedef struct {
    cg_battle_physical_calculation_result calculated;
    cg_battle_physical_hit_result hit;
    cg_battle_physical_death_result death;
    uint32_t flags;
    int32_t recovered;
    int code;
    int performed;
    int finished;
} cg_battle_life_drain_resolution_result;

typedef struct {
    cg_battle_physical_calculation_result calculated;
    cg_battle_physical_hit_result hit;
    cg_battle_physical_death_result death;
    uint32_t flags;
    int code;
    int intercepted;
    int performed;
    int finished;
} cg_battle_pierce_resolution_result;

int cg_battle_physical_pierce_equipment_restore(const cg_battle_pierce_resolution_result *hit, int secondary,
                                                const cg_battle_physical_actor_context *actors,
                                                const cg_battle_physical_equipment_context *equipment,
                                                cg_battle_physical_equipment_result *result);

int cg_battle_physical_pierce_resolve(int position, int target, int original_target, int secondary, int code,
                                        const cg_battle_physical_resolution_context *context,
                                        cg_battle_pierce_resolution_result *result);

int cg_battle_physical_life_drain_resolve(int position, int target_position,
                                            const cg_battle_physical_resolution_context *context,
                                            cg_battle_life_drain_resolution_result *result);
int cg_battle_physical_fp_resolve(int position, int target_position,
                                    const cg_battle_physical_hit_execution_context *context,
                                    cg_battle_fp_execution_result *result);

typedef struct {
    const cg_battle_physical_resolution_context *resolution;
    cg_battle_output *output;
    int32_t dodge_rate;
} cg_battle_physical_collateral_execution_context;

typedef struct {
    cg_battle_physical_calculation_result calculated;
    cg_battle_physical_hit_result hit;
    cg_battle_physical_death_result death;
    uint32_t flags;
    int hits;
    int finished;
} cg_battle_physical_collateral_execution_result;

/* 2e3b20 complete collateral row, without Lua/Hook. Flags accumulate across
   targets, and no normal equipment/sleep/post-hit-skill phases run here.
   Returns 1 completed, 0 absent source, -1 interrupted. Storage stays fixed. */
int cg_battle_physical_collateral_execute(int position,
                                            const cg_battle_physical_collateral_execution_context *context,
                                            cg_battle_physical_collateral_execution_result *result);
/* 2e1d50 uses the same damage/death primitives for one self/cover hit. The
   output target remains position; an accepted cover is appended separately.
   Returns 1 completed, 0 absent source, -1 invalid/interrupted. */
int cg_battle_physical_self_execute(int position, const int *history, int count,
                                    const cg_battle_physical_collateral_execution_context *context,
                                    cg_battle_physical_collateral_execution_result *result, int *cover_position);

typedef struct {
    int position;
    int last_result;
    int skip_counter;
    int *last_target;
    const int *history;
    int groups;
    int counter_limit;
} cg_battle_physical_command_tail_options;

typedef struct {
    const cg_battle_physical_header_context *header;
    const cg_battle_physical_counter_execution_context *counter;
    const cg_battle_physical_collateral_execution_context *secondary;
    int *started;
} cg_battle_physical_command_tail_context;

typedef struct {
    cg_battle_physical_command_counter_result counters;
    cg_battle_physical_collateral_execution_result secondary;
    int position;
    int cover_position;
    int finished;
} cg_battle_physical_command_tail_result;

/* 2ee690 physical-command tail after the attack loop. Mutates last_target on
   watcher redirection/counters and writes FF only when started equals 1.
   Returns 1 completed, -1 invalid/interrupted; fixed result storage required. */
int cg_battle_physical_command_tail(const cg_battle_physical_command_tail_options *options,
                                    const cg_battle_physical_command_tail_context *context,
                                    cg_battle_physical_command_tail_result *result);
int cg_battle_physical_normal_tail(const cg_battle_physical_command_tail_options *options,
                                    const cg_battle_physical_command_tail_context *context,
                                    cg_battle_physical_command_tail_result *result);

/* d50d0 death handling precedes the living-target skill branches. Reuses the
   completed hit's fixed storage, resolving reflection/cover for effect target.
   Death receipt flags include any subsequent status skill packet flags.
   Returns 1 resolved, -1 invalid/interrupted; no output fragment is emitted. */
int cg_battle_physical_resolve_hit(cg_battle_physical_hit_execution_result *hit,
                                    const cg_battle_physical_resolution_context *context,
                                    int32_t *scratch, cg_battle_physical_death_result *death);
/* d50d0 packet flags before death/equipment. Includes cover, equipment tribe
   direction, miss-tech classification, hit effects and post-hit status bits.
   Call after apply and before death can release an enemy. Returns 1 or -1. */
int cg_battle_physical_result_flags(const cg_battle_physical_calculation_result *calculated,
                                    const cg_battle_physical_hit_result *hit,
                                    const cg_battle_physical_calculation_context *context, uint32_t *flags);
/* d50d0 main hit fragment, after death and durability restoration, before
   equipment aftermath and the separate cover-position tail. Positions retain
   the original command's values. Modes 0/1/2/3/5 are reconstructed here.
   Returns 1 emitted/dropped for capacity, -1 invalid, -2 other format. */
int cg_battle_physical_output(int attacker_position, int target_position, int format,
                                uint32_t flags, const cg_battle_physical_hit_result *hit,
                                cg_battle_output *output);
/* Native format 6. status/applied are the earlier projectile-status results;
   techniques outside 200200..200210 use the ordinary target fragment. */
int cg_battle_physical_output_projectile(int target_position, int status, int applied, uint32_t flags,
                                            const cg_battle_physical_hit_result *hit,
                                            const cg_battle_physical_actor_context *context,
                                            cg_battle_output *output);
/* d50d0 after equipment aftermath: append a valid cover position. Returns the
   native result code: 0 ordinary/guarded, 2 covered, 3 broken weapon; -1 invalid.
   Action 25 / passive extra-tail processing follows this phase separately. */
int cg_battle_physical_output_cover(int cover_position, uint32_t flags, cg_battle_output *output);
/* d50d0 wear/restore before the main hit fragment. Durability flags are added,
   including after death. Freed enemies are skipped using the current receipt.
   Returns 1 processed, 0 native skip, -1 invalid/interrupted. */
int cg_battle_physical_equipment_restore(const cg_battle_physical_calculation_result *calculated,
                                        const cg_battle_physical_hit_result *hit,
                                        const cg_battle_physical_death_result *death,
                                        const cg_battle_physical_actor_context *actors,
                                        const cg_battle_physical_equipment_context *equipment,
                                        cg_battle_physical_equipment_result *result);
int cg_battle_physical_experience_equipment_restore(int attacker, const cg_battle_experience_hit_result *hit,
                                                    uint32_t flags, const cg_battle_physical_actor_context *actors,
                                                    const cg_battle_physical_equipment_context *equipment,
                                                    cg_battle_physical_equipment_result *result);
int cg_battle_physical_gold_equipment_restore(const cg_battle_gold_execution_result *hit,
                                                const cg_battle_physical_actor_context *actors,
                                                const cg_battle_physical_equipment_context *equipment,
                                                cg_battle_physical_equipment_result *result);
/* d50d0 threshold/break/update phase after the main fragment, before cover tail.
   This phase does not use the covered-action-2502 restore exclusion. */
int cg_battle_physical_equipment_aftermath(const cg_battle_physical_hit_result *hit,
                                            const cg_battle_physical_death_result *death,
                                            const cg_battle_physical_actor_context *actors,
                                            const cg_battle_physical_equipment_context *equipment,
                                            cg_battle_equipment_aftermath_result *result);

typedef struct {
    int position;
    int target_position;
    int format;
    cg_battle_physical_projectile_result projectile;
    int extra_tail;
    uint32_t extra_value;
} cg_battle_physical_finish_options;

typedef struct {
    const cg_battle_physical_actor_context *actors;
    const cg_battle_physical_equipment_context *equipment;
    cg_battle_output *output;
} cg_battle_physical_finish_context;

typedef struct {
    cg_battle_physical_equipment_result equipment;
    cg_battle_equipment_aftermath_result aftermath;
    int code;
    int finished;
} cg_battle_physical_finish_result;

struct cg_battle_gold_finish_context {
    const cg_battle_gold_execution_context *hit;
    const cg_battle_physical_equipment_context *equipment;
    cg_battle_output *output;
    int (*message)(void *context, int battle, const cg_battle_gold_execution_result *hit);
    void *context;
};

typedef struct {
    cg_battle_gold_execution_result hit;
    cg_battle_physical_equipment_result equipment;
    cg_battle_equipment_aftermath_result aftermath;
    int finished;
} cg_battle_gold_result;

int cg_battle_physical_gold_execute(int position, int target, int format,
                                    const cg_battle_gold_finish_context *context, cg_battle_gold_result *result);

typedef struct {
    cg_battle_experience_execution_result hit;
    cg_battle_physical_equipment_result equipment;
    cg_battle_equipment_aftermath_result aftermath[2];
    int aftermath_count;
    int finished;
} cg_battle_experience_result;

int cg_battle_physical_experience_execute(int position, int target, int format,
                                        const cg_battle_experience_execution_context *context,
                                        const cg_battle_physical_equipment_context *equipment,
                                        cg_battle_output *output, cg_battle_experience_result *result);

/* d50d0 after death: restore, main fragment, equipment aftermath, cover and
   optional extra tail. The caller supplies the native extra-tail snapshot.
   Returns the native code 0/2/3, or -1 on interruption; prior writes remain. */
int cg_battle_physical_finish(const cg_battle_physical_calculation_result *calculated,
                                const cg_battle_physical_hit_result *hit,
                                const cg_battle_physical_death_result *death,
                                const cg_battle_physical_finish_options *options,
                                const cg_battle_physical_finish_context *context,
                                cg_battle_physical_finish_result *result);

typedef struct {
    const cg_battle_physical_resolution_context *resolution;
    const cg_battle_physical_finish_context *finish;
} cg_battle_physical_execution_context;

typedef struct {
    cg_battle_fp_execution_result hit;
    cg_battle_physical_equipment_result equipment;
    cg_battle_equipment_aftermath_result aftermath;
    int finished;
} cg_battle_fp_result;

int cg_battle_physical_fp_execute(int position, int target, int format,
                                    const cg_battle_physical_execution_context *context, cg_battle_fp_result *result);
typedef struct {
    cg_battle_pierce_resolution_result hit;
    cg_battle_physical_equipment_result equipment;
    cg_battle_equipment_aftermath_result aftermath;
    int next;
    int finished;
} cg_battle_pierce_segment_result;

typedef struct {
    cg_battle_pierce_segment_result segments[2];
    int count;
    int code;
    int finished;
} cg_battle_pierce_result;

int cg_battle_physical_pierce_execute(int position, int target,
                                        const cg_battle_physical_execution_context *context,
                                        cg_battle_pierce_result *result);

int cg_battle_physical_pierce_segment(int position, int target, int original_target, int secondary, int code,
                                        const cg_battle_physical_execution_context *context,
                                        cg_battle_pierce_segment_result *result);

int cg_battle_physical_pierce_next(int position, int target, int secondary,
                                    const cg_battle_physical_calculation_result *calculated,
                                    const cg_battle_physical_hit_result *hit,
                                    const cg_battle_physical_calculation_context *context,
                                    uint32_t *flags, int *next);
int cg_battle_physical_pierce_hp(cg_battle_physical_calculation_result *calculated, int secondary,
                                const cg_battle_physical_calculation_context *context,
                                const cg_battle_hit_context *gates, const cg_battle_injury_context *injury,
                                cg_battle_physical_hit_result *result);
int cg_battle_physical_pierce_status(const cg_battle_physical_calculation_result *calculated,
                                    cg_battle_physical_hit_result *hit, int secondary,
                                    const cg_battle_physical_actor_context *context,
                                    const cg_battle_injury_context *injury, uint32_t *flags, int *code);

typedef struct {
    cg_battle_life_drain_resolution_result hit;
    cg_battle_physical_equipment_result equipment;
    cg_battle_equipment_aftermath_result aftermath;
    int finished;
} cg_battle_life_drain_result;

int cg_battle_physical_life_drain_execute(int position, int target, int format,
                                            const cg_battle_physical_execution_context *context,
                                            cg_battle_life_drain_result *result);

typedef struct {
    cg_battle_physical_hit_execution_result hit;
    cg_battle_physical_death_result death;
    cg_battle_physical_finish_result finish;
} cg_battle_physical_execution_result;

typedef struct {
    int position;
    int original_target;
    int *targets;
    int index;
    int count;
    int format;
    int32_t source_job;
    int groups;
} cg_battle_physical_retry_options;

typedef struct {
    const cg_battle_physical_execution_context *attack;
    const cg_battle_fame_context *fame;
    int *fame_accepted;
    int32_t *scratch;
} cg_battle_physical_retry_context;

typedef struct {
    cg_battle_physical_execution_result last;
    int attempts;
    int last_result;
    int stopped;
    int exhausted;
    int retarget_failed;
    int finished;
} cg_battle_physical_retry_result;

typedef struct {
    cg_battle_experience_result last;
    int attempts;
    int last_result;
    int retarget_failed;
    int finished;
} cg_battle_experience_retry_result;

typedef struct {
    cg_battle_gold_result last;
    int attempts;
    int last_result;
    int retarget_failed;
    int finished;
} cg_battle_gold_retry_result;

typedef struct {
    cg_battle_life_drain_result last;
    int attempts;
    int last_result;
    int retarget_failed;
    int finished;
} cg_battle_life_drain_retry_result;

typedef struct {
    cg_battle_fp_result last;
    int attempts;
    int last_result;
    int retarget_failed;
    int finished;
} cg_battle_fp_retry_result;

typedef struct {
    cg_battle_pierce_result last;
    int attempts;
    int last_result;
    int stopped;
    int exhausted;
    int retarget_failed;
    int finished;
} cg_battle_pierce_retry_result;

int cg_battle_physical_pierce_retry(const cg_battle_physical_retry_options *options,
                                    const cg_battle_physical_retry_context *context,
                                    cg_battle_pierce_retry_result *result);

int cg_battle_physical_fp_retry(const cg_battle_physical_retry_options *options,
                                const cg_battle_physical_retry_context *context, cg_battle_fp_retry_result *result);

int cg_battle_physical_life_drain_retry(const cg_battle_physical_retry_options *options,
                                        const cg_battle_physical_retry_context *context,
                                        cg_battle_life_drain_retry_result *result);

int cg_battle_physical_gold_retry(const cg_battle_physical_retry_options *options,
                                    const cg_battle_physical_retry_context *context,
                                    const cg_battle_gold_finish_context *gold,
                                    cg_battle_gold_retry_result *result);

int cg_battle_physical_experience_retry(const cg_battle_physical_retry_options *options,
                                        const cg_battle_physical_retry_context *context,
                                        const cg_battle_experience_execution_context *experience,
                                        cg_battle_experience_retry_result *result);

/* 2ee690 one target's rejection/retarget loop, through its 200-attempt limit.
   Successful-hit history and later command groups belong to the caller.
   Returns 1 handled (including exhausted/stopped), -1 adapter interruption. */
int cg_battle_physical_retry(const cg_battle_physical_retry_options *options,
                            const cg_battle_physical_retry_context *context,
                            cg_battle_physical_retry_result *result);
int cg_battle_physical_normal_retry(const cg_battle_physical_retry_options *options,
                                    const cg_battle_physical_retry_context *context,
                                    cg_battle_physical_retry_result *result);

typedef struct {
    int position;
    int original_target;
    int groups;
    int32_t source_job;
    cg_battle_physical_preparation_result *prepared;
} cg_battle_physical_groups_options;

typedef struct {
    const cg_battle_physical_retry_context *retry;
    const cg_battle_physical_header_context *header;
    int *started;
} cg_battle_physical_groups_context;

int cg_battle_physical_normal_start(const cg_battle_physical_groups_options *options,
                                    const cg_battle_physical_groups_context *context);

typedef struct {
    cg_battle_physical_retry_result last;
    int history[80];
    int history_count;
    int last_result;
    int last_index;
    int skip_counter;
    int groups_completed;
    int stopped;
    int header_failed;
    int finished;
} cg_battle_physical_groups_result;

int cg_battle_physical_normal_targets(const cg_battle_physical_groups_options *options,
                                        const cg_battle_physical_groups_context *context,
                                        cg_battle_physical_groups_result *result);

/* 2ee690 attack groups after preparation, FP/XP and initial fame. Each group
   emits its header then visits up to forty target slots. Tail is separate.
   Returns 1 completed/stopped, -1 invalid/interrupted; storage stays fixed. */
int cg_battle_physical_groups(const cg_battle_physical_groups_options *options,
                                const cg_battle_physical_groups_context *context,
                                cg_battle_physical_groups_result *result);

typedef struct {
    cg_battle_pierce_retry_result last;
    int last_index;
    int last_result;
    int skip_counter;
    int groups_completed;
    int header_failed;
    int stopped;
    int finished;
} cg_battle_pierce_groups_result;

int cg_battle_physical_pierce_groups(const cg_battle_physical_groups_options *options,
                                    const cg_battle_physical_groups_context *context,
                                    cg_battle_pierce_groups_result *result);

typedef struct {
    cg_battle_experience_retry_result last;
    cg_battle_physical_command_tail_result tail;
    int last_index;
    int last_result;
    int skip_counter;
    int groups_completed;
    int header_failed;
    int finished;
} cg_battle_experience_groups_result;

typedef struct {
    cg_battle_gold_retry_result last;
    cg_battle_physical_command_tail_result tail;
    int last_index;
    int last_result;
    int skip_counter;
    int groups_completed;
    int header_failed;
    int finished;
} cg_battle_gold_groups_result;

typedef struct {
    cg_battle_life_drain_retry_result last;
    cg_battle_physical_command_tail_result tail;
    int last_index;
    int last_result;
    int skip_counter;
    int groups_completed;
    int header_failed;
    int finished;
} cg_battle_life_drain_groups_result;

typedef struct {
    cg_battle_fp_retry_result last;
    cg_battle_physical_command_tail_result tail;
    int last_index;
    int last_result;
    int skip_counter;
    int groups_completed;
    int header_failed;
    int finished;
} cg_battle_fp_groups_result;

int cg_battle_physical_fp_groups(const cg_battle_physical_groups_options *options,
                                const cg_battle_physical_groups_context *context,
                                const cg_battle_physical_command_tail_context *tail,
                                int counter_limit, int *empty_target, cg_battle_fp_groups_result *result);

int cg_battle_physical_life_drain_groups(const cg_battle_physical_groups_options *options,
                                        const cg_battle_physical_groups_context *context,
                                        const cg_battle_physical_command_tail_context *tail,
                                        int counter_limit, int *empty_target,
                                        cg_battle_life_drain_groups_result *result);

int cg_battle_physical_gold_groups(const cg_battle_physical_groups_options *options,
                                    const cg_battle_physical_groups_context *context,
                                    const cg_battle_physical_command_tail_context *tail,
                                    const cg_battle_gold_finish_context *gold,
                                    int counter_limit, int *empty_target, cg_battle_gold_groups_result *result);

int cg_battle_physical_experience_groups(const cg_battle_physical_groups_options *options,
                                        const cg_battle_physical_groups_context *context,
                                        const cg_battle_physical_command_tail_context *tail,
                                        const cg_battle_experience_execution_context *experience,
                                        int counter_limit, int *empty_target,
                                        cg_battle_experience_groups_result *result);

typedef struct {
    cg_battle_physical_groups_result groups;
    cg_battle_physical_command_tail_result tail;
    cg_battle_experience_groups_result experience;
    cg_battle_gold_groups_result gold;
    cg_battle_life_drain_groups_result life_drain;
    cg_battle_fp_groups_result fp;
    cg_battle_pierce_groups_result pierce;
    int finished;
} cg_battle_physical_command_attacks_result;

/* After target preparation; empty_target is the shared workspace's
   targets[-1] slot returned by cg_battle_turn_target_slot(workspace, -1).
   Result storage remains fixed through attacks and the command tail. */
int cg_battle_physical_command_attacks(const cg_battle_physical_groups_options *options,
                                        int character, int counter_limit, int *empty_target,
                                        const cg_battle_skill_experience_context *experience,
                                        const cg_battle_physical_groups_context *groups,
                                        const cg_battle_physical_command_tail_context *tail,
                                        cg_battle_physical_command_attacks_result *result);

/* Common physical-command body, including skill modifiers/attack count.
   prepared retains the caller's target workspace and initial format. */
int cg_battle_physical_command(const cg_battle_physical_groups_options *options,
                                int character, int counter_limit, int *empty_target,
                                const cg_battle_physical_preparation_context *preparation,
                                const cg_battle_skill_experience_context *experience,
                                const cg_battle_physical_groups_context *groups,
                                const cg_battle_physical_command_tail_context *tail,
                                cg_battle_physical_command_attacks_result *result);

/* d50d0 sequence, excluding Lua/Hook. Returns native 0/2/3, -1 on rejection or
   interruption. Result storage must remain fixed throughout the call. */
int cg_battle_physical_execute(int position, int target_position, int format,
                                const cg_battle_physical_execution_context *context,
                                int32_t *scratch, cg_battle_physical_execution_result *result);
int cg_battle_physical_attack_callback(void *context, int position, int target_position, int format);
int cg_battle_physical_bind_steal_attack(cg_battle_physical_execution_context *attack,
                                        cg_battle_steal_execution_context *steal);
/* d50d0 provoke installation block. Caller applies hit/passive eligibility and
   resolves native SR/SR2/CH/DD2 options first. An existing duration or type state
   2 skips the draw. Returns 1 installed, 0 skipped/failed roll, -1 invalid. */
int cg_battle_physical_provoke(int attacker, int target,
                                const cg_battle_physical_provoke_options *options,
                                const cg_battle_physical_actor_context *context);
/* d50d0 SR/SR2/CH/DD2 parsing after provoke eligibility. scratch is the native
   reused integer temporary, retained when sscanf fails; all four native reads
   start at marker + 3, including SR2/DD2. Suit choices may consume random draws.
   Returns 1 read (zero options for missing tech), 0 invalid/interrupted. */
int cg_battle_physical_provoke_options_read(int attacker, const cg_battle_physical_actor_context *context,
                                            int32_t *scratch, cg_battle_physical_provoke_options *options);
/* Inner provoke sequence: target eligibility precedes option/suit parsing and
   the installation roll. Caller still applies d50d0's outer hit/action gates.
   Returns 1 installed, 0 skipped/failed roll, -1 invalid/interrupted. */
int cg_battle_physical_provoke_skill(int attacker, int target,
                                    const cg_battle_physical_actor_context *context, int32_t *scratch);
/* Complete d50d0 action-4001 provoke branch after HP/status and death handling.
   target is the native separately resolved effect target.
   Preserves the inner parser/roll order by checking outer hit gates first. */
int cg_battle_physical_provoke_hit(int target, const cg_battle_physical_hit_result *hit,
                                    const cg_battle_physical_actor_context *context, int32_t *scratch);
/* d50d0 action-25 post-hit sequence. FP is checked here; payment belongs to
   the command's later completion phase. extra_value is ailment + 1 on success,
   zero on rejection/failure; it is not the sealed-skill mask. */
int cg_battle_physical_panic_hit(int target, cg_battle_entry *effects_entry,
                                    cg_battle_physical_hit_result *hit, const cg_enemy_ai_table *tactics,
                                    const cg_battle_physical_actor_context *actors,
                                    const cg_battle_status_application_context *application,
                                    int32_t *scratch, uint32_t *packet_flags, uint32_t *extra_value);
/* d50d0 death phase after apply. Selects the reflector/covered defender as the
   killer when the attacker receives reflected damage. display_flags contains
   the preceding packet classification; post-hit status bits are merged here.
   Returns 1 settled, 0 living, negative on invalid/interrupted handling. */
int cg_battle_physical_settle(const cg_battle_physical_hit_result *hit, uint32_t display_flags,
                                const cg_battle_physical_actor_context *actors,
                                const cg_battle_death_resolution_context *death,
                                const cg_battle_magic_death_notifications *notifications,
                                cg_battle_physical_death_result *result);
typedef struct {
    const cg_battle_physical_calculation_context *calculation;
    const cg_battle_hit_context *gates;
    const cg_battle_injury_context *injury;
    const cg_battle_physical_equipment_context *equipment;
    const cg_battle_death_resolution_context *death;
    const cg_battle_magic_death_notifications *notifications;
    cg_battle_output *output;
    float member_rate;
    int messages_enabled;
    int (*start_message)(void *context, int battle);
    int (*member_message)(void *context, int battle, const cg_battle_physical_calculation_result *calculated,
                            const cg_battle_physical_combination_hit_result *hit,
                            const cg_battle_combination_hit_state *state, uint32_t flags);
    void *context;
} cg_battle_combination_execution_context;

typedef struct {
    cg_battle_combination_hit_state state;
    int members;
    int processed;
    int last_source;
    int last_victim;
    int reflected;
    int side;
    uint32_t flags;
    cg_battle_combination_credit_result credit;
    cg_battle_physical_death_result target_death;
    cg_battle_physical_death_result reflected_death;
} cg_battle_combination_execution_result;

int cg_battle_physical_combination_execute(int positions[11], int target_position, int credit_index,
                                             const cg_battle_combination_execution_context *context,
                                             cg_battle_combination_execution_result *result);

int cg_battle_physical_pierce_settle(const cg_battle_physical_hit_result *hit, uint32_t display_flags,
                                    const cg_battle_physical_actor_context *actors,
                                    const cg_battle_death_resolution_context *death,
                                    const cg_battle_magic_death_notifications *notifications,
                                    cg_battle_physical_death_result *result);

#endif
