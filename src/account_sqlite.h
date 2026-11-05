#ifndef CG_ACCOUNT_SQLITE_H
#define CG_ACCOUNT_SQLITE_H

#include "account_auth.h"

#include "database.h"

typedef struct {
    cg_database *database;
    cg_database_statement *account_query;
    char *values[3];
} cg_account_sqlite;

void cg_account_sqlite_init(cg_account_sqlite *context, cg_database *database,
                            cg_account_store *store);
void cg_account_sqlite_clear(cg_account_sqlite *context);

#endif
