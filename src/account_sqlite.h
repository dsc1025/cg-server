#ifndef CG_ACCOUNT_SQLITE_H
#define CG_ACCOUNT_SQLITE_H

#include "account_auth.h"

typedef struct sqlite3 sqlite3;
typedef struct sqlite3_stmt sqlite3_stmt;

typedef struct {
    sqlite3 *database;
    sqlite3_stmt *account_query;
    char *values[3];
} cg_account_sqlite;

void cg_account_sqlite_init(cg_account_sqlite *context, sqlite3 *database,
                            cg_account_store *store);
void cg_account_sqlite_clear(cg_account_sqlite *context);

#endif
