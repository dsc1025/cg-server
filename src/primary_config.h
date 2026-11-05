#ifndef CG_PRIMARY_CONFIG_H
#define CG_PRIMARY_CONFIG_H

#include "game_data.h"
#include "character_items.h"
#include "character_status.h"
#include "character_login_state.h"
#include "character_pets.h"
#include "battle_skill.h"
#include "battle_magic.h"

typedef struct cg_primary_config cg_primary_config;

/* Native missing-file behavior: numeric fallbacks, empty strings. */
cg_map_result cg_primary_config_load(const char *path, cg_primary_config **out);
void cg_primary_config_free(cg_primary_config *config);
int cg_primary_config_string(const cg_primary_config *config, const char *name,
                                char *out, size_t capacity, const char *fallback);
int32_t cg_primary_config_integer(const cg_primary_config *config, const char *name,
                                    int32_t fallback);
int cg_primary_config_lottery(const cg_primary_config *config, cg_character_lottery_weights *out);
int cg_primary_config_party_experience_rates(const cg_primary_config *config, int32_t out[5]);
int cg_primary_config_stats(const cg_primary_config *config, cg_character_stat_tables *out);
int cg_primary_config_suit_limits(const cg_primary_config *config, cg_character_suit_limits *out);
int cg_primary_config_daily(const cg_primary_config *config, cg_character_login_daily_context *out);
int cg_primary_config_fame(const cg_primary_config *config, cg_battle_fame_context *out);
int cg_primary_config_magic(const cg_primary_config *config, cg_battle_magic_context *out, int32_t *maximum_level);
int cg_primary_config_magic_attack(const cg_primary_config *config, cg_battle_magic_attack_rates *out,
                                      cg_battle_damage_context *relation);
int cg_primary_config_pet_loyalty(const cg_primary_config *config, cg_character_pet_loyalty_context *out);
/* Paths borrow config storage; other data settings remain caller-owned. */
int cg_primary_config_apply_data(const cg_primary_config *config,
                                    cg_game_data_paths *paths, cg_game_data_limits *limits);

#endif
