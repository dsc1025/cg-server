#include "character_bundle.h"

#include <stdlib.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "database.h"

static int clear_dissolved_membership(cg_database *database, const char *cdkey, int registration)
{
    cg_database_statement *query = NULL;
    int ok = cg_database_prepare(database,
        "UPDATE tbl_character SET guildID=-1,titleID=-1,sequence=-1,closenessMonster0=0,"
        "closenessMonster1=0,closenessMonster2=0,sortType=0 WHERE CdKey=? AND RegistNumber=? "
        "AND EXISTS(SELECT 1 FROM tbl_guild_dissolution d WHERE d.guildID=tbl_character.guildID) "
        "AND NOT EXISTS(SELECT 1 FROM tbl_guild g WHERE g.guildID=tbl_character.guildID)",
        &query) == CG_DATABASE_OK &&
        cg_database_bind_text(query, 1, cdkey, -1) == CG_DATABASE_OK &&
        cg_database_bind_int(query, 2, registration) == CG_DATABASE_OK &&
        cg_database_step(query) == CG_DATABASE_DONE;
    cg_database_finalize(query);
    return ok;
}

int cg_character_bundle_replace(cg_database *database, const char *cdkey, int registration,
                                const cg_character_bundle *bundle)
{
    const cg_character_snapshot *character;
    int own_transaction;
    size_t key_length;

    if (database == NULL || cdkey == NULL || bundle == NULL || bundle->character == NULL ||
        bundle->skills == NULL || bundle->addressbook == NULL || bundle->items == NULL ||
        bundle->pets == NULL) return 0;
    character = bundle->character;
    key_length = strlen(cdkey);
    if (character->count != 431 || character->values == NULL || character->lengths == NULL ||
        character->values[265] == NULL || character->values[49] == NULL ||
        character->lengths[265] != key_length ||
        memcmp(character->values[265], cdkey, key_length) != 0 ||
        atoi((const char *)character->values[49]) != registration) return 0;
    own_transaction = cg_database_get_autocommit(database);
    if (own_transaction && cg_database_exec(database, "BEGIN") != CG_DATABASE_OK) return 0;
    if (cg_character_snapshot_replace(database, character) &&
        (character->values[320] == NULL || atoi((const char *)character->values[320]) < 0 ||
         clear_dissolved_membership(database, cdkey, registration)) &&
        cg_character_skills_replace(database, cdkey, registration, bundle->skills) &&
        cg_character_addressbook_replace(database, cdkey, registration, bundle->addressbook) &&
        cg_character_items_replace(database, cdkey, registration, bundle->items) &&
        cg_character_pets_replace(database, cdkey, registration, bundle->pets)) {
        if (!own_transaction || cg_database_exec(database, "COMMIT") == CG_DATABASE_OK) return 1;
    }
    if (own_transaction) cg_database_exec(database, "ROLLBACK");
    return 0;
}

static int set_integer(cg_character_snapshot *snapshot, size_t index, int value)
{
    char text[16];
    unsigned char *pending;
    int length = snprintf(text, sizeof(text), "%d", value);

    if (length < 0 || (size_t)length >= sizeof(text)) return 0;
    pending = malloc((size_t)length + 1);
    if (pending == NULL) return 0;
    memcpy(pending, text, (size_t)length + 1);
    free(snapshot->values[index]);
    snapshot->values[index] = pending;
    snapshot->lengths[index] = (size_t)length;
    return 1;
}

int cg_character_bundle_set_guild_leader(cg_character_bundle *bundle, int id, int sequence)
{
    cg_character_snapshot *row = bundle == NULL ? NULL : bundle->character;
    if (row == NULL || row->count <= 326 || row->values == NULL || row->lengths == NULL) return 0;
    int fields[] = {id, 0, sequence, 0, 0, 0, 0};
    for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); ++i)
        if (!set_integer(row, 320 + i, fields[i])) return 0;
    return 1;
}

