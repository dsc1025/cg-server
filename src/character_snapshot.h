#ifndef CG_CHARACTER_SNAPSHOT_H
#define CG_CHARACTER_SNAPSHOT_H

#include "account_sqlite.h"

typedef struct {
    unsigned char **values;
    size_t *lengths;
    size_t count;
} cg_character_snapshot;

int cg_character_snapshot_load(cg_database *database, const char *cdkey, int registration,
                                cg_character_snapshot **out);
int cg_character_snapshot_clone(const cg_character_snapshot *source, cg_character_snapshot **out);
/* Writes only the character row; caller owns transactions and related-record saves. */
int cg_character_snapshot_replace(cg_database *database, const cg_character_snapshot *snapshot);
void cg_character_snapshot_free(cg_character_snapshot *snapshot);

#endif
