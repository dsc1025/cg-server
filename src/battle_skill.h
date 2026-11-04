#ifndef CG_BATTLE_SKILL_H
#define CG_BATTLE_SKILL_H

#include "battle_actor.h"
#include "battle_runtime.h"
#include "passive_skill.h"

typedef struct {
    const cg_battle_actor_access *actors;
    const cg_skill_table *skills;
    const cg_job_table *jobs;
    const cg_tech_table *techs;
    const cg_suit_table *suits;
    cg_enemy_ai_random random;
    void *random_context;
} cg_battle_skill_context;

typedef int (*cg_battle_skill_command_handler)(void *context, int character, int skill_slot,
                                                  int level, int target, int tech_index, int flags);

typedef struct {
    const cg_battle_skill_context *skills;
    int maximum_grade;
    cg_battle_skill_command_handler (*handler)(void *context, int tech_index);
    void *context;
} cg_battle_skill_suit_command_context;

/* cf9f0; compatible with the submit-attack replacement callback. */
int cg_battle_skill_suit_command(void *context, int character, int tech, int target);

/* 2f8b50 skill-70 pet reward adjustment before 2ee230; 1 applied, 0 absent, -1 invalid. */
int cg_battle_skill_pet_experience_bonus(int number, int pet_slot, const cg_battle_skill_context *context);

/* 2fa180: technique option with a fallback, followed by suit overrides even
   when the marker is absent. Missing techniques retain fallback unchanged. */
int cg_battle_skill_option(int character, const char *key, int32_t fallback,
                            const cg_battle_skill_context *context, int32_t *value);
/* 2e0980 AN/AM: suits are consulted only for present markers. */
int cg_battle_skill_sweep_count(int character, int32_t *scratch,
                                const cg_battle_skill_context *context, int *count);
/* d3080 AR: defaults to 1, with suits applied only for a present marker. */
int cg_battle_skill_attack_rate(int character, const cg_battle_skill_context *context, int32_t *rate);
int cg_battle_skill_attack_option(int character, const char *key,
                                    const cg_battle_skill_context *context, int32_t *rate);

typedef struct {
    int32_t base;
    int32_t mode;
    int32_t bonus;
} cg_battle_revive_options;

int cg_battle_skill_revive_options(int character, const cg_battle_skill_context *context,
                                    cg_battle_revive_options *result);

typedef struct {
    int slot;
    int32_t resistance;
    int32_t duration_percent;
} cg_battle_skill_resistance_result;

/* Native 2789e0. Nonplayers supply all ten technique IDs; players use their
   learned skills. scratch retains the native parser value on malformed input.
   Returns 1 found, 0 absent, -1 invalid input. */
int cg_battle_skill_status_resistance(int character, int ailment,
                                        const int32_t nonplayer_techs[10], int32_t *scratch,
                                        const cg_battle_skill_context *context,
                                        cg_battle_skill_resistance_result *result);

/* Native de360: player/pet slot mask, or an enemy's one-based AI rule number.
   Nonplayers supply ten technique IDs; enemies also supply their AI row.
   Returns 1 selected (possibly a partial mask), 0 empty, -1 invalid. */
int cg_battle_skill_select_sealed(int character, int kind, const int32_t nonplayer_techs[10],
                                    const cg_enemy_ai *tactics, const cg_battle_skill_context *context,
                                    uint32_t *sealed);
/* Native 2e44e0 with flags 0, as used by status infliction. */
int cg_battle_skill_cancel_sealed(int character, int kind, const int32_t nonplayer_techs[10],
                                    uint32_t sealed, const cg_battle_skill_context *context);
/* Action 64, native 2db430..2db540. equipment_bonus means a qualifying
   equipment effect 9 was found. Compare the result with a 0..99 roll. */
int32_t cg_battle_skill_steal_rate(int32_t skill_level, int32_t item_level, int equipment_bonus);
/* Read the current player technique, target item level and the native eight
   equipment slots. No random roll, transfer, FP payment or output is performed. */
int cg_battle_skill_steal_rate_read(int character, int item,
                                    const cg_battle_skill_context *context, int32_t *rate);

