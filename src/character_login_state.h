#ifndef CG_CHARACTER_LOGIN_STATE_H
#define CG_CHARACTER_LOGIN_STATE_H

#include "character_snapshot.h"
#include "login_points.h"
#include "dungeon_config.h"
#include "character_stats.h"

#include <stdint.h>

typedef struct {
    int32_t integers[263];
    char name[32];
    char own_title[32];
    char cdkey[32];
    uint32_t data_flags;
    int32_t guild_id;
    int32_t guild_title_id;
    int32_t guild_sequence;
    int32_t guild_closeness[3];
    int32_t guild_sort;
    uint32_t global_flags[16];
    uint32_t temporary_global_flags[8];
} cg_character_login_state;

typedef struct {
    const cg_map_registry *maps;
    const cg_map_tiles *tiles;
    const cg_dungeon_config_table *dungeons;
    const cg_login_point_table *points;
    uint32_t current_time;
    uint32_t save_timeout;
    int server_number;
    cg_login_point_random random;
    void *random_context;
} cg_character_login_position_context;

typedef struct {
    int32_t maximum_fever_hours;
    int32_t daily_fever_hours;
    int32_t daily_fame_value;
    int32_t maximum_fame_days;
} cg_character_login_daily_context;

int cg_character_login_has_recipe(const cg_character_login_state *state, int recipe_id);
int cg_character_login_learn_recipe(cg_character_login_state *state, int recipe_id);
int cg_character_login_set_own_title(cg_character_login_state *state, const char *text, const char *encoding);
void cg_character_login_clear_guild(cg_character_login_state *state);
int cg_character_login_state_read(const cg_character_snapshot *snapshot,
                                    cg_character_login_state *state);
/* Retains fields not yet represented by the runtime state. */
int cg_character_login_state_write(const cg_character_login_state *state,
                                    const cg_character_snapshot *retained,
                                    uint32_t current_time, cg_character_snapshot **out);
void cg_character_login_restore_appearance(cg_character_login_state *state);
/* Limits use the native configuration unit of ten thousand gold. */
int cg_character_bank_gold(cg_character_login_state *state, int deposit, int32_t amount,
                            int32_t carried_limit, int32_t bank_limit);
int cg_character_login_entry_flags(cg_character_login_state *state, int32_t *out);
int cg_character_login_set_client_flags(cg_character_login_state *state, uint32_t flags);
void cg_character_login_restore_position(cg_character_login_state *state, int blocked);
int cg_character_login_choose_point(cg_character_login_state *state,
                                    const cg_login_point_table *points,
                                    cg_login_point_random random, void *context);
int cg_character_login_resolve_position(cg_character_login_state *state,
                                        const cg_character_login_position_context *context,
                                        int blocked);
int cg_character_login_resolve_position_result(cg_character_login_state *state,
                                        const cg_character_login_position_context *context,
                                        int blocked, int *result);
int cg_character_logout_position(cg_character_login_state *state,
                                    const cg_character_login_position_context *context,
                                    uint32_t login_time, uint32_t retry_window);
void cg_character_login_initialize_fame(cg_character_login_state *state, uint32_t current_time);
void cg_character_login_update_fame(cg_character_login_state *state, uint32_t current_time);
int cg_character_login_daily(cg_character_login_state *state, uint32_t current_time,
                                int seconds_since_midnight,
                                const cg_character_login_daily_context *context, int *days);
int cg_character_login_fever(cg_character_login_state *state, uint32_t current_time,
                                int32_t maximum_hours, int resume, int32_t *deadline, int *active);
int cg_character_login_stop_fever(cg_character_login_state *state, uint32_t current_time,
                                    int32_t maximum_hours, int32_t *deadline, int *changed);
int cg_character_login_consume_fever(cg_character_login_state *state, uint32_t current_time,
                                        int32_t maximum_hours, int32_t amount,
                                        int32_t *deadline, int *active);
int cg_character_login_update_luck(cg_character_login_state *state, uint32_t current_time,
                                    uint32_t (*random)(void *context), void *context);
int cg_character_logout_timers(cg_character_login_state *state, uint32_t current_time,
                                int32_t eat_deadline, int32_t *fever_deadline,
                                int32_t fever_hours);
int cg_character_login_effective_attributes(cg_character_login_state *state,
                                            const cg_character_login_state *source,
                                            int32_t level_limit, int32_t attributes[5]);
int cg_character_position_in_front(const cg_character_login_state *source,
                                    const cg_character_login_state *target, int distance);
int cg_character_login_calculate_base(cg_character_login_state *state,
                                        const cg_character_login_state *source,
                                        int32_t own_limit, int32_t source_limit,
                                        const cg_character_stat_tables *tables,
                                        int32_t attributes[5], int32_t values[7]);

#endif
