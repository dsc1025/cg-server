#include "character_bundle.h"

#include <stdlib.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sqlite3.h>

int cg_character_bundle_replace(sqlite3 *database, const char *cdkey, int registration,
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
    own_transaction = sqlite3_get_autocommit(database);
    if (own_transaction && sqlite3_exec(database, "BEGIN", NULL, NULL, NULL) != SQLITE_OK) return 0;
    if (cg_character_snapshot_replace(database, character) &&
        cg_character_skills_replace(database, cdkey, registration, bundle->skills) &&
        cg_character_addressbook_replace(database, cdkey, registration, bundle->addressbook) &&
        cg_character_items_replace(database, cdkey, registration, bundle->items) &&
        cg_character_pets_replace(database, cdkey, registration, bundle->pets)) {
        if (!own_transaction || sqlite3_exec(database, "COMMIT", NULL, NULL, NULL) == SQLITE_OK) return 1;
    }
    if (own_transaction) sqlite3_exec(database, "ROLLBACK", NULL, NULL, NULL);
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

int cg_character_bundle_create(sqlite3 *database, const char *cdkey, cg_character_bundle *bundle,
                                uint32_t current_time, const char **message)
{
    cg_character_snapshot *character;
    sqlite3_stmt *query = NULL;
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
    if (sqlite3_prepare_v2(database, "SELECT DataPlaceNumber from tbl_character WHERE Name=?",
                            -1, &query, NULL) == SQLITE_OK &&
        sqlite3_bind_text(query, 1, name, (int)character->lengths[263], SQLITE_TRANSIENT) == SQLITE_OK &&
        sqlite3_step(query) == SQLITE_ROW) {
        sqlite3_finalize(query);
        *message = "DuplicateCharName";
        return 0;
    }
    sqlite3_finalize(query);
    query = NULL;
    if (sqlite3_prepare_v2(database, "SELECT DataPlaceNumber,Name from tbl_character WHERE CdKey=?",
                            -1, &query, NULL) != SQLITE_OK) return 0;
    result = sqlite3_bind_text(query, 1, cdkey, -1, SQLITE_TRANSIENT);
    if (result != SQLITE_OK) {
        sqlite3_finalize(query);
        return 0;
    }
    while ((result = sqlite3_step(query)) == SQLITE_ROW) {
        const char *other_name = (const char *)sqlite3_column_text(query, 1);

        if (sqlite3_column_int(query, 0) == place) have_place = 1;
        else if (strcmp(other_name == NULL ? "" : other_name, name) == 0) {
            sqlite3_finalize(query);
            return 0;
        }
    }
    sqlite3_finalize(query);
    query = NULL;
    if (result != SQLITE_DONE) return 0;
    own_transaction = sqlite3_get_autocommit(database);
    if (own_transaction && sqlite3_exec(database, "BEGIN", NULL, NULL, NULL) != SQLITE_OK) return 0;
    if (!have_place) {
        if (sqlite3_prepare_v2(database, "SELECT SequenceNumber FROM tbl_user WHERE CdKey=?",
                                -1, &query, NULL) != SQLITE_OK ||
            sqlite3_bind_text(query, 1, cdkey, -1, SQLITE_TRANSIENT) != SQLITE_OK ||
            sqlite3_step(query) != SQLITE_ROW) goto failed;
        registration = sqlite3_column_int(query, 0);
        registration = registration == INT32_MAX ? INT32_MIN : registration + 1;
        sqlite3_finalize(query);
        query = NULL;
        if (!set_integer(character, 49, registration)) goto failed;
        if (sqlite3_prepare_v2(database, "UPDATE tbl_user SET SequenceNumber=? Where CdKey=?",
                                -1, &query, NULL) != SQLITE_OK ||
            sqlite3_bind_int(query, 1, registration) != SQLITE_OK ||
            sqlite3_bind_text(query, 2, cdkey, -1, SQLITE_TRANSIENT) != SQLITE_OK ||
            sqlite3_step(query) != SQLITE_DONE) goto failed;
        sqlite3_finalize(query);
        query = NULL;
    }
    if (!set_integer(character, 252, save_time) ||
        !cg_character_bundle_replace(database, cdkey, registration, bundle)) goto failed;
    if (own_transaction && sqlite3_exec(database, "COMMIT", NULL, NULL, NULL) != SQLITE_OK) goto failed;
    return 1;

failed:
    sqlite3_finalize(query);
    if (own_transaction) sqlite3_exec(database, "ROLLBACK", NULL, NULL, NULL);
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

int cg_character_bundle_load(sqlite3 *database, const char *cdkey, int registration,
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