/* Native 0x1400b93d0 / 0x1400c2310, without CalcFpConsumeEvent Lua overrides. */
int cg_battle_skill_fp_cost(int character, const cg_battle_skill_context *context, int32_t *cost);
/* FP portion of 0x1400e0290; skill experience is processed after this succeeds. */
int cg_battle_skill_pay_fp(int character, const cg_battle_skill_context *context);
/* NULL selects native DD: lookup; an explicit option also applies suits when absent. */
int cg_battle_skill_damage_rate(int character, const char *option,
                                const cg_battle_skill_context *context, int32_t *rate);
/* Native 0x140075640, using the owner's skill 71 techniques. */
int cg_battle_skill_pet_loyalty(int pet, int32_t amount, float job_rate,
                                const cg_battle_skill_context *context);

typedef enum {
    CG_BATTLE_SKILL_EXPERIENCE_LOCKED,
    CG_BATTLE_SKILL_EXPERIENCE_MISSING,
    CG_BATTLE_SKILL_EXPERIENCE_CAPPED
} cg_battle_skill_experience_rejection;

typedef struct {
    const cg_battle_skill_context *skills;
    const cg_skill_exp_table *experience;
    /* Resolved native skill 0x58 values after the current job configuration is applied. */
    const int32_t *divisors;
    size_t divisor_count;
    int32_t scale;
    int32_t base;
    uint32_t current_time;
    int32_t fever_hours;
    void (*fever_updated)(void *context, cg_character_runtime *owner);
    void (*rejected)(void *context, cg_character_runtime *owner, cg_battle_skill_experience_rejection reason);
    void (*updated)(void *context, cg_character_runtime *owner, int slot, int level_changed);
    void *context;
    int (*escape_gained)(void *context, cg_character_runtime *owner, int32_t battle_total, int32_t skill_total);
    void *escape_context;
    int *updates;
    size_t update_capacity;
    int *update_count;
    int (*notify_updated)(void *context, cg_character_runtime *owner, int slot, int level_changed);
    void *notify_context;
    int (*passive_gained)(void *context, cg_character_runtime *owner, int32_t battle_total, int32_t skill_total);
    void *passive_context;
} cg_battle_skill_experience_context;

/* Experience portion of 0x1400e0290, called after FP consumption. */
int cg_battle_skill_gain_experience(cg_battle_runtime *battle, int character,
                                    const cg_battle_skill_experience_context *context);
int cg_battle_skill_escape_experience(cg_battle_runtime *battle, int character, int slot,
                                        const cg_battle_skill_experience_context *context);
/* 2dbe90 for a slot selected by the passive-skill registry, including db0c0
   level-up collection and skill/technique refresh. */
int cg_battle_skill_passive_experience(cg_battle_runtime *battle, int character, int slot,
                                         const cg_battle_skill_experience_context *context);
int cg_battle_skill_reward_passives(cg_battle_runtime *battle, int character,
                                       const cg_passive_skill_table *passive,
                                       const cg_battle_skill_experience_context *context);
/* e0290 FP/experience sequence. Returns 1 processed/skipped, 0 insufficient
   FP, -1 invalid/interrupted; completed FP payment is retained on XP failure.
   The command determines timing (ordinary physical commands call before hits). */
int cg_battle_skill_use(cg_battle_runtime *battle, int character, const cg_battle_skill_context *skills,
                        const cg_battle_skill_experience_context *experience);
int cg_battle_skill_cancel_sealed_paid(int character, int kind, const int32_t nonplayer_techs[10],
                                         uint32_t sealed, const cg_battle_skill_context *context,
                                         cg_battle_runtime *battle, const cg_battle_skill_experience_context *experience);

typedef struct {
    int job;
    int32_t maximum;
} cg_battle_fame_limit;

typedef struct {
    const cg_battle_fame_limit *limits;
    size_t count;
    int32_t minimum;
    int32_t maximum;
} cg_battle_fame_context;

/* 2f8b50 post-pet fame adjustment; unlike action fame, job 1 is not excluded. */
int cg_battle_skill_reward_fame(cg_character_runtime *owner, const cg_battle_fame_context *context);
int cg_battle_skill_finish_fame(cg_battle_runtime *battle, cg_character_runtime *owner,
                                  const cg_battle_fame_context *context);

/* d36d0 mode 0. accepted distinguishes native 0 from -1 for the caller's
   retry bookkeeping; the fame delta is zero but native bounds still apply.
   source_job is the resolved actor's raw job. Returns 1 handled, -1 invalid. */
