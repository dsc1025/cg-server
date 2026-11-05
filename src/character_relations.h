#ifndef CG_CHARACTER_RELATIONS_H
#define CG_CHARACTER_RELATIONS_H

#include "character_snapshot.h"

#include <stdint.h>

typedef enum {
    CG_CHARACTER_SKILLS,
    CG_CHARACTER_ADDRESSBOOK,
    CG_CHARACTER_ITEMS,
    CG_CHARACTER_PETS
} cg_character_relation;

typedef struct {
    cg_character_snapshot **rows;
    size_t count;
} cg_character_rows;

typedef struct {
    int present;
    int32_t level;
    int32_t image;
    int32_t sequence;
    int32_t online_server;
    int32_t registration;
    char cdkey[32];
    char name[32];
    char own_title[32];
    int32_t guild_id;
    int32_t guild_title_id;
    uint64_t registration_order;
} cg_character_addressbook_entry;

int cg_character_addressbook_remove(cg_character_addressbook_entry entries[60], int slot);
int cg_character_addressbook_read(const cg_character_rows *rows, cg_character_addressbook_entry out[60]);
int cg_character_addressbook_write(const cg_character_addressbook_entry entries[60], const char *cdkey,
                                    int32_t registration, cg_character_rows **out);

int cg_character_relations_load(cg_database *database, const char *cdkey, int registration,
                                cg_character_relation relation, cg_character_rows **out);
/* Full replacement bundles retain every item pool, including pet equipment. */
int cg_character_items_load_complete(cg_database *database, const char *cdkey, int registration,
                                        cg_character_rows **out);
int cg_character_rows_clone(const cg_character_rows *source, cg_character_rows **out);
/* Caller supplies complete replacement sets and owns the encompassing transaction. */
int cg_character_skills_replace(cg_database *database, const char *cdkey, int registration,
                                const cg_character_rows *rows);
int cg_character_addressbook_replace(cg_database *database, const char *cdkey, int registration,
                                    const cg_character_rows *rows);
int cg_character_items_replace(cg_database *database, const char *cdkey, int registration,
                                const cg_character_rows *rows);
int cg_character_pets_replace(cg_database *database, const char *cdkey, int registration,
                                const cg_character_rows *rows);
void cg_character_rows_free(cg_character_rows *rows);

#endif
