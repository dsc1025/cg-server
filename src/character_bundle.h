#ifndef CG_CHARACTER_BUNDLE_H
#define CG_CHARACTER_BUNDLE_H

#include "character_relations.h"

#include <stdint.h>

typedef struct {
    cg_character_snapshot *character;
    cg_character_rows *skills;
    cg_character_rows *addressbook;
    cg_character_rows *items;
    cg_character_rows *pets;
} cg_character_bundle;

int cg_character_bundle_load(cg_database *database, const char *cdkey, int registration,
                            cg_character_bundle **out);
/* Uses prepared complete rows; an existing transaction remains caller-owned. */
int cg_character_bundle_replace(cg_database *database, const char *cdkey, int registration,
                                const cg_character_bundle *bundle);
/* Complete owned rows; existing transactions remain caller-owned.
   Registration and save time may change even on failure. */
int cg_character_bundle_create(cg_database *database, const char *cdkey, cg_character_bundle *bundle,
                                uint32_t current_time, const char **message);
void cg_character_bundle_free(cg_character_bundle *bundle);
int cg_character_bundle_set_guild_leader(cg_character_bundle *bundle, int id, int sequence);

#endif
