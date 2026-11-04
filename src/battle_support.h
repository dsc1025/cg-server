#ifndef CG_BATTLE_SUPPORT_H
#define CG_BATTLE_SUPPORT_H

#include "battle_runtime.h"
#include "battle_skill.h"
#include "battle_target.h"
#include "battle_output.h"
#include "battle_enemy.h"
#include "battle_settlement.h"
#include "battle_equipment.h"
#include "battle_entry.h"
#include "battle_position.h"

typedef struct {
    cg_battle_runtime *battle;
    const cg_battle_skill_context *skills;
    const cg_battle_target_context *targets;
    cg_battle_output *output;
    int animation;
    int (*other_fp)(void *context, int character, int32_t *fp);
    const cg_battle_skill_experience_context *experience;
    const cg_battle_fame_context *fame;
    int (*blocked)(void *context, int character, cg_battle_output *output);
    void *context;
} cg_battle_support_context;

typedef struct {
    const cg_battle_support_context *command;
    int (*recalculate)(void *context, int character);
    void *context;
} cg_battle_substitute_context;

/* 2df5d0 action 2505, excluding the Lua target-list filter. */
int cg_battle_support_substitute(int position, const cg_battle_substitute_context *context);

typedef struct {
    const cg_battle_support_context *command;
    const cg_battle_equipment_aftermath_context *equipment;
    int32_t *hit_counts;
    int (*message)(void *context, int character);
    void *context;
    const cg_character_login_calculation_context *calculation;
} cg_battle_erosion_context;

/* 2d9730 action 2600; Lua target/durability callbacks are excluded. */
int cg_battle_support_erosion(int position, const cg_battle_erosion_context *context);

typedef struct {
    const cg_battle_support_context *command;
    const cg_battle_exit_context *exit;
    const cg_battle_player_fly_context *fly;
    const cg_battle_ai_context *ai;
    const cg_battle_talk_context *talk;
    cg_battle_enemy_store *enemies;
    int maximum_items;
    int32_t *hit_counts;
} cg_battle_banish_context;

int cg_battle_support_banish(int position, const cg_battle_banish_context *context);
int cg_battle_support_barrier(int position, const cg_battle_support_context *context);

/* Native 0x1402ebba0 actions 51..57; returns 1 executed, 0 skipped, -1 invalid. */
int cg_battle_support_execute(int position, const cg_battle_support_context *context);
/* Action 66 effects 0..4 after the skill header; payment and FF belong to the caller. */
int cg_battle_support_random_status(int position, int target, int effect, int32_t duration,
                                       const cg_battle_support_context *context,
                                       const cg_battle_status_application_context *application);
int cg_battle_support_random_factor(int position, int target, int32_t duration, int32_t amount,
                                       const cg_battle_support_context *context);
int cg_battle_support_random_cure(int position, int target, const cg_battle_support_context *context);
int cg_battle_support_random_position(int position, int target, const cg_battle_support_context *context,
                                         const cg_battle_position_context *positions);
int cg_battle_support_random_recall(int position, int target, const cg_battle_support_context *context,
                                       const cg_battle_exit_context *exit);
int cg_battle_support_modifier(int position, const cg_battle_support_context *context,
                                cg_battle_enemy_store *enemies, int32_t *scratch);
int cg_battle_support_field(int position, const cg_battle_support_context *context, int32_t *scratch);

typedef struct {
    const cg_battle_support_context *command;
    cg_battle_enemy_store *enemies;
    const cg_enemy_ai_table *tactics;
    const cg_battle_status_application_context *application;
    cg_battle_barrier_context *barrier;
    int client_version;
} cg_battle_status_skill_context;

int cg_battle_support_status(int position, const cg_battle_status_skill_context *context,
                                int32_t *option_scratch, int32_t *resistance_scratch);
int cg_battle_support_random_seal(int position, int target, int32_t duration,
                                     const cg_battle_status_skill_context *context);

typedef struct {
    const cg_battle_support_context *command;
    cg_battle_barrier_context *barrier;
    int (*message)(void *context, int battle, int caster, int target, const cg_battle_cure_result *result);
    void *context;
} cg_battle_cure_context;

int cg_battle_support_cure(int position, const cg_battle_cure_context *context);

typedef struct {
    const cg_battle_support_context *command;
    const cg_battle_death_resolution_context *death;
    const cg_battle_magic_death_notifications *notifications;
    int (*message)(void *context, int battle, int target, int32_t rate, int succeeded);
    void *context;
} cg_battle_forced_death_context;

int cg_battle_support_forced_death(int position, const cg_battle_forced_death_context *context);

typedef struct {
    const cg_battle_support_context *command;
    const cg_battle_death_resolution_context *death;
    const cg_battle_magic_death_notifications *notifications;
} cg_battle_sacrifice_context;

int cg_battle_support_random_death(int position, int target, const cg_battle_sacrifice_context *context);
int cg_battle_support_sacrifice_heal(int position, const cg_battle_sacrifice_context *context);
typedef struct {
    const cg_battle_sacrifice_context *sacrifice;
    const cg_battle_equipment_wear_context *wear;
    const cg_battle_equipment_floor_context *floors;
    const cg_battle_equipment_wear_output_context *hints;
    const cg_battle_equipment_protection_context *protection;
    const cg_battle_equipment_flag_context *types;
    const cg_battle_equipment_aftermath_context *aftermath;
} cg_battle_sacrifice_damage_context;

