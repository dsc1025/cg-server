#ifndef CG_CHARACTER_SKILLS_H
#define CG_CHARACTER_SKILLS_H

#include "character_relations.h"
#include "character_login_state.h"
#include "skill_data.h"
#include "skill_exp.h"
#include "tech_data.h"
#include "message_file.h"
#include "world_protocol.h"
#include "suit_data.h"
#include "character_items.h"
#include "skill_group.h"

#include <stdint.h>

typedef struct {
    int32_t slot;
    int32_t id;
    int32_t level;
    int32_t experience;
    int32_t sequence;
    int32_t experience_adjustment;
    int32_t cost_adjustment;
} cg_character_skill;

typedef struct {
    int changed;
    int level_changed;
    int refresh;
    int32_t bonuses[3];
} cg_character_skill_experience_result;

int cg_character_skill_experience_amount(const cg_character_login_state *owner,
                                            const cg_skill_record *definition, float base,
                                            int fever_active, int32_t *out);
/* Returns 0 with no known skills, 1 selected, 2 capped, or negative for invalid input. */
int cg_character_skill_item_select(const cg_character_login_state *owner, const cg_character_skill *skills,
                                    size_t count, const cg_skill_table *definitions, const cg_job_table *jobs,
                                    int32_t maximum_level, cg_item_template_random random, void *context, int *slot);
int cg_character_skill_add_experience(cg_character_login_state *owner, cg_character_skill *skill,
                                        const cg_skill_table *definitions, const cg_job_table *jobs,
                                        const cg_skill_exp_table *experience, int32_t amount,
                                        cg_character_skill_experience_result *result);

typedef struct {
    const cg_skill_table *skills;
    const cg_job_table *jobs;
    const cg_tech_table *techs;
    const cg_message_file *messages;
    int tech_limit;
    int32_t equipment_limit;
    int32_t level_limit;
} cg_character_skill_view_context;

typedef struct {
    const cg_suit_record *suit;
    const cg_tech_record *replacement;
} cg_character_skill_suit;

typedef struct {
    const cg_suit_table *suits;
    const int32_t *active;
    size_t count;
    /* printf arguments: cost (int, string), replacement (int, string, string). */
    const char *cost_format;
    const char *replacement_format;
    const char *name_marker;
    int client_kind;
} cg_character_skill_display_context;

typedef struct {
    const cg_suit_table *suits;
    const int32_t *active;
    size_t count;
    int (*random)(void *context, int minimum, int maximum);
    void *context;
} cg_character_skill_option_context;

int cg_character_skill_option_value(const cg_character_login_state *owner, const cg_tech_record *tech,
                                    const char *marker, int32_t base, const cg_character_skill_option_context *options,
                                    int32_t *value, int *selected_suit);
int cg_character_riding_rate(const cg_character_login_state *owner, const cg_tech_record *tech,
                                const cg_character_skill_option_context *options, int32_t *rate, int *selected_suit);
int cg_character_riding_steps(const cg_character_login_state *owner, const cg_tech_record *tech,
                                int32_t loyalty, const cg_character_skill_option_context *options,
                                int32_t *steps, int *selected_suit);
int cg_character_skill_fp_cost(const cg_character_login_state *owner, const cg_character_skill *runtime,
                                size_t count, const cg_skill_table *definitions, const cg_tech_record *tech,
                                int32_t *cost);

/* tech_ids is the actual runtime list for the owner's first skill 71 slot. */
int cg_character_pet_skill_cost_rate(const cg_character_login_state *owner,
                                    const cg_skill_table *skills, const cg_job_table *jobs,
                                    const cg_tech_table *techs, const int32_t *tech_ids,
                                    size_t count, int32_t level_limit,
                                    const cg_character_skill_option_context *options,
                                    int32_t *rate, int *selected_suit);

int cg_character_skill_read(const cg_character_snapshot *row, cg_character_skill *out);
int cg_character_skill_write(const cg_character_skill *skill, cg_character_snapshot **out);
int cg_character_skills_write(const cg_character_skill *skills, size_t count,
                                const cg_character_rows *retained, cg_character_rows **out);
int cg_character_skill_summary_view(const cg_character_login_state *state,
                                    const cg_character_skill *skill, const cg_skill_table *skills,
                                    const cg_job_table *jobs, const cg_skill_exp_table *experience,
                                    cg_world_skill_summary *out);
