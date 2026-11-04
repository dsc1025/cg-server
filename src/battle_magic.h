#ifndef CG_BATTLE_MAGIC_H
#define CG_BATTLE_MAGIC_H

#include "battle_damage.h"
#include "battle_hit.h"
#include "battle_skill.h"
#include "battle_target.h"
#include "battle_output.h"
#include "battle_ai.h"
#include "rss_table.h"

typedef struct {
    int32_t power;
    int32_t spirit;
    int32_t spirit_rate;
} cg_battle_magic_parameters;

typedef struct {
    int number;
    int kind;
    int tribe;
    int effective_tribe;
    int action;
    int default_pet;
    int treatment;
    int32_t power;
    int32_t defense;
    int32_t critical;
    int32_t critical_bonus;
    int32_t luck;
    const cg_battle_effects *effects;
    cg_battle_elements elements;
    int32_t spirit;
    int32_t magic_bonus;
    int32_t magic_resistance;
    int32_t rider_magic_bonus;
    int riding;
} cg_battle_magic_actor;

typedef struct {
    cg_battle_damage_context damage;
    const int32_t (*treatments)[20];
    size_t treatment_count;
    int critical_enabled;
    int32_t critical_rate_scale;
    float critical_damage_rate;
    int32_t attacker_rate;
    int32_t defender_rate;
} cg_battle_magic_context;

typedef struct {
    int32_t damage;
    int critical;
} cg_battle_magic_result;

typedef struct {
    int position;
    int32_t damage;
    uint32_t flags;
} cg_battle_magic_reflection;

typedef struct {
    cg_battle_magic_reflection entries[20];
    size_t count;
    int32_t total;
} cg_battle_magic_reflections;

typedef struct {
    int32_t damage;
    uint32_t flags;
    int hit_result;
    int deferred;
    /* -1 none, 0 ordinary death, 1 fly-away; accounting and injury follow this phase. */
    int death_mode;
} cg_battle_magic_hit_result;

typedef struct {
    cg_battle_runtime *battle;
    const cg_battle_target_context *targets;
    const cg_battle_skill_context *skills;
    const cg_battle_fame_context *fame;
    cg_battle_output *output;
    int animation;
    const char *caster_name;
    const char *blocked_format;
} cg_battle_magic_start_context;

typedef struct {
    int caster;
    int positions[21];
    int target_count;
} cg_battle_magic_start_result;

typedef struct {
    int type;
    uint32_t type_flags;
    int weapon_class;
    uint32_t class_flags;
    int animation;
} cg_battle_magic_weapon;

/* 0x1400c85e0 / 0x1400c88c0. Initialize animation from the current command;
   ordinary weapon types preserve it, matching the native animation global. */
int cg_battle_magic_weapon_read(int number, const cg_battle_ai_context *context,
                                cg_battle_magic_weapon *weapon);

/* 0x1400ec650 header, silence gate, target expansion and mode-11 fame.
   FP payment and the final FF belong after target/reflection processing.
   Returns 1 ready, 0 blocked/empty, -1 invalid. */
int cg_battle_magic_start(int position, const cg_battle_magic_start_context *context,
                            cg_battle_magic_start_result *result);
/* 0x1400ec650 tail, once after targets and combined reflection. Empty/blocked starts
   return 0; a completed tail returns 1, invalid configuration returns -1. */
int cg_battle_magic_finish(const cg_battle_magic_start_result *started,
                            const cg_battle_magic_start_context *context,
                            const cg_battle_skill_experience_context *experience);

int cg_battle_magic_character_read(cg_character_pool *pool, int number,
                                    const cg_battle_magic_parameters *parameters,
                                    const cg_battle_effects *effects, cg_battle_magic_actor *out);
/* Unscaled native critical rate before ec650's configuration scaling and draw. */
int32_t cg_battle_magic_critical_rate(const cg_battle_magic_actor *actor, int weapon_type,
                                        uint32_t weapon_type_flags, int weapon_class,
                                        uint32_t weapon_class_flags);

