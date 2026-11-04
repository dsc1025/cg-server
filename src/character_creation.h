#ifndef CG_CHARACTER_CREATION_H
#define CG_CHARACTER_CREATION_H

#include "character_login_state.h"
#include "character_items.h"
#include "character_bundle.h"
#include "debugger_data.h"

#include <stdint.h>

typedef struct {
    int32_t place;
    char name[32];
    int32_t image;
    int32_t face;
    int32_t attributes[5];
    int32_t elements[4];
} cg_character_creation;

typedef struct {
    int32_t item_limit;
    int32_t walk_interval;
    int32_t power;
    int32_t dex;
    int32_t intelligence;
    int32_t charm;
    int32_t fame;
    const cg_debugger_table *debuggers;
} cg_character_creation_options;

/* Fields follow the twelve integer arguments of aSEl, excluding its name argument. */
int cg_character_creation_read(const char *name, const int32_t fields[12],
                                cg_character_creation *out, const char **message);
int cg_character_creation_state(const cg_character_creation *creation, const char *cdkey,
                                const cg_character_creation_options *options,
                                cg_character_login_state *out);
/* Requires instantiated template 9200; retains untouched template fields. */
int cg_character_creation_crystal(const cg_character_creation *creation, cg_character_item *item);
/* The supplied water crystal is borrowed; the result owns every row independently. */
int cg_character_creation_bundle(const cg_character_creation *creation, const char *cdkey,
                                    const cg_character_creation_options *options,
                                    const cg_character_item *water_crystal, uint32_t current_time,
                                    cg_character_bundle **out);

#endif

