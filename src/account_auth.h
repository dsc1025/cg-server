#ifndef CG_ACCOUNT_AUTH_H
#define CG_ACCOUNT_AUTH_H

#include <stddef.h>

typedef struct {
    const char *cdkey;
    const char *account;
    const char *password;
    int enabled;
    int used;
    int bad_message;
} cg_account_record;

typedef struct {
    void *context;
    int (*find_account)(void *context, const char *account,
                        cg_account_record *record, size_t *rows);
    int (*update_password)(void *context, const char *cdkey, const char *password);
    int (*count_ip)(void *context, const char *ip, int *count);
    int (*disable_account)(void *context, const char *cdkey);
} cg_account_store;

int cg_account_authenticate(const cg_account_store *store, char *account,
                            const char *password, const char *ip,
                            int ip_limit, int *bad_message);

#endif
