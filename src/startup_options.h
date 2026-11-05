#ifndef CG_STARTUP_OPTIONS_H
#define CG_STARTUP_OPTIONS_H

#include <stdint.h>

typedef enum {
    CG_STARTUP_SERVE = 0,
    CG_STARTUP_USAGE,
    CG_STARTUP_EXPORT_MESSAGES,
    CG_STARTUP_INVALID_DEBUG,
    CG_STARTUP_INVALID_ARGUMENT
} cg_startup_action;

typedef struct {
    char program_name[32];
    char setup_path[32];
    uint8_t debug_level;
    const char *export_path;
} cg_startup_options;

/* export_path borrows argv storage. Parsing stops at the first non-option. */
cg_startup_action cg_startup_options_parse(int argc, char *const argv[], cg_startup_options *out);

#endif
