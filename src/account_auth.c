#include "account_auth.h"
#include "account_password.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int auth_failed(const char *reason)
{
    if (getenv("CG_LOGIN_TRACE")) fprintf(stderr, "[login] auth failed reason=%s\n", reason);
    return -1;
}

int cg_account_authenticate(const cg_account_store *store, char *account,
                            const char *password, const char *ip,
                            int ip_limit, int *bad_message)
{
    cg_account_record record = {0};
    size_t rows = 0;
    char hash[37];
    char *cursor;
    int count;
    int plain;

    if (store == NULL || account == NULL || password == NULL || bad_message == NULL ||
        store->find_account == NULL) return auth_failed("invalid_arguments");
    for (cursor = account; *cursor != '\0'; ++cursor) {
        unsigned char c = (unsigned char)*cursor;

        if (c < 32 || c >= 128) return auth_failed("invalid_account_character");
        if (c == '%' || c == '\\') *cursor = '/';
        else if (c == '\'' || c == '"') *cursor = '`';
    }
    if (ip_limit != 0) {
        count = -1;
        if (ip == NULL || store->count_ip == NULL ||
            !store->count_ip(store->context, ip, &count) || count < 0 ||
            count >= ip_limit) return 8;
    }
    if (!store->find_account(store->context, account, &record, &rows)) return auth_failed("account_query");
    if (rows != 1) return auth_failed(rows == 0 ? "account_not_found" : "multiple_accounts");
    if (record.enabled != 1) return auth_failed("account_disabled");
    if (record.used == 1) {
        if (record.cdkey == NULL || strcmp(account, record.cdkey) != 0 ||
            record.account == NULL || record.account[0] == '\0' ||
            strcmp(account, record.account) != 0) return auth_failed("account_identity");
        plain = strcmp(record.password == NULL ? "" : record.password, password) == 0;
        if (!plain) {
            if (!cg_account_password_hash(password, account, hash)) return auth_failed("password_hash");
            if (record.password == NULL || strcmp(record.password, hash) != 0)
                return auth_failed("password_mismatch");
        } else if (record.password == NULL || strncmp(record.password, "md5:", 4) != 0) {
            if (!cg_account_password_hash(password, account, hash) ||
                store->update_password == NULL ||
                !store->update_password(store->context, account, hash)) return auth_failed("password_migration");
        }
    }
    *bad_message = record.bad_message;
    return 0;
}
