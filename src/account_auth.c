#include "account_auth.h"
#include "account_password.h"

#include <string.h>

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
        store->find_account == NULL) return -1;
    for (cursor = account; *cursor != '\0'; ++cursor) {
        unsigned char c = (unsigned char)*cursor;

        if (c < 32 || c >= 128) return -1;
        if (c == '%' || c == '\\') *cursor = '/';
        else if (c == '\'' || c == '"') *cursor = '`';
    }
    if (ip_limit != 0) {
        count = -1;
        if (ip == NULL || store->count_ip == NULL ||
            !store->count_ip(store->context, ip, &count) || count < 0 ||
            count >= ip_limit) return 8;
    }
    if (!store->find_account(store->context, account, &record, &rows) ||
        rows != 1 || record.enabled != 1) return -1;
    if (record.used == 1) {
        if (record.cdkey == NULL || strcmp(account, record.cdkey) != 0 ||
            record.account == NULL || record.account[0] == '\0' ||
            strcmp(account, record.account) != 0) return -1;
        plain = strcmp(record.password == NULL ? "" : record.password, password) == 0;
        if (!plain) {
            if (!cg_account_password_hash(password, account, hash) ||
                record.password == NULL || strcmp(record.password, hash) != 0) return -1;
        } else if (record.password == NULL || strncmp(record.password, "md5:", 4) != 0) {
            if (!cg_account_password_hash(password, account, hash) ||
                store->update_password == NULL ||
                !store->update_password(store->context, account, hash)) return -1;
        }
    }
    *bad_message = record.bad_message;
    return 0;
}