/* Native 0x1400ec650 defaults before AR:/MND:/MR: and suit adjustments. */
int cg_battle_magic_defaults(int32_t tech_level, int32_t maximum_level, cg_battle_magic_parameters *out);
/* Resolve for each valid target, matching the native option/suit random-source order. */
int cg_battle_magic_parameters_read(int number, int32_t maximum_level,
                                    const cg_battle_skill_context *context, cg_battle_magic_parameters *out);
int32_t cg_battle_magic_power(const cg_battle_magic_parameters *parameters, int32_t spirit,
                                int32_t bonus, const cg_battle_effects *effects);
int32_t cg_battle_magic_defense(int32_t defense, int32_t bonus, const cg_battle_effects *effects);
/* Native 0x140272850 spirit-ratio multiplier for actions 46/47. */
float cg_battle_magic_attack_spirit_rate(int kind, int32_t attacker_spirit, int32_t defender_spirit);
typedef struct {
    int32_t player_spirit_base;
    int32_t player_spirit_step;
    int32_t other_spirit_base;
    int32_t other_spirit_step;
    int32_t bonus_base;
    int32_t bonus_step;
    float player_spirit_limit;
    float player_bonus_limit;
    float other_spirit_limit;
    float riding_bonus_limit;
} cg_battle_magic_attack_rates;

/* Native startup defaults; preserves random sources and treatment tables. */
int cg_battle_magic_attack_defaults(cg_battle_magic_attack_rates *rates, cg_battle_magic_context *calculation,
                                      cg_battle_damage_context *relation);

/* Native 0x140272850 through base damage, excluding Lua. bonus values are raw work_85c. */
int cg_battle_magic_attack_amount(int kind, int32_t spirit, int32_t target_spirit,
                                    int32_t tech, int32_t grade, int32_t bonus, int riding,
                                    int32_t rider_bonus, int32_t base,
                                    const cg_battle_magic_attack_rates *rates, int32_t *amount);
int cg_battle_magic_attack_elements(int32_t effect, const int32_t own[4], int reverse, float out[4]);
int cg_battle_magic_attack_elements_read(int character, const int32_t own[4], int reverse,
                                            const cg_battle_skill_context *skills, float out[4]);
int cg_battle_magic_attack_prepare_elements(const cg_battle_magic_actor *attacker,
                                              const cg_battle_magic_actor *defender,
                                              const cg_battle_skill_context *skills,
                                              const cg_battle_damage_context *context,
                                              float source[4], float target[4]);
/* 0x1400d0f20, using raw actor elements and its independent rate/limit configuration. */
int cg_battle_magic_attack_relation(const cg_battle_elements *attacker, const cg_battle_elements *defender,
                                      const cg_battle_damage_context *context, int32_t *out);
/* Elements already include reversal and treatment; before field and target resistance. */
int cg_battle_magic_attack_element_damage(int32_t base, int32_t relation_rate, int32_t tribe_rate,
                                            int attacker_kind, int defender_kind,
                                            const float attacker[4], const float defender[4],
                                            const cg_battle_damage_context *context, int32_t *out);
int cg_battle_magic_attack_field_damage(const cg_battle_elements *defender, const cg_battle_runtime *battle,
                                          int32_t damage, const cg_battle_damage_context *context, float *out);
int cg_battle_magic_attack_resistance(int attacker_kind, int target_kind, int32_t tech, int32_t grade,
                                        int32_t resistance, const cg_rss_table *table,
                                        cg_enemy_ai_random random, void *random_context,
                                        float *damage, int32_t *rate);
/* After RSS resistance; scale is the native global damage multiplier.
   Initialize context rates to 100 before the target loop. */
int cg_battle_magic_attack_finish_damage(const cg_battle_magic_actor *attacker,
                                            const cg_battle_magic_actor *defender, float damage,
                                            float scale, int32_t critical_rate,
                                            cg_battle_magic_context *context, cg_battle_magic_result *out);
int cg_battle_magic_attack_target_damage(const cg_battle_magic_actor *attacker,
                                            const cg_battle_magic_actor *defender, int32_t tech, int32_t grade,
                                            int32_t resistance, int32_t damage, const cg_battle_runtime *battle,
                                            const cg_rss_table *rss, float scale, int32_t critical_rate,
                                            cg_battle_magic_context *context, cg_battle_magic_result *out);
