#include "account_sqlite.h"

#include <sqlite3.h>
#include <string.h>

static int find_account(void *context, const char *account,
                        cg_account_record *record, size_t *rows)
{
    cg_account_sqlite *store = context;
    sqlite3_stmt *query = NULL;
    int result;
    int i;

    sqlite3_finalize(store->account_query);
    store->account_query = NULL;
    for (i = 0; i < 3; ++i) {
        sqlite3_free(store->values[i]);
        store->values[i] = NULL;
    }
    *rows = 0;
    if (sqlite3_prepare_v2(store->database,
        "SELECT CDKEY,AccountID,AccountPassWord,EnableFlg,UseFlg,BadMsg from tbl_user Where AccountID=?",
        -1, &query, NULL) != SQLITE_OK) return 0;
    if (sqlite3_bind_text(query, 1, account, -1, SQLITE_TRANSIENT) != SQLITE_OK) {
        sqlite3_finalize(query);
        return 0;
    }
    result = sqlite3_step(query);
    if (result == SQLITE_DONE) {
        sqlite3_finalize(query);
        return 1;
    }
    if (result != SQLITE_ROW) {
        sqlite3_finalize(query);
        return 0;
    }
    *rows = 1;
    for (i = 0; i < 3; ++i) {
        const unsigned char *value = sqlite3_column_text(query, i);

        if (value != NULL) {
            store->values[i] = sqlite3_mprintf("%s", value);
            if (store->values[i] == NULL) {
                sqlite3_finalize(query);
                return 0;
            }
        }
    }
    record->cdkey = store->values[0];
    record->account = store->values[1];
    record->password = store->values[2];
    record->enabled = sqlite3_column_int(query, 3);
    record->used = sqlite3_column_int(query, 4);
    record->bad_message = sqlite3_column_int(query, 5);
    result = sqlite3_step(query);
    if (result == SQLITE_ROW) *rows = 2;
    sqlite3_finalize(query);
    return result == SQLITE_DONE || result == SQLITE_ROW;
}

static int update_password(void *context, const char *cdkey, const char *password)
{
    cg_account_sqlite *store = context;
    sqlite3_stmt *query = NULL;
    int result;

    if (sqlite3_prepare_v2(store->database,
        "UPDATE tbl_user SET AccountPassWord=? Where CdKey=?", -1, &query, NULL) != SQLITE_OK) return 0;
    result = sqlite3_bind_text(query, 1, password, -1, SQLITE_TRANSIENT);
    if (result == SQLITE_OK) result = sqlite3_bind_text(query, 2, cdkey, -1, SQLITE_TRANSIENT);
    if (result == SQLITE_OK) result = sqlite3_step(query);
    sqlite3_finalize(query);
    return result == SQLITE_DONE;
}

static int disable_account(void *context, const char *cdkey)
{
    cg_account_sqlite *store = context;
    sqlite3_stmt *query = NULL;
    int result;

    if (sqlite3_prepare_v2(store->database,
        "UPDATE tbl_user SET EnableFlg = 0 WHERE CdKey = ?", -1, &query, NULL) != SQLITE_OK) return 0;
    result = sqlite3_bind_text(query, 1, cdkey, -1, SQLITE_TRANSIENT);
    if (result == SQLITE_OK) result = sqlite3_step(query);
    sqlite3_finalize(query);
    return result == SQLITE_DONE && sqlite3_changes(store->database) > 0;
}

static int count_ip(void *context, const char *ip, int *count)
{
    cg_account_sqlite *store = context;
    sqlite3_stmt *query = NULL;
    int result;

    if (sqlite3_prepare_v2(store->database,
        "SELECT count(1) count from tbl_lock2  Where IP= ?", -1, &query, NULL) != SQLITE_OK) return 0;
    result = sqlite3_bind_text(query, 1, ip, -1, SQLITE_TRANSIENT);
    if (result == SQLITE_OK) result = sqlite3_step(query);
    if (result == SQLITE_ROW) *count = sqlite3_column_int(query, 0);
    sqlite3_finalize(query);
    return result == SQLITE_ROW;
}

void cg_account_sqlite_init(cg_account_sqlite *context, sqlite3 *database,
                            cg_account_store *store)
{
    if (context == NULL || store == NULL) return;
    memset(context, 0, sizeof(*context));
    context->database = database;
    store->context = context;
    store->find_account = find_account;
    store->update_password = update_password;
    store->count_ip = count_ip;
    store->disable_account = disable_account;
}

void cg_account_sqlite_clear(cg_account_sqlite *context)
{
    int i;

    if (context == NULL) return;
    sqlite3_finalize(context->account_query);
    for (i = 0; i < 3; ++i) sqlite3_free(context->values[i]);
    memset(context, 0, sizeof(*context));
}
