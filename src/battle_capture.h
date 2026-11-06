#ifndef CG_BATTLE_CAPTURE_H
#define CG_BATTLE_CAPTURE_H

#include "character_pool.h"
#include "enemy_ai.h"
#include "battle_enemy.h"

typedef struct {
    int32_t card_roll;
    int32_t resistance;
    int32_t skill_bonus;
    int32_t work_708;
    int32_t rarity_rate;
    int32_t level;
    int32_t hp;
    int32_t maximum_hp;
    int preferred_job;
    int32_t ordinary_job_divisor;
    int32_t ordinary_level_one_limit;
} cg_battle_capture_values;

/* First skill 69 slot, highest eligible tech with AR:, including suit adjustment. */
int cg_battle_capture_skill_bonus(const cg_character_runtime *owner,
                                    const cg_skill_table *skills, const cg_job_table *jobs,
                                    const cg_tech_table *techs,
                                    const cg_character_skill_option_context *options,
                                    int32_t *bonus, int *selected_suit);
/* Native 0x1400fdb10 probability only; eligibility and capture transfer are separate. */
int cg_battle_capture_rate(const cg_battle_capture_values *values, int32_t *rate);
int cg_battle_capture_roll(const cg_battle_capture_values *values,
                            cg_enemy_ai_random random, void *context,
                            int32_t *rate, int *captured);

typedef struct {
    int number;
    const cg_character_pet_source *source;
    int enabled;
    uint32_t flags;
    int32_t resistance;
    int32_t maximum_hp;
} cg_battle_capture_target;

typedef struct {
    const cg_enemy_base_table *bases;
    const cg_skill_table *skills;
    const cg_job_table *jobs;
    const cg_tech_table *techs;
    const cg_character_skill_option_context *options;
    const int32_t *preferred_jobs;
    size_t preferred_job_count;
    const int32_t *rarity_rates;
    const int32_t *ordinary_divisors;
    size_t rarity_count;
    int32_t ordinary_level_one_limit;
    const cg_character_pet_creation_context *creation;
    const cg_character_stat_tables *stats;
    const cg_suit_table *suits;
    const cg_character_suit_limits *limits;
    const cg_character_pet_loyalty_context *loyalty;
    const cg_character_item_consumption_context *consumption;
    int32_t current_time;
    cg_enemy_ai_random random;
    void *random_context;
    void (*leave)(void *context, int battle, int target);
    void (*capture_experience)(void *context, cg_character_runtime *owner, int target);
    void (*captured)(void *context, cg_character_runtime *owner, int slot, int target);
    void (*skill_used)(void *context, cg_character_runtime *owner, int skill_slot);
    void (*result)(void *context, cg_character_runtime *owner, int target, int captured);
    void *context;
    void (*created)(void *context, cg_character_runtime *owner, int slot, int target);
    void (*creation_failed)(void *context, cg_character_runtime *owner);
    void (*card_deleted)(void *context, const cg_character_runtime *owner, int32_t item_id);
    void *card_deleted_context;
} cg_battle_capture_context;

typedef struct {
    int32_t preferred_jobs[512];
    int32_t rarity_rates[3];
    int32_t ordinary_divisors[3];
} cg_battle_capture_config;

/* Keep storage alive while the capture context uses the loaded values. */
int cg_battle_capture_load_config(const char *path, cg_battle_capture_config *storage,
                                    cg_battle_capture_context *context);
struct cg_primary_config;
int cg_battle_capture_configure(const struct cg_primary_config *primary,
                                    cg_battle_capture_config *storage, cg_battle_capture_context *context);

/* Returns 1 processed, 0 outside a battle command, -1 invalid configuration. */
int cg_battle_capture_use_card(cg_character_pool *pool, int number, int card_slot,
                                const cg_battle_capture_target *target,
                                const cg_battle_capture_context *context);

int cg_battle_capture_enemy_card(cg_character_pool *pool, int number, int card_slot,
                                const cg_battle_enemy *enemy, const cg_battle_capture_context *context);
int cg_battle_capture_output(cg_battle_output *output, int position, int target, int captured);
int cg_battle_capture_consume_card(cg_character_pool *pool, int owner, int slot,
                                    const cg_battle_capture_context *context);

typedef struct {
    const cg_battle_capture_context *capture;
    cg_battle_runtime *battle;
    const cg_battle_character_access *characters;
    cg_battle_enemy_store *enemies;
    cg_item_pool *items;
    int maximum_items;
    cg_battle_output *output;
    const cg_battle_fame_context *fame;
    const cg_battle_skill_experience_context *experience;
    int (*created)(void *context, int owner, int slot, int target);
    int (*creation_failed)(void *context, int owner);
    int (*pet_changed)(void *context, int owner, int slot, uint32_t flags);
    int (*pet_status)(void *context, int owner, int slot);
    int (*pet_skills)(void *context, int owner, int slot);
    void *context;
} cg_battle_capture_execution_context;

typedef struct {
    int position;
    int target;
    int pet_slot;
    int captured;
    int failed;
    int finished;
} cg_battle_capture_execution_result;

int cg_battle_capture_execute(int owner, int target, int card_slot,
                                const cg_battle_capture_execution_context *context,
                                cg_battle_capture_execution_result *result);

#endif
