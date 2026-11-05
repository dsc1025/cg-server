#include "account_sqlite.h"

#include "database.h"
#include <stdlib.h>
#include <string.h>

static int find_account(void *context, const char *account,
                        cg_account_record *record, size_t *rows)
{
    cg_account_sqlite *store = context;
    cg_database_statement *query = NULL;
    int result;
    int i;

    cg_database_finalize(store->account_query);
    store->account_query = NULL;
    for (i = 0; i < 3; ++i) {
        free(store->values[i]);
        store->values[i] = NULL;
    }
    *rows = 0;
    if (cg_database_prepare(store->database,
        "SELECT CDKEY,AccountID,AccountPassWord,EnableFlg,UseFlg,BadMsg from tbl_user Where AccountID=?", &query) != CG_DATABASE_OK) return 0;
    if (cg_database_bind_text(query, 1, account, -1) != CG_DATABASE_OK) {
        cg_database_finalize(query);
        return 0;
    }
    result = cg_database_step(query);
    if (result == CG_DATABASE_DONE) {
        cg_database_finalize(query);
        return 1;
    }
    if (result != CG_DATABASE_ROW) {
        cg_database_finalize(query);
        return 0;
    }
    *rows = 1;
    for (i = 0; i < 3; ++i) {
        const unsigned char *value = cg_database_column_text(query, i);

        if (value != NULL) {
            size_t length = strlen((const char *)value) + 1;

            store->values[i] = malloc(length);
            if (store->values[i] == NULL) {
                cg_database_finalize(query);
                return 0;
            }
            memcpy(store->values[i], value, length);
        }
    }
    record->cdkey = store->values[0];
    record->account = store->values[1];
    record->password = store->values[2];
    record->enabled = cg_database_column_int(query, 3);
    record->used = cg_database_column_int(query, 4);
    record->bad_message = cg_database_column_int(query, 5);
    result = cg_database_step(query);
    if (result == CG_DATABASE_ROW) *rows = 2;
    cg_database_finalize(query);
    return result == CG_DATABASE_DONE || result == CG_DATABASE_ROW;
}

static int update_password(void *context, const char *cdkey, const char *password)
{
    cg_account_sqlite *store = context;
    cg_database_statement *query = NULL;
    int result;

    if (cg_database_prepare(store->database,
        "UPDATE tbl_user SET AccountPassWord=? Where CdKey=?", &query) != CG_DATABASE_OK) return 0;
    result = cg_database_bind_text(query, 1, password, -1);
    if (result == CG_DATABASE_OK) result = cg_database_bind_text(query, 2, cdkey, -1);
    if (result == CG_DATABASE_OK) result = cg_database_step(query);
    cg_database_finalize(query);
    return result == CG_DATABASE_DONE;
}

static int disable_account(void *context, const char *cdkey)
{
    cg_account_sqlite *store = context;
    cg_database_statement *query = NULL;
    int result;

    if (cg_database_prepare(store->database,
        "UPDATE tbl_user SET EnableFlg = 0 WHERE CdKey = ?", &query) != CG_DATABASE_OK) return 0;
    result = cg_database_bind_text(query, 1, cdkey, -1);
    if (result == CG_DATABASE_OK) result = cg_database_step(query);
    cg_database_finalize(query);
    return result == CG_DATABASE_DONE && cg_database_changes(store->database) > 0;
}

static int count_ip(void *context, const char *ip, int *count)
{
    cg_account_sqlite *store = context;
    cg_database_statement *query = NULL;
    int result;

    if (cg_database_prepare(store->database,
        "SELECT count(1) count from tbl_lock2  Where IP= ?", &query) != CG_DATABASE_OK) return 0;
    result = cg_database_bind_text(query, 1, ip, -1);
    if (result == CG_DATABASE_OK) result = cg_database_step(query);
    if (result == CG_DATABASE_ROW) *count = cg_database_column_int(query, 0);
    cg_database_finalize(query);
    return result == CG_DATABASE_ROW;
}

void cg_account_sqlite_init(cg_account_sqlite *context, cg_database *database,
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
    cg_database_finalize(context->account_query);
    for (i = 0; i < 3; ++i) free(context->values[i]);
    memset(context, 0, sizeof(*context));
}
