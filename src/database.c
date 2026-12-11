#define _POSIX_C_SOURCE 200809L

#include "database.h"

#include <mysql.h>
#include <sqlite3.h>
#include <pthread.h>
#include <ctype.h>
#include <limits.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(MARIADB_BASE_VERSION) || MYSQL_VERSION_ID < 80000
typedef my_bool database_mysql_bool;
#else
typedef bool database_mysql_bool;
#endif

struct cg_database {
    sqlite3 *sqlite;
    MYSQL *mysql;
    char *host;
    char *user;
    char *password;
    char *name;
    char *charset;
    unsigned port;
    time_t last_job_started;
    int changes;
    int transaction;
    int savepoint_transaction;
    char **savepoints;
    size_t savepoint_count;
    size_t statements;
};

typedef struct {
    char *text;
    int number;
    unsigned long length;
    enum enum_field_types type;
} database_parameter;

struct cg_database_statement {
    cg_database *database;
    sqlite3_stmt *sqlite;
    MYSQL_STMT *mysql;
    database_parameter *parameters;
    size_t parameter_count;
    size_t *parameter_map;
    size_t physical_count;
    MYSQL_BIND *input;
    MYSQL_BIND *output;
    unsigned char **values;
    unsigned long *lengths;
    database_mysql_bool *nulls;
    unsigned column_count;
    int executed;
    int result;
};

static pthread_once_t mysql_once = PTHREAD_ONCE_INIT;
static int mysql_ready;

static void initialize_mysql(void)
{
    mysql_ready = mysql_library_init(0, NULL, NULL) == 0;
}

static char *copy_text(const char *text, size_t length)
{
    char *copy;

    if (length == SIZE_MAX) return NULL;
    copy = malloc(length + 1);
    if (copy != NULL) {
        memcpy(copy, text, length);
        copy[length] = '\0';
    }
    return copy;
}

static void clear_savepoints(cg_database *database, size_t count)
{
    while (database->savepoint_count > count) free(database->savepoints[--database->savepoint_count]);
}

int cg_database_open_sqlite(const char *path, cg_database **out)
{
    cg_database *database;

    if (out == NULL) return CG_DATABASE_ERROR;
    *out = NULL;
    if (path == NULL || *path == '\0' || strcmp(path, ":memory:") == 0 ||
        strncmp(path, "file:", 5) == 0) return CG_DATABASE_ERROR;
    database = calloc(1, sizeof(*database));
    if (database == NULL) return CG_DATABASE_ERROR;
    if (sqlite3_open_v2(path, &database->sqlite,
            SQLITE_OPEN_READWRITE | SQLITE_OPEN_FULLMUTEX, NULL) != SQLITE_OK) {
        if (database->sqlite != NULL) sqlite3_close_v2(database->sqlite);
        free(database);
        return CG_DATABASE_ERROR;
    }
    *out = database;
    return CG_DATABASE_OK;
}

int cg_database_ensure_connected(cg_database *database)
{
    unsigned timeout = 10;
    unsigned io_timeout = 604800;
    MYSQL *mysql;

    if (database == NULL) return CG_DATABASE_ERROR;
    if (database->sqlite != NULL || database->mysql != NULL) return CG_DATABASE_OK;
    mysql = mysql_init(NULL);
    if (mysql == NULL) return CG_DATABASE_ERROR;
    if (mysql_options(mysql, MYSQL_OPT_CONNECT_TIMEOUT, &timeout) != 0 ||
        mysql_options(mysql, MYSQL_OPT_READ_TIMEOUT, &io_timeout) != 0 ||
        mysql_options(mysql, MYSQL_OPT_WRITE_TIMEOUT, &io_timeout) != 0 ||
        mysql_options(mysql, MYSQL_SET_CHARSET_NAME, database->charset) != 0 ||
        mysql_real_connect(mysql, database->host, database->user, database->password,
            database->name, database->port, NULL, CLIENT_FOUND_ROWS) == NULL ||
        mysql_autocommit(mysql, 1) != 0) {
        mysql_close(mysql);
        return CG_DATABASE_ERROR;
    }
    database->mysql = mysql;
    return CG_DATABASE_OK;
}

