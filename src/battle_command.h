#ifndef CG_BATTLE_COMMAND_H
#define CG_BATTLE_COMMAND_H

#include "battle_effects.h"
#include "enemy_ai.h"
#include "tech_data.h"

typedef struct {
    int action[2];
    int32_t tech_speed[2];
    int32_t agility;
    int32_t luck;
    int32_t hp;
    int32_t fp;
    int32_t maximum_hp;
    int32_t maximum_fp;
    const cg_battle_effects *effects;
} cg_battle_speed_actor;

/* Native 0x1400ceeb0; tech_speed is the resolved AS: option including suit effects. */
int cg_battle_action_speed(const cg_battle_speed_actor *actor, int secondary, int mode,
                            int32_t threshold, float excess_rate, cg_enemy_ai_random random,
                            void *context, int32_t *speed);
int cg_battle_command_target_allowed(int target, uint32_t flags);
/* c8ed0 pet slots before c70d0 and battle-wide skill restrictions. */
int cg_battle_command_pet_skill_base_mask(const int32_t techniques[10], int weapon_type, uint32_t weapon_flags,
                                            uint32_t sealed, const cg_tech_table *techs,
                                            const cg_skill_table *skills, uint32_t *mask);
int cg_battle_command_restrict_skill_mask(int kind, const int32_t *ids, size_t count, uint32_t restriction_flags,
                                            int force, uint32_t incoming, uint32_t *mask);
int cg_battle_command_pet_skill_mask(const int32_t techniques[10], int weapon_type, uint32_t weapon_flags,
                                       uint32_t sealed, uint32_t battle_flags, uint32_t restriction_flags, int force,
                                       const cg_tech_table *techs,
                                       const cg_skill_table *skills, uint32_t *mask);
typedef struct {
    int job;
    int weapon_type;
    /* Type-property flags for weapon_type, or native fallback type 7 when negative. */
    uint32_t weapon_flags;
    int skill_8_allowed;
    int category_4_allowed;
} cg_battle_command_player_skill_state;

/* c8990 after resolving the skill-8 equipment and category-4 riding predicates. */
int cg_battle_command_player_skill_base_mask(const int32_t *ids, size_t count,
                                               const cg_battle_command_player_skill_state *state,
                                               const cg_skill_table *skills, const cg_job_table *jobs, uint32_t *mask);
int cg_battle_command_player_skill_mask(const int32_t *ids, size_t count,
                                          const cg_battle_command_player_skill_state *state,
                                          uint32_t sealed, uint32_t battle_flags, uint32_t restriction_flags,
                                          int force, int battle_type,
                                          int inventory_space, const cg_skill_table *skills,
                                          const cg_job_table *jobs, uint32_t *mask);
/* c8ed0 replaces byte 1 for weapon properties 10/20/40 and types 5/6. */
uint32_t cg_battle_command_player_weapon_flags(uint32_t incoming, uint32_t side_flags, uint32_t data_flags,
                                                 const cg_battle_effects *effects, int weapon_type,
                                                 uint32_t weapon_flags);

typedef struct {
    int present;
    int32_t level;
    uint32_t flags;
} cg_battle_escape_opponent;

int32_t cg_battle_escape_rate(int kind, int32_t attempts, int32_t level, int32_t luck,
                                int32_t enemy_base, const cg_battle_escape_opponent opponents[10]);
int cg_battle_surprise(int32_t luck, float own_level, float opposing_level, int32_t equipment_bonus,
                          cg_enemy_ai_random random, void *context);

#endif