int cg_battle_skill_attack_fame(cg_battle_runtime *battle, int attacker_position, int target_position,
                                int32_t source_job, const cg_battle_character_access *characters,
                                const cg_battle_fame_context *context, int *accepted);
int cg_battle_skill_escape_fame(cg_battle_runtime *battle, int position,
                                const cg_battle_character_access *characters, const cg_job_table *jobs,
                                const cg_battle_fame_context *context, int *accepted);
int cg_battle_skill_capture_fame(cg_battle_runtime *battle, int position, int target,
                                const cg_battle_character_access *characters,
                                const cg_battle_fame_context *context);

/* Native 0x1400d36d0 mode 7, as invoked by support skills for job 130. */
int cg_battle_skill_support_fame(cg_battle_runtime *battle, cg_character_runtime *owner,
                                const cg_battle_fame_context *context);
int cg_battle_skill_status_fame(cg_battle_runtime *battle, cg_character_runtime *owner,
                                const cg_battle_fame_context *context);
int cg_battle_skill_random_fame(cg_battle_runtime *battle, cg_character_runtime *owner,
                                  const cg_battle_fame_context *context);
int cg_battle_skill_revive_fame(cg_battle_runtime *battle, cg_character_runtime *owner,
                                const cg_battle_fame_context *context);
/* Native 0x1402716d0 fame calls: support 0 before the header, 1 after the skill gates. */
int cg_battle_skill_heal_fame(cg_battle_runtime *battle, int caster_position, int target_position,
                                int support, const cg_battle_character_access *characters,
                                const cg_battle_fame_context *context);
/* Native mode 5; positions are resolved again through the roster, including riding substitution. */
int cg_battle_skill_death_fame(cg_battle_runtime *battle, int attacker_position, int victim_position,
                                const cg_battle_character_access *characters,
                                const cg_battle_fame_context *context);
/* Native mode 2, before death accounting. work_830 is the resolved victim's raw field. */
int cg_battle_skill_kill_fame(cg_battle_runtime *battle, int attacker_position, int victim_position,
                                int32_t work_830, const cg_battle_character_access *characters,
                                const cg_job_table *jobs, const cg_battle_fame_context *context);
/* Native 0x1400ec650 mode 11 for job field 0xdc == 70. */
int cg_battle_skill_magic_fame(cg_battle_runtime *battle, int caster_position, int target_position,
                                const cg_battle_character_access *characters,
                                const cg_battle_fame_context *context);
/* Native action-64 success mode 10, for job field 0xdc == 120. */
int cg_battle_skill_steal_fame(cg_battle_runtime *battle, int caster_position, int target_position,
                                const cg_battle_character_access *characters,
                                const cg_battle_fame_context *context);

typedef struct {
    int action;
    int tech;
    int32_t values[7];
    int32_t critical;
    /* Native 70c,710,714,718,724,728,72c,730. */
    int32_t modifiers[8];
} cg_battle_modifier_actor;

/* Native 0x1400e6460; call after base/stat recalculation, including when promoting a second action. */
int cg_battle_skill_modifiers(cg_battle_modifier_actor *actor, cg_character_runtime *owner,
                                const cg_battle_skill_context *context, int *attacks);
int cg_battle_skill_character_modifiers(int character, const cg_battle_skill_context *context, int *attacks);
/* Temporary modifier reset portion of 0x1400762b0; base stats are recalculated separately. */
int cg_battle_skill_clear_modifiers(int character, const cg_battle_skill_context *context);
int cg_battle_skill_experience_loss(int32_t current, int32_t rate, int type_state,
                                    int32_t *amount, int32_t *remaining);
int32_t cg_battle_skill_fp_damage(int32_t current_fp, int32_t rate, int32_t source_percent,
                                    int32_t target_percent, uint32_t target_flags);
/* Action 23: 1 FR: present, 0 absent, -1 invalid. Absent leaves rate unchanged. */
int cg_battle_skill_fp_rate(int character, const cg_battle_skill_context *context, int32_t *rate);
int cg_battle_skill_aid_rate(int grade, int preferred_job, int special_item, int job,
                            int32_t option, int32_t sequence, int32_t power, int32_t intelligence,
                            int32_t *rate);
int cg_battle_skill_aid_amount(int grade, int32_t option, int32_t power, int32_t intelligence,
                                int32_t *amount);