int cg_database_open_mysql(const cg_database_mysql_config *config, cg_database **out)
{
    cg_database *database;

    if (out == NULL) return CG_DATABASE_ERROR;
    *out = NULL;
    if (config == NULL || config->host == NULL || config->user == NULL || config->password == NULL ||
        config->name == NULL || *config->name == '\0' || config->charset == NULL ||
        *config->charset == '\0' || config->port > 65535 ||
        pthread_once(&mysql_once, initialize_mysql) != 0 || !mysql_ready) return CG_DATABASE_ERROR;
    database = calloc(1, sizeof(*database));
    if (database == NULL) return CG_DATABASE_ERROR;
    database->host = copy_text(config->host, strlen(config->host));
    database->user = copy_text(config->user, strlen(config->user));
    database->password = copy_text(config->password, strlen(config->password));
    database->name = copy_text(config->name, strlen(config->name));
    database->charset = copy_text(config->charset, strlen(config->charset));
    database->port = config->port == 0 ? 3306 : config->port;
    if (!database->host || !database->user || !database->password || !database->name ||
        !database->charset || cg_database_ensure_connected(database) != CG_DATABASE_OK) {
        cg_database_close(database);
        return CG_DATABASE_ERROR;
    }
    *out = database;
    return CG_DATABASE_OK;
}

int cg_database_busy_timeout(cg_database *database, int milliseconds)
{
    if (database == NULL || milliseconds < 0) return CG_DATABASE_ERROR;
    if (database->sqlite != NULL) return sqlite3_busy_timeout(database->sqlite, milliseconds);
    return CG_DATABASE_OK;
}

int cg_database_thread_init(cg_database *database)
{
    if (database == NULL) return 0;
    return database->sqlite != NULL || mysql_thread_init() == 0;
}

void cg_database_thread_end(cg_database *database)
{
    if (cg_database_is_mysql(database)) mysql_thread_end();
}

int cg_database_close(cg_database *database)
{
    int result;

    if (database == NULL) return CG_DATABASE_OK;
    if (database->statements != 0) return CG_DATABASE_ERROR;
    if (database->sqlite != NULL) {
        result = sqlite3_close(database->sqlite);
        if (result != SQLITE_OK) return result;
    }
    if (database->mysql != NULL) mysql_close(database->mysql);
    free(database->host);
    free(database->user);
    free(database->password);
    free(database->name);
    free(database->charset);
    clear_savepoints(database, 0);
    free(database->savepoints);
    free(database);
    return CG_DATABASE_OK;
}

int cg_database_get_autocommit(cg_database *database)
{
    if (database == NULL) return 0;
    if (database->sqlite != NULL) return sqlite3_get_autocommit(database->sqlite);
    return database->mysql != NULL && !database->transaction;
}

int cg_database_changes(cg_database *database)
{
    if (database == NULL) return 0;
    if (database->sqlite != NULL) return sqlite3_changes(database->sqlite);
    return database->changes;
}

int cg_database_is_mysql(const cg_database *database)
{
    return database != NULL && database->sqlite == NULL;
}

static void discard_mysql_connection(cg_database *database)
{
    mysql_close(database->mysql);
    database->mysql = NULL;
    clear_savepoints(database, 0);
    database->transaction = 0;
    database->savepoint_transaction = 0;
    database->changes = 0;
}

int cg_database_prepare_job(cg_database *database)
{
    struct timespec now;
    const int idle_probe_seconds = 60;

    if (database == NULL) return CG_DATABASE_ERROR;
    if (database->sqlite != NULL) return CG_DATABASE_OK;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) now.tv_sec = 0;
    if (database->mysql != NULL &&
        (database->last_job_started == 0 || now.tv_sec == 0 ||
         now.tv_sec - database->last_job_started >= idle_probe_seconds) &&
        mysql_ping(database->mysql) != 0) {
        discard_mysql_connection(database);
    }
    database->last_job_started = now.tv_sec;
    return cg_database_ensure_connected(database);
}