/* Caller frees the owned slot array. */
int cg_character_skills_load(const cg_character_rows *rows, int slot_limit,
                                cg_character_skill **out);
/* Returns 1 found, 0 absent, -1 invalid; the last matching row wins. */
int cg_character_skills_find(const cg_character_rows *rows, int slot, int slot_limit,
                                cg_character_skill *out);
int cg_character_skill_prepare(cg_character_skill *skill, const cg_skill_table *skills,
                                const cg_job_table *jobs, const cg_skill_exp_table *experience,
                                int job_id);
/* Rebuilds effects 1, 2 and 24; modes are native work fields 720 and 718. */
int cg_character_skills_equipment_adjustments(cg_character_skill *skills, size_t count,
                                            const cg_character_item *const *equipment,
                                            const int *participating, size_t equipment_count,
                                            const cg_skill_table *definitions,
                                            const cg_skill_group_table *groups,
                                            int experience_mode, int cost_mode);
int cg_character_skill_techs(const cg_character_skill *skill, const cg_skill_table *skills,
                                const cg_job_table *jobs, const cg_tech_table *techs,
                                int job_id, int tech_limit, int32_t *ids,
                                size_t capacity, size_t *count);
int cg_character_skill_refresh_techs(const cg_character_skill *skill, const cg_skill_table *skills,
                                        const cg_job_table *jobs, const cg_tech_table *techs,
                                        int job_id, int tech_limit, int32_t *ids, size_t capacity, size_t *count,
                                        int (*learn_recipe)(void *context, int id), void *context);
int cg_character_skill_level_numbers(const cg_character_login_state *state,
                                        const cg_character_skill *skill,
                                        const cg_skill_table *skills, const cg_job_table *jobs,
                                        const cg_tech_record *tech, int32_t equipment_limit,
                                        int32_t level_limit, int32_t out[4]);
/* Caller frees the levels and applies active suit text adjustments before encoding. */
int cg_character_skill_base_levels(const cg_character_login_state *state,
                                    const cg_character_skill *skill,
                                    const cg_character_skill_view_context *context,
                                    cg_world_skill_level **out, size_t *count);
int cg_character_skill_levels(const cg_character_login_state *state,
                                const cg_character_skill *skill,
                                const cg_character_skill_view_context *context,
                                const cg_character_skill_display_context *display,
                                cg_world_skill_level **out, size_t *count);
/* Returns 1 matched, 0 absent, -1 invalid; returned records are borrowed. */
int cg_character_skill_suit_match(const cg_suit_table *suits, const int32_t *active,
                                    size_t count, const cg_tech_table *techs,
                                    const cg_tech_record *tech, cg_character_skill_suit *out);
int cg_character_skill_suit_text(const cg_tech_record *tech,
                                    const cg_tech_table *techs, const cg_message_file *messages,
                                    const cg_character_skill_display_context *display,
                                    cg_world_skill_level *level);

typedef struct {
    int32_t base;
    int32_t scale;
    int32_t divisor;
    int fever_active;
} cg_character_recipe_experience_context;

int cg_character_recipe_experience(const cg_character_login_state *owner,
                                    const cg_character_skill *skill, const cg_skill_record *definition, int32_t learned_level,
                                    const cg_item_recipe *recipe, int32_t recipe_index, int32_t product_rank,
                                    int32_t job_limit, const cg_character_recipe_experience_context *context,
                                    int32_t *out);
typedef struct {
    int32_t recipe_id;
    int32_t slots[6];
    size_t count;
} cg_character_recipe_request;

int cg_character_gather_fame(cg_character_login_state *owner, const cg_skill_record *definition,
                                int success, int32_t maximum_fame, int32_t *activity, int *check_titles);
int cg_character_item_work_fame(cg_character_login_state *owner, const cg_skill_record *definition,
                                    int success, int32_t maximum_fame, int32_t *activity, int *check_titles);
int cg_character_recipe_fame(cg_character_login_state *owner, const cg_skill_record *definition,
                                int32_t product_rank, int32_t level, int success, int32_t maximum_fame,
                                int32_t *activity, int *check_titles);
int cg_character_recipe_parse(const char *argument, cg_character_recipe_request *out);
int32_t cg_character_recipe_level(int32_t learned, int32_t job_limit, int alternate, int32_t maximum_level);
int cg_character_recipe_allowed(const cg_character_login_state *owner, int recipe_id,
                                int skill_id, int level, int alternate, const cg_tech_table *techs);

#endif