typedef struct {
    int32_t rate;
    uint32_t flags;
    int lethal;
    int reflected;
    int clear_effects;
    int nullified;
} cg_battle_death_attempt_result;

int cg_battle_skill_death_attempt(int32_t base, int32_t attacker_level, int32_t target_level,
                                    int target_kind, int32_t target_tag, uint32_t defense, int draw,
                                    cg_battle_death_attempt_result *result);
int cg_battle_skill_extort_rate(int grade, int32_t target_level, int equipment_blocked, int32_t *rate);
int cg_battle_skill_extort_rate_read(int character, int32_t target_level,
                                    const cg_battle_skill_context *context, int32_t *rate);
int32_t cg_battle_skill_level_rate(int32_t base, int32_t attacker_level, int32_t target_level,
                                    int target_kind, int32_t target_tag);
int32_t cg_battle_skill_modifier_rate(int32_t base, uint32_t equipment_flags, int32_t equipment_rate);
uint32_t cg_battle_skill_field_flags(int32_t effect, int32_t override);
int cg_battle_skill_reverse_draw(uint32_t (*random)(void *context), void *context, int *draw);
int cg_battle_skill_percent_options(int character, const cg_battle_skill_context *context,
                                    int32_t *scratch, int32_t *base, int32_t *bonus);
/* Native 0x1402ee690 actions 46/47, before the FP check. */
int cg_battle_skill_magic_attack_option(int character, const cg_battle_skill_context *context, int32_t *amount);
/* Action 82: initialize both scratch values to zero once before the target loop. */
int cg_battle_skill_direct_damage_option(int character, int32_t target_hp, int32_t maximum_hp,
                                           int32_t scratch[2], const cg_battle_skill_context *context,
                                           int32_t *amount);
typedef struct {
    int32_t target_mode;
    int32_t effect;
    int32_t duration;
    int32_t amount;
    int32_t turn_update;
    int branch;
    int draw;
} cg_battle_random_effect_options;

int cg_battle_skill_random_effect_options(int character, const cg_battle_skill_context *context,
                                            cg_battle_random_effect_options *result);
typedef struct {
    int32_t duration;
    int32_t rate;
} cg_battle_field_options;

int cg_battle_skill_field_options(int character, const cg_battle_skill_context *context,
                                    int32_t *scratch, cg_battle_field_options *result);
typedef struct {
    int32_t code;
    int32_t image;
    int32_t level;
    int32_t effect;
    int32_t override;
} cg_battle_skill_status_visual_result;

int cg_battle_skill_status_visual(int32_t effect, int32_t override, int32_t grade, int client_version,
                                    cg_battle_skill_status_visual_result *result);
int cg_battle_skill_status_visual_read(int character, int client_version,
                                        const cg_battle_skill_context *context,
                                        cg_battle_skill_status_visual_result *result);
int cg_battle_skill_surgery_band(int32_t injury);
int cg_battle_skill_surgery_rate(int grade, int band, int preferred_job, int special_item, int job,
                                int32_t option, int32_t sequence, int32_t power, int32_t intelligence,
                                int32_t *rate);
int cg_battle_skill_surgery_amount(int grade, int32_t option, int32_t power, int32_t intelligence,
                                    int32_t *amount);
typedef struct {
    int slot;
    int tech;
    int32_t grade;
    int32_t rate;
} cg_battle_escape_skill_result;

int cg_battle_skill_escape_rate(int character, const cg_battle_skill_context *context,
                                cg_battle_escape_skill_result *result);
typedef struct {
    int tech;
    int32_t grade;
} cg_battle_assassination_skill_result;

/* The native pet branch reuses the outer skill slot rather than the reverse-scan index.
   Returns 1 selected, 0 absent, -1 invalid; pet_slot is ignored for players. */
int cg_battle_skill_assassination_select(int character, int pet_slot, int maximum_grade,
                                           const cg_battle_skill_context *context,
                                           cg_battle_assassination_skill_result *result);
int cg_battle_skill_assassination_rate(int character, const cg_battle_assassination_skill_result *selected,
                                         int32_t target_level, int battle_type, float other_job_rate,
                                         const cg_battle_skill_context *context, int32_t *rate);
int cg_battle_skill_life_drain(int32_t damage, int32_t target_hp, int32_t current_hp,
                                int32_t maximum_hp, int32_t rate, int32_t limit,
                                int32_t *amount, int32_t *after);

#endif