void cg_database_rollback_mysql_save(cg_database *database)
{
    if (!cg_database_is_mysql(database)) return;
    if (cg_database_exec(database, "ROLLBACK") != CG_DATABASE_OK && database->mysql != NULL) {
        discard_mysql_connection(database);
    }
    database->changes = 0;
}

static int mysql_command(cg_database *database, const char *sql)
{
    MYSQL_RES *result;

    if (mysql_real_query(database->mysql, sql, (unsigned long)strlen(sql)) != 0) return CG_DATABASE_ERROR;
    result = mysql_store_result(database->mysql);
    if (result != NULL) mysql_free_result(result);
    else if (mysql_field_count(database->mysql) != 0) return CG_DATABASE_ERROR;
    return CG_DATABASE_OK;
}

static const char *savepoint_name(const char *text)
{
    if (*text == '\0') return NULL;
    for (const char *cursor = text; *cursor != '\0'; ++cursor) {
        if (!isalnum((unsigned char)*cursor) && *cursor != '_') return NULL;
    }
    return text;
}

int cg_database_exec(cg_database *database, const char *sql)
{
    const char *name;
    int rollback;
    size_t index;
    int result;

    if (database == NULL || sql == NULL) return CG_DATABASE_ERROR;
    if (database->sqlite != NULL) return sqlite3_exec(database->sqlite, sql, NULL, NULL, NULL);
    if (database->mysql == NULL) return CG_DATABASE_ERROR;
    if (strcmp(sql, "BEGIN") == 0 || strcmp(sql, "COMMIT") == 0 || strcmp(sql, "ROLLBACK") == 0) {
        result = mysql_command(database, sql);
        if (result == CG_DATABASE_OK) {
            clear_savepoints(database, 0);
            database->transaction = strcmp(sql, "BEGIN") == 0;
            database->savepoint_transaction = 0;
        }
        return result;
    }
    if (strncmp(sql, "SAVEPOINT ", 10) == 0) {
        char **names;
        char *copy;
        int started = !database->transaction;

        name = savepoint_name(sql + 10);
        if (name == NULL || database->savepoint_count == SIZE_MAX / sizeof(*names)) return CG_DATABASE_ERROR;
        copy = copy_text(name, strlen(name));
        if (copy == NULL) return CG_DATABASE_ERROR;
        names = realloc(database->savepoints, (database->savepoint_count + 1) * sizeof(*names));
        if (names == NULL) {
            free(copy);
            return CG_DATABASE_ERROR;
        }
        database->savepoints = names;
        if (started) {
            if (mysql_command(database, "START TRANSACTION") != CG_DATABASE_OK) {
                free(copy);
                return CG_DATABASE_ERROR;
            }
            database->transaction = 1;
            database->savepoint_transaction = 1;
        }
        result = mysql_command(database, sql);
        if (result != CG_DATABASE_OK) {
            free(copy);
            if (started && mysql_command(database, "ROLLBACK") == CG_DATABASE_OK) {
                database->transaction = 0;
                database->savepoint_transaction = 0;
            }
            return result;
        }
        database->savepoints[database->savepoint_count++] = copy;
        return CG_DATABASE_OK;
    }
    rollback = strncmp(sql, "ROLLBACK TO ", 12) == 0;
    if (rollback || strncmp(sql, "RELEASE ", 8) == 0) {
        char *command;
        size_t length;

        name = savepoint_name(sql + (rollback ? 12 : 8));
        if (name == NULL) return CG_DATABASE_ERROR;
        index = database->savepoint_count;
        while (index != 0 && strcmp(database->savepoints[index - 1], name) != 0) --index;
        if (index == 0) return CG_DATABASE_ERROR;
        --index;
        if (!rollback && index == 0 && database->savepoint_transaction) {
            result = mysql_command(database, "COMMIT");
            if (result == CG_DATABASE_OK) {
                clear_savepoints(database, 0);
                database->transaction = 0;
                database->savepoint_transaction = 0;
            }
            return result;
        }
        length = strlen(name);
        if (length > SIZE_MAX - 24) return CG_DATABASE_ERROR;
        command = malloc(length + 24);
        if (command == NULL) return CG_DATABASE_ERROR;
        snprintf(command, length + 24, "%s SAVEPOINT %s", rollback ? "ROLLBACK TO" : "RELEASE", name);
        result = mysql_command(database, command);
        free(command);
        if (result == CG_DATABASE_OK) clear_savepoints(database, index + (rollback ? 1 : 0));
        return result;
    }
    return mysql_command(database, sql);
}

