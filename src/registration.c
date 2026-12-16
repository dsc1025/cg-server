#include "registration.h"
#include "account_password.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int setting(const cg_setup_config *setup, const char *key, int fallback, int maximum)
{
    const char *text = cg_setup_config_string(setup, key);
    if (text == NULL) return fallback;
    if (!*text || strlen(text) > 6 || strspn(text, "0123456789") != strlen(text)) return -1;
    int value = atoi(text);
    return value <= maximum ? value : -1;
}

cg_registration_config cg_registration_config_read(const cg_setup_config *setup)
{
    cg_registration_config config;
    config.interval = setting(setup, "register_interval", 60, 86400);
    config.limit = setting(setup, "register_limit", 5, 10000);
    config.trial = setting(setup, "register_trial", 8, 8);
    config.enabled = setting(setup, "register_enable", 0, 1) == 1 &&
        config.interval >= 0 && config.limit > 0 && config.trial == 8;
    return config;
}

static int bind_string(cg_database_statement *query, int index, const char *text)
{
    return cg_database_bind_text(query, index, text, (int)strlen(text)) == CG_DATABASE_OK;
}

static int account_exists(cg_database *db, const char *name)
{
    cg_database_statement *query = NULL;
    int status = CG_DATABASE_ERROR;
    if (cg_database_prepare(db, "SELECT 1 FROM tbl_user WHERE CdKey=? OR AccountID=? LIMIT 1", &query) == CG_DATABASE_OK &&
        bind_string(query, 1, name) && bind_string(query, 2, name)) status = cg_database_step(query);
    cg_database_finalize(query);
    return status == CG_DATABASE_ROW ? 1 : status == CG_DATABASE_DONE ? 0 : -1;
}

static int insert_user(cg_database *db, const cg_login_job *job, int trial)
{
    char hash[37];
    cg_database_statement *query = NULL;
    int ok = cg_account_password_hash(job->password, job->cdkey, hash) &&
        cg_database_prepare(db, "INSERT INTO tbl_user (CdKey,AccountID,AccountPassWord,EnableFlg,UseFlg,TrialFlg) "
                            "VALUES (?,?,?,1,1,?)", &query) == CG_DATABASE_OK &&
        bind_string(query, 1, job->cdkey) && bind_string(query, 2, job->cdkey) && bind_string(query, 3, hash) &&
        cg_database_bind_int(query, 4, trial) == CG_DATABASE_OK && cg_database_step(query) == CG_DATABASE_DONE;
    cg_database_finalize(query);
    return ok;
}

static int quota(cg_database *db, const char *ip, int lock, long long *last, int *used)
{
    cg_database_statement *query = NULL;
    if (lock) {
        int ok = cg_database_prepare(db, "INSERT INTO tbl_registration_quota (source_ip) VALUES (?) "
                                     "ON DUPLICATE KEY UPDATE source_ip=source_ip", &query) == CG_DATABASE_OK &&
                 bind_string(query, 1, ip) && cg_database_step(query) == CG_DATABASE_DONE;
        cg_database_finalize(query);
        if (!ok) return 0;
        query = NULL;
    }
    const char *sql = lock ?
        "SELECT last_success,daily_count FROM tbl_registration_quota WHERE source_ip=? FOR UPDATE" :
        "SELECT last_success,daily_count FROM tbl_registration_quota WHERE source_ip=?";
    int status = CG_DATABASE_ERROR;
    if (cg_database_prepare(db, sql, &query) == CG_DATABASE_OK && bind_string(query, 1, ip)) {
        status = cg_database_step(query);
        if (status == CG_DATABASE_ROW) {
            const unsigned char *text = cg_database_column_text(query, 0);
            if (text == NULL) status = CG_DATABASE_ERROR;
            else *last = strtoll((const char *)text, NULL, 10);
            *used = cg_database_column_int(query, 1);
        }
    }
    cg_database_finalize(query);
    return status == CG_DATABASE_ROW || (!lock && status == CG_DATABASE_DONE);
}

static int record_success(cg_database *db, const char *ip, long long now, int used)
{
    cg_database_statement *query = NULL;
    char timestamp[32];
    snprintf(timestamp, sizeof(timestamp), "%lld", now);
    int ok = cg_database_prepare(db, "UPDATE tbl_registration_quota SET last_success=?,daily_count=? WHERE source_ip=?",
                                 &query) == CG_DATABASE_OK && bind_string(query, 1, timestamp) &&
        cg_database_bind_int(query, 2, used) == CG_DATABASE_OK && bind_string(query, 3, ip) &&
        cg_database_step(query) == CG_DATABASE_DONE && cg_database_changes(db) == 1;
    cg_database_finalize(query);
    return ok;
}

void cg_registration_process(cg_database *db, const cg_registration_config *config, cg_login_job *job)
{
    int submit = job->kind == CG_LOGIN_JOB_REGISTER;
    int transaction = 0, used = 0, remaining = 0, wait = 0;
    long long last = 0;
    const char *status = "error";
    if (!config->enabled) {
        status = "disabled";
        goto reply;
    }
    if (!cg_database_is_mysql(db) || !cg_database_get_autocommit(db) || !job->ip[0]) goto reply;
    if (submit) {
        if (cg_database_exec(db, "BEGIN") != CG_DATABASE_OK) goto reply;
        transaction = 1;
    }
    if (!quota(db, job->ip, submit, &last, &used)) goto reply;
    long long now = (long long)time(NULL);
    if (now < 0 || last < 0 || last > now || used < 0) goto reply;
    if ((last + 28800) / 86400 != (now + 28800) / 86400) used = 0;
    remaining = used < config->limit ? config->limit - used : 0;
    if (now - last < config->interval) wait = config->interval - (int)(now - last);
    if (!remaining) {
        int reset = 86400 - (int)((now + 28800) % 86400);
        if (wait < reset) wait = reset;
        status = "limit";
    } else if (wait) status = "cooldown";
    else if (!submit) status = "ok";
    else {
        int exists = account_exists(db, job->cdkey);
        if (exists > 0) status = "duplicate";
        else if (exists == 0 && !insert_user(db, job, config->trial)) {
            cg_database_rollback_mysql_save(db);
            transaction = 0;
            if (account_exists(db, job->cdkey) == 1) status = "duplicate";
        } else if (exists == 0 && record_success(db, job->ip, now, used + 1) &&
                   cg_database_exec(db, "COMMIT") == CG_DATABASE_OK) {
            transaction = 0;
            --remaining;
            wait = config->interval;
            if (!remaining && wait < 86400 - (now + 28800) % 86400) wait = 86400 - (int)((now + 28800) % 86400);
            status = "ok";
        }
    }
reply:
    if (transaction) cg_database_rollback_mysql_save(db);
    snprintf(job->message, sizeof(job->message), "%s %s %d %d %d %d %d \n",
             submit ? "RegisterAccountResult" : "RegisterInfoResult", status, config->enabled,
             config->enabled ? config->interval : 0, config->enabled ? config->limit : 0, remaining, wait);
    if (submit) fprintf(stderr, "[register] slot=%d result=%s\n", job->slot, status);
}
