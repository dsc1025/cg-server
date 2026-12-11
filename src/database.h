#ifndef CG_DATABASE_H
#define CG_DATABASE_H

#include <stddef.h>

typedef struct cg_database cg_database;
typedef struct cg_database_statement cg_database_statement;

enum {
    CG_DATABASE_OK = 0,
    CG_DATABASE_ERROR = 1,
    CG_DATABASE_TEXT = 3,
    CG_DATABASE_NULL = 5,
    CG_DATABASE_ROW = 100,
    CG_DATABASE_DONE = 101
};

typedef struct {
    const char *host;
    const char *user;
    const char *password;
    const char *name;
    const char *charset;
    unsigned port;
} cg_database_mysql_config;

int cg_database_open_sqlite(const char *path, cg_database **out);
int cg_database_open_mysql(const cg_database_mysql_config *config, cg_database **out);
int cg_database_ensure_connected(cg_database *database);
int cg_database_prepare_job(cg_database *database);
void cg_database_rollback_mysql_save(cg_database *database);
int cg_database_busy_timeout(cg_database *database, int milliseconds);
int cg_database_close(cg_database *database);
int cg_database_thread_init(cg_database *database);
void cg_database_thread_end(cg_database *database);
int cg_database_get_autocommit(cg_database *database);
int cg_database_is_mysql(const cg_database *database);
int cg_database_changes(cg_database *database);
int cg_database_exec(cg_database *database, const char *sql);
int cg_database_prepare(cg_database *database, const char *sql, cg_database_statement **out);
int cg_database_bind_int(cg_database_statement *statement, int index, int value);
int cg_database_bind_null(cg_database_statement *statement, int index);
int cg_database_bind_text(cg_database_statement *statement, int index, const char *value, int length);
int cg_database_bind_parameter_count(cg_database_statement *statement);
int cg_database_step(cg_database_statement *statement);
int cg_database_reset(cg_database_statement *statement);
int cg_database_clear_bindings(cg_database_statement *statement);
int cg_database_finalize(cg_database_statement *statement);
int cg_database_column_count(cg_database_statement *statement);
int cg_database_column_type(cg_database_statement *statement, int index);
const unsigned char *cg_database_column_text(cg_database_statement *statement, int index);
int cg_database_column_bytes(cg_database_statement *statement, int index);
int cg_database_column_int(cg_database_statement *statement, int index);

#endif