static char *mysql_parameters(const char *sql, cg_database_statement *statement)
{
    size_t length = strlen(sql);
    char *copy;
    size_t used = 0;
    unsigned char quote = 0;

    if (length == SIZE_MAX || length > SIZE_MAX / sizeof(*statement->parameter_map)) return NULL;
    copy = malloc(length + 1);
    statement->parameter_map = malloc((length == 0 ? 1 : length) * sizeof(*statement->parameter_map));
    if (copy == NULL || statement->parameter_map == NULL) {
        free(copy);
        return NULL;
    }
    for (size_t i = 0; i < length; ++i) {
        unsigned char byte = (unsigned char)sql[i];

        copy[used++] = (char)byte;
        if (quote != 0) {
            if (byte == quote) {
                if (i + 1 < length && (unsigned char)sql[i + 1] == quote) copy[used++] = sql[++i];
                else quote = 0;
            } else if (byte == '\\' && i + 1 < length) copy[used++] = sql[++i];
        } else if (byte == '\'' || byte == '"' || byte == '`') {
            quote = byte;
        } else if (byte == '?') {
            size_t index = 0;
            int numbered = i + 1 < length && sql[i + 1] >= '0' && sql[i + 1] <= '9';

            while (i + 1 < length && sql[i + 1] >= '0' && sql[i + 1] <= '9') {
                unsigned digit = (unsigned)(sql[++i] - '0');

                if (index > ((size_t)INT_MAX - digit) / 10) goto failed;
                index = index * 10 + digit;
            }
            if (!numbered) index = statement->parameter_count + 1;
            if (index == 0 || index > INT_MAX) goto failed;
            if (statement->parameter_count < index) statement->parameter_count = index;
            statement->parameter_map[statement->physical_count++] = index - 1;
        }
    }
    copy[used] = '\0';
    return copy;

failed:
    free(copy);
    return NULL;
}