int cg_battle_support_sacrifice_damage(int position, const cg_battle_sacrifice_damage_context *context);
int cg_battle_support_direct_damage(int position, const cg_battle_sacrifice_damage_context *context);
int cg_battle_support_sacrifice_target(int caster, int target, int position, int32_t damage,
                                         cg_battle_sacrifice_hit_state *state,
                                         const cg_battle_sacrifice_context *context,
                                         cg_battle_physical_death_result *result);
int cg_battle_support_random_sacrifice_target(int caster, int target, int position, int32_t damage,
                                                cg_battle_sacrifice_hit_state *state,
                                                const cg_battle_sacrifice_context *context,
                                                cg_battle_physical_death_result *result);
int cg_battle_support_random_sacrifice_hits(int position, const cg_battle_sacrifice_damage_context *context);

typedef struct {
    const cg_battle_sacrifice_damage_context *damage;
    int (*score_updated)(void *context, const cg_battle_duel_update *score);
    void *context;
} cg_battle_random_sacrifice_context;

int cg_battle_support_random_sacrifice(int position, const cg_battle_random_sacrifice_context *context);
int cg_battle_support_random_full_heal(int position, const cg_battle_random_sacrifice_context *context);

typedef struct {
    const cg_battle_support_context *command;
    const cg_battle_sabotage_context *equipment;
    const cg_battle_equipment_snapshot_context *snapshot;
    int (*counter)(void *context, int position, int target_position);
    void *counter_context;
} cg_battle_sabotage_command_context;

int cg_battle_support_sabotage(int position, const cg_battle_sabotage_command_context *context);

typedef struct {
    const cg_battle_support_context *command;
    cg_battle_enemy_store *enemies;
    const cg_enemy_table *definitions;
    const cg_battle_entry_context *entry;
    const cg_battle_enemy_summon_finish_context *finish;
    /* Native aee40 allocation/generation: 1 created, 0 failed, negative adapter error. */
    int (*generate)(void *context, int battle, int enemy_index, int *number);
    void *context;
} cg_battle_summon_context;

int cg_battle_support_summon(int position, const cg_battle_summon_context *context);
int cg_battle_support_bind_summon_generation(cg_battle_summon_context *summon,
                                               cg_battle_enemy_generation_access *generation);

typedef struct {
    const cg_battle_support_context *command;
    cg_battle_enemy_store *enemies;
    int *positions; /* 41 initialized slots; target 42 retains caller values in holes. */
    float loyalty_job_rate;
    int (*revived)(void *context, int battle, int character);
    int (*soul_restored)(void *context, int character);
    void *context;
} cg_battle_revive_context;

int cg_battle_support_revive(int position, const cg_battle_revive_context *context);
int cg_battle_support_random_revive(int position, int target, const cg_battle_revive_context *context);
typedef struct {
    const cg_battle_support_context *command;
    const cg_battle_status_skill_context *status;
    const cg_battle_position_context *positions;
    const cg_battle_exit_context *exit;
    const cg_battle_sacrifice_context *death;
    const cg_battle_revive_context *revive;
    const cg_battle_random_sacrifice_context *sacrifice;
} cg_battle_random_effect_context;

int cg_battle_support_random_effect(int position, const cg_battle_random_effect_context *context);
typedef struct {
    const cg_battle_support_context *command;
    int (*message)(void *context, int battle, int character, int enabled);
    void *context;
} cg_battle_reverse_context;

int cg_battle_support_reverse(int position, const cg_battle_reverse_context *context, int32_t *scratch);
typedef struct {
    int target;
    int32_t rate;
    int32_t cost;
    int draw;
    uint32_t flags;
    int finished;
} cg_battle_chance_result;

int cg_battle_support_chance(int position, const cg_battle_support_context *context,
                                int32_t *scratch, cg_battle_chance_result *result);
int cg_battle_support_mark(int position, const cg_battle_support_context *context,
                            cg_battle_enemy_store *enemies, int32_t *scratch, cg_battle_chance_result *result);

typedef struct {
    const cg_battle_support_context *command;
    const cg_battle_death_resolution_context *death;
    const cg_battle_magic_death_notifications *notifications;
} cg_battle_instant_context;

typedef struct {
    int target;
    int caster;
    int draw;
    cg_battle_death_attempt_result attempt;
    cg_battle_physical_death_result death;
    uint32_t flags;
    int finished;
} cg_battle_instant_result;

int cg_battle_support_instant(int position, const cg_battle_instant_context *context,
                                int32_t *scratch, cg_battle_instant_result *result);
typedef struct {
    const cg_battle_support_context *command;
    cg_battle_enemy_store *enemies;
    const int32_t *preferred_jobs;
    size_t preferred_job_count;
    const cg_battle_injury_context *injury;
} cg_battle_aid_context;

typedef struct {
    int skill_slot;
    int target;
    int32_t rate;
    int32_t amount;
    int32_t hp;
    int band;
    cg_battle_surgery_result surgery;
    int draw;
    uint32_t flags;
    int finished;
} cg_battle_aid_result;

int cg_battle_support_aid(int position, const cg_battle_aid_context *context, cg_battle_aid_result *result);

#endif