int cg_character_bundle_create(cg_database *database, const char *cdkey, cg_character_bundle *bundle,
                                uint32_t current_time, const char **message)
{
    cg_character_snapshot *character;
    cg_database_statement *query = NULL;
    const char *name;
    size_t key_length;
    int place;
    int registration;
    int have_place = 0;
    int own_transaction;
    int result;
    int save_time = current_time <= INT32_MAX ? (int)current_time :
                        -1 - (int)(UINT32_MAX - current_time);

    if (message == NULL) return 0;
    *message = "";
    if (database == NULL || cdkey == NULL || bundle == NULL || bundle->character == NULL ||
        bundle->skills == NULL || bundle->addressbook == NULL || bundle->items == NULL ||
        bundle->pets == NULL) return 0;
    character = bundle->character;
    key_length = strlen(cdkey);
    if (character->count != 431 || character->values == NULL || character->lengths == NULL ||
        character->values[48] == NULL || character->values[49] == NULL ||
        character->values[263] == NULL || character->values[265] == NULL ||
        character->lengths[263] > INT_MAX || character->lengths[265] != key_length ||
        memcmp(character->values[265], cdkey, key_length) != 0) return 0;
    name = (const char *)character->values[263];
    place = atoi((const char *)character->values[48]);
    registration = atoi((const char *)character->values[49]);
    if (cg_database_prepare(database, "SELECT DataPlaceNumber from tbl_character WHERE Name=?", &query) == CG_DATABASE_OK &&
        cg_database_bind_text(query, 1, name, (int)character->lengths[263]) == CG_DATABASE_OK &&
        cg_database_step(query) == CG_DATABASE_ROW) {
        cg_database_finalize(query);
        *message = "DuplicateCharName";
        return 0;
    }
    cg_database_finalize(query);
    query = NULL;
    if (cg_database_prepare(database, "SELECT DataPlaceNumber,Name from tbl_character WHERE CdKey=?", &query) != CG_DATABASE_OK) return 0;
    result = cg_database_bind_text(query, 1, cdkey, -1);
    if (result != CG_DATABASE_OK) {
        cg_database_finalize(query);
        return 0;
    }
    while ((result = cg_database_step(query)) == CG_DATABASE_ROW) {
        const char *other_name = (const char *)cg_database_column_text(query, 1);

        if (cg_database_column_int(query, 0) == place) have_place = 1;
        else if (strcmp(other_name == NULL ? "" : other_name, name) == 0) {
            cg_database_finalize(query);
            return 0;
        }
    }
    cg_database_finalize(query);
    query = NULL;
    if (result != CG_DATABASE_DONE) return 0;
    own_transaction = cg_database_get_autocommit(database);
    if (own_transaction && cg_database_exec(database, "BEGIN") != CG_DATABASE_OK) return 0;
    if (!have_place) {
        if (cg_database_prepare(database, "SELECT SequenceNumber FROM tbl_user WHERE CdKey=?", &query) != CG_DATABASE_OK ||
            cg_database_bind_text(query, 1, cdkey, -1) != CG_DATABASE_OK ||
            cg_database_step(query) != CG_DATABASE_ROW) goto failed;
        registration = cg_database_column_int(query, 0);
        registration = registration == INT32_MAX ? INT32_MIN : registration + 1;
        cg_database_finalize(query);
        query = NULL;
        if (!set_integer(character, 49, registration)) goto failed;
        if (cg_database_prepare(database, "UPDATE tbl_user SET SequenceNumber=? Where CdKey=?", &query) != CG_DATABASE_OK ||
            cg_database_bind_int(query, 1, registration) != CG_DATABASE_OK ||
            cg_database_bind_text(query, 2, cdkey, -1) != CG_DATABASE_OK ||
            cg_database_step(query) != CG_DATABASE_DONE) goto failed;
        cg_database_finalize(query);
        query = NULL;
    }
    if (!set_integer(character, 252, save_time) ||
        !cg_character_bundle_replace(database, cdkey, registration, bundle)) goto failed;
    if (own_transaction && cg_database_exec(database, "COMMIT") != CG_DATABASE_OK) goto failed;
    return 1;

failed:
    cg_database_finalize(query);
    if (own_transaction) cg_database_exec(database, "ROLLBACK");
    return 0;
}

void cg_character_bundle_free(cg_character_bundle *bundle)
{
    if (bundle == NULL) return;
    cg_character_snapshot_free(bundle->character);
    cg_character_rows_free(bundle->skills);
    cg_character_rows_free(bundle->addressbook);
    cg_character_rows_free(bundle->items);
    cg_character_rows_free(bundle->pets);
    free(bundle);
}

int cg_character_bundle_load(cg_database *database, const char *cdkey, int registration,
                            cg_character_bundle **out)
{
    cg_character_bundle *bundle;

    if (database == NULL || cdkey == NULL || out == NULL) return 0;
    bundle = calloc(1, sizeof(*bundle));
    if (bundle == NULL) return 0;
    if (!cg_character_snapshot_load(database, cdkey, registration, &bundle->character) ||
        !cg_character_relations_load(database, cdkey, registration, CG_CHARACTER_SKILLS, &bundle->skills) ||
        !cg_character_relations_load(database, cdkey, registration, CG_CHARACTER_ADDRESSBOOK, &bundle->addressbook) ||
        !cg_character_items_load_complete(database, cdkey, registration, &bundle->items) ||
        !cg_character_relations_load(database, cdkey, registration, CG_CHARACTER_PETS, &bundle->pets)) {
        cg_character_bundle_free(bundle);
        return 0;
    }
    *out = bundle;
    return 1;
}