int cg_database_prepare(cg_database *database, const char *sql, cg_database_statement **out)
{
    cg_database_statement *statement;
    char *translated;

    if (out == NULL) return CG_DATABASE_ERROR;
    *out = NULL;
    if (database == NULL || sql == NULL || (database->sqlite == NULL && database->mysql == NULL))
        return CG_DATABASE_ERROR;
    statement = calloc(1, sizeof(*statement));
    if (statement == NULL) return CG_DATABASE_ERROR;
    statement->database = database;
    ++database->statements;
    if (database->sqlite != NULL) {
        if (sqlite3_prepare_v2(database->sqlite, sql, -1, &statement->sqlite, NULL) != SQLITE_OK ||
            statement->sqlite == NULL) goto failed;
    } else {
        translated = mysql_parameters(sql, statement);
        if (translated == NULL) goto failed;
        statement->mysql = mysql_stmt_init(database->mysql);
        if (statement->mysql == NULL ||
            mysql_stmt_prepare(statement->mysql, translated, (unsigned long)strlen(translated)) != 0) {
            free(translated);
            goto failed;
        }
        free(translated);
        if (mysql_stmt_param_count(statement->mysql) != statement->physical_count ||
            statement->parameter_count > SIZE_MAX / sizeof(*statement->parameters) ||
            statement->physical_count > SIZE_MAX / sizeof(*statement->input)) goto failed;
        if (statement->parameter_count != 0) {
            statement->parameters = calloc(statement->parameter_count, sizeof(*statement->parameters));
            if (statement->parameters == NULL) goto failed;
            for (size_t i = 0; i < statement->parameter_count; ++i) statement->parameters[i].type = MYSQL_TYPE_NULL;
        }
        if (statement->physical_count != 0) {
            statement->input = calloc(statement->physical_count, sizeof(*statement->input));
            if (statement->input == NULL) goto failed;
        }
        statement->column_count = mysql_stmt_field_count(statement->mysql);
        if (statement->column_count != 0) {
            statement->output = calloc(statement->column_count, sizeof(*statement->output));
            statement->values = calloc(statement->column_count, sizeof(*statement->values));
            statement->lengths = calloc(statement->column_count, sizeof(*statement->lengths));
            statement->nulls = calloc(statement->column_count, sizeof(*statement->nulls));
            if (statement->output == NULL || statement->values == NULL ||
                statement->lengths == NULL || statement->nulls == NULL) goto failed;
            for (unsigned i = 0; i < statement->column_count; ++i) {
                statement->output[i].buffer_type = MYSQL_TYPE_STRING;
                statement->output[i].length = statement->lengths + i;
                statement->output[i].is_null = statement->nulls + i;
            }
        }
    }
    *out = statement;
    return CG_DATABASE_OK;

failed:
    cg_database_finalize(statement);
    return CG_DATABASE_ERROR;
}

static database_parameter *parameter_at(cg_database_statement *statement, int index)
{
    if (statement == NULL || statement->mysql == NULL || statement->executed || index < 1 ||
        (size_t)index > statement->parameter_count) return NULL;
    return statement->parameters + index - 1;
}

int cg_database_bind_int(cg_database_statement *statement, int index, int value)
{
    database_parameter *parameter;

    if (statement == NULL) return CG_DATABASE_ERROR;
    if (statement->sqlite != NULL) return sqlite3_bind_int(statement->sqlite, index, value);
    parameter = parameter_at(statement, index);
    if (parameter == NULL) return CG_DATABASE_ERROR;
    free(parameter->text);
    parameter->text = NULL;
    parameter->number = value;
    parameter->type = MYSQL_TYPE_LONG;
    return CG_DATABASE_OK;
}

int cg_database_bind_null(cg_database_statement *statement, int index)
{
    database_parameter *parameter;

    if (statement == NULL) return CG_DATABASE_ERROR;
    if (statement->sqlite != NULL) return sqlite3_bind_null(statement->sqlite, index);
    parameter = parameter_at(statement, index);
    if (parameter == NULL) return CG_DATABASE_ERROR;
    free(parameter->text);
    parameter->text = NULL;
    parameter->type = MYSQL_TYPE_NULL;
    return CG_DATABASE_OK;
}

int cg_database_bind_text(cg_database_statement *statement, int index, const char *value, int length)
{
    database_parameter *parameter;
    char *copy;
    size_t size;

    if (statement == NULL) return CG_DATABASE_ERROR;
    if (statement->sqlite != NULL) return sqlite3_bind_text(statement->sqlite, index, value, length, SQLITE_TRANSIENT);
    if (value == NULL) return cg_database_bind_null(statement, index);
    parameter = parameter_at(statement, index);
    if (parameter == NULL) return CG_DATABASE_ERROR;
    size = length < 0 ? strlen(value) : (size_t)length;
    if (size > ULONG_MAX) return CG_DATABASE_ERROR;
    copy = copy_text(value, size);
    if (copy == NULL) return CG_DATABASE_ERROR;
    free(parameter->text);
    parameter->text = copy;
    parameter->length = (unsigned long)size;
    parameter->type = MYSQL_TYPE_STRING;
    return CG_DATABASE_OK;
}

