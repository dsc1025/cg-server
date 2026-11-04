#ifndef CG_CHARACTER_STATUS_H
#define CG_CHARACTER_STATUS_H

#include "character_login_state.h"
#include "experience_data.h"
#include "world_protocol.h"
#include "character_items.h"

typedef struct {
    /* Native offsets: 750,754,758,75c,738,73c,740,744,748,74c,6c0,7fc,7e4. */
    int32_t fields[13];
    /* Native 85c,860, three scaled configuration rates, extension 4150. */
    int32_t extra[6];
} cg_character_detail_values;

typedef struct {
    int32_t details[10];
    int32_t luck;
    int32_t work_840[2];
    int32_t work_850[5];
} cg_character_suit_limits;

int cg_character_base_status(cg_character_login_state *state, const cg_character_login_state *source,
                                int32_t level_limit, int32_t source_limit,
                                const cg_character_stat_tables *tables,
                                cg_character_status_values *values,
                                cg_character_detail_values *details);
/* Login base values; preserves detail work fields not reset by the native base calculation. */
int cg_character_login_base_status(cg_character_login_state *state, int32_t level_limit,
                                    const cg_character_stat_tables *tables,
                                    cg_character_status_values *values,
                                    cg_character_detail_values *details);
/* Participating slots are accumulated together before percentage adjustments. */
int cg_character_status_equipment(const cg_character_item *const *equipment,
                                    const int *participating, size_t count,
                                    const cg_character_suit_limits *limits,
                                    cg_character_status_values *values,
                                    cg_character_detail_values *details);
int cg_character_status_substitute_equipment(const cg_character_item *const *equipment,
                                                const int *enabled, size_t count,
                                                const cg_character_suit_limits *limits,
                                                cg_character_status_values *values,
                                                cg_character_detail_values *details);
/* Applies the first qualifying backpack bonus before ordinary equipment. */
int cg_character_status_item_bonus(const cg_character_item *item, cg_character_status_values *values,
                                    cg_character_detail_values *details);
int cg_character_status_inventory_bonus(const cg_character_inventory_entry *inventory,
                                            size_t count, cg_character_status_values *values,
                                            cg_character_detail_values *details);

/* Apply once after other stat adjustments and before publishing final values. */
int cg_character_status_injury(int32_t injury, cg_character_status_values *values,
                                cg_character_detail_values *details);
int cg_character_status_suits(int kind, const cg_suit_table *suits,
                                const int32_t *active, size_t count,
                                const cg_character_suit_limits *limits,
                                cg_character_status_values *values,
                                cg_character_detail_values *details, int32_t *luck);

/* Values contain the final recalculated stats; attributes retain hundredths. */
int cg_character_status_view(const cg_character_login_state *state,
                                const cg_character_status_values *values,
                                const cg_experience_table *experience, int use_custom,
                                int maximum_level, cg_world_character_status *out);
int cg_character_details_view(const cg_character_login_state *state,
                                const cg_character_detail_values *values,
                                cg_world_character_details *out);

#endif
