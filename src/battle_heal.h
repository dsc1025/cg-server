#ifndef CG_BATTLE_HEAL_H
#define CG_BATTLE_HEAL_H

#include "battle_effects.h"
#include "enemy_ai.h"
#include "battle_status.h"
#include "battle_target.h"
#include "battle_skill.h"
#include "battle_enemy.h"

#include <stddef.h>

typedef struct {
    int caster;
    const cg_battle_runtime *battle;
    const cg_battle_skill_context *skills;
    float loyalty_job_rate;
} cg_battle_heal_credit_context;

typedef struct {
    int type_state;
    int treatment;
    int32_t rate;
    const int32_t (*treatments)[20];
    size_t treatment_count;
    cg_enemy_ai_random random;
    void *context;
    const cg_battle_heal_credit_context *credit;
} cg_battle_heal_context;

typedef struct {
    cg_character_pool *characters;
    int (*read)(void *context, int number, cg_battle_status_actor *out);
    int (*write)(void *context, const cg_battle_status_actor *actor);
    void *context;
    void (*healed)(void *context, int number, int resource, int32_t amount);
    void *healed_context;
} cg_battle_heal_access;

typedef struct {
    cg_battle_runtime *battle;
    const cg_battle_target_context *targets;
    const cg_battle_skill_context *skills;
    const cg_battle_fame_context *fame;
    const cg_battle_skill_experience_context *experience;
    const cg_battle_heal_access *access;
    cg_battle_heal_context calculation;
    cg_battle_output *output;
    int animation;
    float loyalty_job_rate;
    const char *caster_name;
    const char *blocked_format;
    int (*percent_message)(void *context, int battle, int character, int32_t amount);
    void *percent_context;
} cg_battle_heal_execution_context;

/* Native 0x1402716d0 command body; FP payment and skill experience belong to its caller. */
int cg_battle_heal_execute(int position, int target, int resource, int32_t base, int32_t bonus,
                            const cg_battle_heal_execution_context *context);
/* Native 0x1402ee690 action 45, including parameter options, FP and skill experience. */
int cg_battle_heal_skill_dispatch(int position, const cg_battle_heal_execution_context *context);
int cg_battle_heal_percent_dispatch(int position, const cg_battle_heal_execution_context *context,
                                    cg_battle_enemy_store *enemies, int32_t *scratch);
/* Native 0x14026fcd0 calculation, excluding Lua; riding selects the pet/rider branch. */
int cg_battle_heal_percent_amount(int32_t base, int32_t bonus, int32_t current_hp,
                                    int32_t maximum_hp, int riding, int32_t riding_maximum_hp,
                                    cg_enemy_ai_random random, void *random_context,
                                    int32_t *amount, int32_t *after);
int cg_battle_heal_percent_target(cg_character_pool *characters, cg_battle_enemy_store *enemies,
                                    int number, int32_t base, int32_t bonus,
                                    cg_enemy_ai_random random, void *random_context, int32_t *amount);
int cg_battle_heal_revive_amount(int mode, int32_t base, int32_t bonus, int32_t current_hp,
                                int32_t maximum_hp, int32_t recovery, const cg_battle_effects *effects,
                                cg_enemy_ai_random random, void *random_context,
                                int32_t *display_hp, int32_t *after);
int cg_battle_heal_revive_soul(cg_character_pool *characters, int number, int *restored);
int cg_battle_heal_revive_credit(int caster, int target, const cg_battle_runtime *battle,
                                cg_battle_enemy_store *enemies, const cg_battle_skill_context *skills,
                                float loyalty_job_rate);
int cg_battle_heal_random_revive_amount(int32_t maximum_hp, uint32_t (*random)(void *context),
                                          void *context, int32_t *amount);
int cg_battle_heal_random_revive_credit(int caster, int target_kind, const cg_battle_runtime *battle,
                                          cg_battle_enemy_store *enemies, const cg_battle_skill_context *skills);
typedef struct {
    int32_t display_hp;
    int32_t hp;
    uint32_t flags;
} cg_battle_revive_result;

int cg_battle_heal_revive_target(cg_character_pool *characters, cg_battle_enemy_store *enemies,
                                int number, int mode, int32_t base, int32_t bonus,
                                const cg_battle_effects *effects, cg_enemy_ai_random random,
                                void *random_context, cg_battle_revive_result *result);
/* Battle portion of 0x1400fd800 for a player's carried recovery item. */
int cg_battle_heal_item_dispatch(int position, int slot, int32_t current_time,
                                const cg_character_item_consumption_context *consumption,
                                const cg_battle_heal_execution_context *context);

/* Native 0x1402716d0 single-target calculation, excluding Lua. Initialize rate to 100
   before the target loop; resource 1 selects FP, other values select HP. */
int cg_battle_heal_amount(int skill, int resource, int32_t base, int32_t bonus,
                            int target_type, int32_t recovery, const cg_battle_effects *effects,
                            cg_battle_heal_context *context, int32_t *amount, uint32_t *flags);
int32_t cg_battle_heal_apply(int32_t current, int32_t maximum, int32_t amount);
int cg_battle_heal_sacrifice_target(cg_character_pool *characters, cg_battle_enemy_store *enemies,
                                      int number, int32_t amount);
int cg_battle_heal_random_full_target(cg_character_pool *characters, cg_battle_enemy_store *enemies,
                                        int number, int32_t *amount);
int cg_battle_heal_credit(int target, const cg_battle_heal_credit_context *context);
/* Native skill gates after the SKL header: 1 allowed, 0 blocked, -1 invalid. */
int cg_battle_heal_allowed(int caster, int target, cg_battle_runtime *battle,
                            const cg_battle_barrier_context *barriers, const char *name,
                            const char *blocked_format, cg_battle_output *output);
int cg_battle_heal_target(int number, int skill, int resource, int32_t base, int32_t bonus,
                            const cg_battle_effects *effects, cg_battle_heal_context *context,
                            const cg_battle_heal_access *access, int32_t *amount, uint32_t *flags);
/* Target/result portion of 0x1402716d0, on the previously selected, -1-terminated targets.
   Returns the processed count, or -1 on invalid input; prior writes are retained. */
int cg_battle_heal_group(const int positions[21], int skill, int resource, int32_t base, int32_t bonus,
                            const cg_battle_target_context *targets, cg_battle_heal_context *context,
                            const cg_battle_heal_access *access, cg_battle_output *output);

#endif