int cg_database_bind_parameter_count(cg_database_statement *statement)
{
    if (statement == NULL) return 0;
    if (statement->sqlite != NULL) return sqlite3_bind_parameter_count(statement->sqlite);
    return (int)statement->parameter_count;
}

static void clear_row(cg_database_statement *statement)
{
    if (statement->values == NULL) return;
    for (unsigned i = 0; i < statement->column_count; ++i) {
        free(statement->values[i]);
        statement->values[i] = NULL;
    }
}

int cg_database_step(cg_database_statement *statement)
{
    int result;

    if (statement == NULL) return CG_DATABASE_ERROR;
    if (statement->sqlite != NULL) return sqlite3_step(statement->sqlite);
    if (statement->result == CG_DATABASE_ERROR) return CG_DATABASE_ERROR;
    if (statement->result == CG_DATABASE_DONE) return CG_DATABASE_DONE;
    statement->result = CG_DATABASE_ERROR;
    if (!statement->executed) {
        for (size_t i = 0; i < statement->physical_count; ++i) {
            database_parameter *parameter = statement->parameters + statement->parameter_map[i];
            MYSQL_BIND *binding = statement->input + i;

            binding->buffer_type = parameter->type;
            binding->buffer = parameter->type == MYSQL_TYPE_LONG ? (void *)&parameter->number : parameter->text;
            binding->buffer_length = parameter->type == MYSQL_TYPE_LONG ? sizeof(parameter->number) : parameter->length;
            binding->length = parameter->type == MYSQL_TYPE_STRING ? &parameter->length : NULL;
        }
        if ((statement->physical_count != 0 && mysql_stmt_bind_param(statement->mysql, statement->input) != 0) ||
            mysql_stmt_execute(statement->mysql) != 0) return CG_DATABASE_ERROR;
        statement->executed = 1;
        if (statement->column_count == 0) {
            my_ulonglong changes = mysql_stmt_affected_rows(statement->mysql);

            if (changes == (my_ulonglong)-1) return CG_DATABASE_ERROR;
            statement->database->changes = changes > INT_MAX ? INT_MAX : (int)changes;
            statement->result = CG_DATABASE_DONE;
            return CG_DATABASE_DONE;
        }
        if (mysql_stmt_store_result(statement->mysql) != 0 ||
            mysql_stmt_bind_result(statement->mysql, statement->output) != 0) return CG_DATABASE_ERROR;
    }
    clear_row(statement);
    result = mysql_stmt_fetch(statement->mysql);
    if (result == MYSQL_NO_DATA) {
        statement->result = CG_DATABASE_DONE;
        return CG_DATABASE_DONE;
    }
    if (result != 0 && result != MYSQL_DATA_TRUNCATED) return CG_DATABASE_ERROR;
    for (unsigned i = 0; i < statement->column_count; ++i) {
        MYSQL_BIND column = statement->output[i];

        if (statement->nulls[i]) continue;
        if (statement->lengths[i] > INT_MAX || statement->lengths[i] == SIZE_MAX) return CG_DATABASE_ERROR;
        statement->values[i] = malloc((size_t)statement->lengths[i] + 1);
        if (statement->values[i] == NULL) return CG_DATABASE_ERROR;
        column.buffer = statement->values[i];
        column.buffer_length = statement->lengths[i];
        if (mysql_stmt_fetch_column(statement->mysql, &column, i, 0) != 0) return CG_DATABASE_ERROR;
        statement->values[i][statement->lengths[i]] = '\0';
    }
    statement->result = CG_DATABASE_ROW;
    return CG_DATABASE_ROW;
}