typedef struct {
    const cg_battle_runtime *battle;
    const cg_battle_skill_context *skills;
    const cg_rss_table *rss;
    cg_battle_magic_context *calculation;
    int32_t tech;
    int32_t grade;
    const cg_battle_damage_context *relation;
    int32_t tribe_rate;
    int32_t critical_rate;
    float scale;
    const cg_battle_magic_attack_rates *rates;
} cg_battle_magic_attack_calculation_context;

/* base is the command option value; HP application follows. */
int cg_battle_magic_attack_calculate(const cg_battle_magic_actor *attacker,
                                        const cg_battle_magic_actor *defender, int32_t base,
                                        const cg_battle_magic_attack_calculation_context *context,
                                        cg_battle_magic_result *out);
/* 0x140272850 ordinary application path; combined reflections use a separate phase. */
int cg_battle_magic_attack_hit(cg_battle_hit_actor *caster, cg_battle_hit_actor *target,
                                const cg_battle_magic_result *calculated, int32_t equipment_rate,
                                const cg_battle_hit_context *context, cg_battle_magic_hit_result *out);
int cg_battle_magic_attack_apply(cg_battle_hit_actor *caster, cg_battle_hit_actor *target, int position,
                                    const cg_battle_magic_result *calculated, int32_t equipment_rate,
                                    int combined_reflections, cg_battle_magic_reflections *reflections,
                                    const cg_battle_hit_context *context, cg_battle_magic_hit_result *out);
/* Combined 0x140272850 reflection HP phase; 0 empty, 1 applied, -1 invalid. */
int cg_battle_magic_attack_finish_reflections(const cg_battle_magic_reflections *reflections,
                                                cg_battle_hit_actor *caster, const cg_battle_hit_context *context,
                                                cg_battle_magic_hit_result *out);
int cg_battle_magic_attack_output_reflections(const cg_battle_magic_reflections *reflections,
                                                uint32_t outcome_flags, uint32_t last_durability_flags,
                                                cg_battle_output *output);
/* 0x1400e6ef0: consumes the initial draw even for one entry; swaps positions only. */
int cg_battle_magic_attack_reflection_recipient(cg_battle_magic_reflections *reflections,
                                                  uint32_t (*random)(void *context), void *context);
/* Through native 0x1400d1500 field adjustment in 0x1400ec650. Power and defense
   already include their temporary modifiers; guard and target-count scaling follow. */
int cg_battle_magic_base(const cg_battle_magic_actor *attacker, const cg_battle_magic_actor *defender,
                            int32_t tribe_rate, const cg_battle_damage_context *context, int32_t *out);
/* Initialize attacker_rate and defender_rate to 100 before the target loop. */
int cg_battle_magic_damage(const cg_battle_magic_actor *attacker, const cg_battle_magic_actor *defender,
                            int target_count, int32_t tribe_rate, int32_t critical_rate,
                            cg_battle_magic_context *context, cg_battle_magic_result *out);
/* Initialize reflections to zero before the target loop. Individual damage values
   remain unchanged when the combined reflection is applied to the caster. */
int cg_battle_magic_record_reflection(cg_battle_magic_reflections *reflections, int position,
                                        int32_t damage, uint32_t flags);
int cg_battle_magic_finish_reflections(cg_battle_magic_reflections *reflections, cg_battle_hit_actor *caster,
                                        const cg_battle_hit_context *context, int32_t *flags);
/* ec650 deferred result replay, after reflected-death and final durability phases.
   outcome_flags is 1 for a surviving caster, otherwise the prepared death flags.
   Returns the emitted fragment count, or -1 invalid; full buffers drop fragments. */
int cg_battle_magic_output_reflections(const cg_battle_magic_reflections *reflections,
                                        uint32_t outcome_flags, uint32_t last_durability_flags,
                                        cg_battle_output *output);
int cg_battle_magic_hit(cg_battle_hit_actor *caster, cg_battle_hit_actor *target, int position,
                            const cg_battle_magic_result *calculated, int32_t equipment_rate,
                            cg_battle_magic_reflections *reflections, const cg_battle_hit_context *context,
                            cg_battle_magic_hit_result *out);

#endif
