#ifndef CG_SETUP_CONFIG_H
#define CG_SETUP_CONFIG_H

#include "game_data.h"

typedef struct cg_setup_config cg_setup_config;

/* Reads file overrides and native topdir joins; defaults remain caller-owned. */
cg_map_result cg_setup_config_load(const char *path, cg_setup_config **out);
cg_map_result cg_setup_config_load_startup(const char *path, uint8_t debug_level,
                                            cg_setup_config **out);
void cg_setup_config_free(cg_setup_config *config);
const char *cg_setup_config_path(const cg_setup_config *config);
const char *cg_setup_config_string(const cg_setup_config *config, const char *name);
int cg_setup_config_integer(const cg_setup_config *config, const char *name, int32_t *out);
/* Mapped paths borrow config storage; unspecified fields retain caller values. */
int cg_setup_config_apply_data(const cg_setup_config *config, cg_game_data_paths *paths,
                                cg_game_data_limits *limits);

#endif