int cg_database_reset(cg_database_statement *statement)
{
    int previous;

    if (statement == NULL) return CG_DATABASE_ERROR;
    if (statement->sqlite != NULL) return sqlite3_reset(statement->sqlite);
    previous = statement->result;
    if (mysql_stmt_free_result(statement->mysql) != 0 || mysql_stmt_reset(statement->mysql) != 0) return CG_DATABASE_ERROR;
    clear_row(statement);
    statement->executed = 0;
    statement->result = CG_DATABASE_OK;
    return previous == CG_DATABASE_ERROR ? CG_DATABASE_ERROR : CG_DATABASE_OK;
}

int cg_database_clear_bindings(cg_database_statement *statement)
{
    if (statement == NULL) return CG_DATABASE_ERROR;
    if (statement->sqlite != NULL) return sqlite3_clear_bindings(statement->sqlite);
    if (statement->executed) return CG_DATABASE_ERROR;
    for (size_t i = 0; i < statement->parameter_count; ++i) {
        free(statement->parameters[i].text);
        memset(statement->parameters + i, 0, sizeof(*statement->parameters));
        statement->parameters[i].type = MYSQL_TYPE_NULL;
    }
    return CG_DATABASE_OK;
}

int cg_database_finalize(cg_database_statement *statement)
{
    int result = CG_DATABASE_OK;

    if (statement == NULL) return result;
    if (statement->sqlite != NULL) result = sqlite3_finalize(statement->sqlite);
    if (statement->mysql != NULL && mysql_stmt_close(statement->mysql) != 0) result = CG_DATABASE_ERROR;
    if (statement->result == CG_DATABASE_ERROR) result = CG_DATABASE_ERROR;
    if (statement->parameters != NULL) {
        for (size_t i = 0; i < statement->parameter_count; ++i) free(statement->parameters[i].text);
    }
    clear_row(statement);
    free(statement->parameters);
    free(statement->parameter_map);
    free(statement->input);
    free(statement->output);
    free(statement->values);
    free(statement->lengths);
    free(statement->nulls);
    --statement->database->statements;
    free(statement);
    return result;
}

int cg_database_column_count(cg_database_statement *statement)
{
    if (statement == NULL) return 0;
    if (statement->sqlite != NULL) return sqlite3_column_count(statement->sqlite);
    return statement->column_count > INT_MAX ? 0 : (int)statement->column_count;
}

int cg_database_column_type(cg_database_statement *statement, int index)
{
    if (statement == NULL) return CG_DATABASE_NULL;
    if (statement->sqlite != NULL) return sqlite3_column_type(statement->sqlite, index);
    if (statement->result != CG_DATABASE_ROW || index < 0 || (unsigned)index >= statement->column_count ||
        statement->nulls[index]) return CG_DATABASE_NULL;
    return CG_DATABASE_TEXT;
}

const unsigned char *cg_database_column_text(cg_database_statement *statement, int index)
{
    if (statement == NULL) return NULL;
    if (statement->sqlite != NULL) return sqlite3_column_text(statement->sqlite, index);
    if (statement->result != CG_DATABASE_ROW || index < 0 || (unsigned)index >= statement->column_count ||
        statement->nulls[index]) return NULL;
    return statement->values[index];
}

int cg_database_column_bytes(cg_database_statement *statement, int index)
{
    if (statement == NULL) return 0;
    if (statement->sqlite != NULL) return sqlite3_column_bytes(statement->sqlite, index);
    if (statement->result != CG_DATABASE_ROW || index < 0 || (unsigned)index >= statement->column_count ||
        statement->nulls[index]) return 0;
    return (int)statement->lengths[index];
}

int cg_database_column_int(cg_database_statement *statement, int index)
{
    const unsigned char *text;
    uint32_t value;

    if (statement == NULL) return 0;
    if (statement->sqlite != NULL) return sqlite3_column_int(statement->sqlite, index);
    text = cg_database_column_text(statement, index);
    if (text == NULL) return 0;
    value = (uint32_t)strtoll((const char *)text, NULL, 10);
    return value <= INT32_MAX ? (int)value : -1 - (int)(UINT32_MAX - value);
}
