#include "login_worker.h"
#include "guild_sqlite.h"

#include "database.h"
#include <string.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static int upgrade_account(cg_database *database, const cg_login_job *job)
{
    cg_database_statement *query = NULL;
    int mode = job->upgrade_mode;
    const char *account_sql;
    const char *key_sql;
    int version;
    switch (mode) {
    case 1:
    case 2:
        version = mode == 1 ? 4 : 6;
        account_sql = "UPDATE tbl_user SET TrialFlg=? WHERE CdKey=? AND ExpFlg=0 AND TrialFlg IN (0,2)";
        key_sql = "UPDATE tbl_product SET UseFlg=1,VerUpdate=?,LinkCdKey=? "
                  "WHERE ProductKey=? AND Kind=? AND UseFlg<1 AND EnableFlg<>0";
        break;
    case 4:
        version = 7;
        account_sql = "UPDATE tbl_user SET TrialFlg=? WHERE CdKey=? AND TrialFlg=6";
        key_sql = "UPDATE tbl_puk2 SET UseFlg=1,VerUpdate=?,LinkCdKey=? "
                  "WHERE Puk2Key=? AND Kind=? AND UseFlg<1 AND EnableFlg<>0";
        break;
    case 5:
        version = 8;
        account_sql = "UPDATE tbl_user SET TrialFlg=? WHERE CdKey=? AND TrialFlg=7";
        key_sql = "UPDATE tbl_puk3 SET UseFlg=1,VerUpdate=?,LinkCdKey=? "
                  "WHERE Puk3Key=? AND Kind=? AND UseFlg<1 AND EnableFlg<>0";
        break;
    default:
        return 0;
    }
    if (!cg_database_get_autocommit(database) || cg_database_exec(database, "BEGIN") != CG_DATABASE_OK) return 0;
    int ok = cg_database_prepare(database, account_sql, &query) == CG_DATABASE_OK &&
        cg_database_bind_int(query, 1, version) == CG_DATABASE_OK &&
        cg_database_bind_text(query, 2, job->cdkey, -1) == CG_DATABASE_OK &&
        cg_database_step(query) == CG_DATABASE_DONE && cg_database_changes(database) == 1;
    if (query != NULL) cg_database_finalize(query);
    if (ok) {
        query = NULL;
        ok = cg_database_prepare(database, key_sql, &query) == CG_DATABASE_OK &&
            cg_database_bind_int(query, 1, job->upgrade_time) == CG_DATABASE_OK &&
            cg_database_bind_text(query, 2, job->cdkey, -1) == CG_DATABASE_OK &&
            cg_database_bind_text(query, 3, job->product_key, -1) == CG_DATABASE_OK &&
            cg_database_bind_int(query, 4, mode) == CG_DATABASE_OK &&
            cg_database_step(query) == CG_DATABASE_DONE && cg_database_changes(database) == 1;
        if (query != NULL) cg_database_finalize(query);
    }
    if (ok && cg_database_exec(database, "COMMIT") == CG_DATABASE_OK) return 1;
    cg_database_exec(database, "ROLLBACK");
    return 0;
}

static void select_character(cg_login_worker *worker, cg_account_store *store, cg_login_job *job)
{
    char server[256];
    int count = 0;
    int locked;
    int down;
    time_t current;

    job->result = 0;
    if (worker->ip_limit != 0 && store->count_ip(store->context, job->ip, &count) &&
        count >= worker->ip_limit) {
        memcpy(job->message, "locked:", 8);
        return;
    }
    locked = cg_character_sqlite_check_lock(worker->database, job->cdkey, server, sizeof(server));
    if (locked > 0) {
        snprintf(job->message, sizeof(job->message), "locked:%s", server);
        return;
    }
    current = time(NULL);
    if (locked < 0 || worker->server_name == NULL || current < 0 || current > INT_MAX) {
        memcpy(job->message, "load failed", 12);
        return;
    }
    if (!cg_character_sqlite_lock(worker->database, job->cdkey, worker->server_name,
                                    job->selection.registration, (int)current, job->ip)) {
        memcpy(job->message, "locked", 7);
        return;
    }
    job->lock_time = (int32_t)current;
    if (!cg_character_sqlite_user_flags(worker->database, job->cdkey, &job->trial, &down) ||
        !cg_character_bundle_load(worker->database, job->cdkey,
                                    job->selection.registration, &job->bundle)) {
        job->selection_unlock_pending = !cg_character_sqlite_unlock_selection(worker->database,
            job->cdkey, worker->server_name, job->selection.registration, job->lock_time);
        memcpy(job->message, "load failed", 12);
        return;
    }
    job->result = 1;
}

static int save_and_unlock(cg_login_worker *worker, cg_login_job *job)
{
    cg_database *database = worker->database;
    int unlocked;

    if (cg_database_exec(database, "SAVEPOINT cg_logout") != CG_DATABASE_OK) {
        memcpy(job->message, "Cannot save", 12);
        return 0;
    }
    unlocked = cg_character_sqlite_unlock_owned(database, job->cdkey, worker->server_name,
                                                 job->selection.registration, job->lock_time);
    if (unlocked <= 0) {
        memcpy(job->message, "Cannot unlock", 14);
    } else if (!cg_character_bundle_replace(database, job->cdkey, job->selection.registration, job->bundle)) {
        memcpy(job->message, "Cannot save", 12);
    } else if (cg_database_exec(database, "RELEASE cg_logout") == CG_DATABASE_OK) {
        return 1;
    } else {
        memcpy(job->message, "Cannot save", 12);
    }
    if (!cg_database_is_mysql(database) &&
        cg_database_exec(database, "ROLLBACK TO cg_logout") == CG_DATABASE_OK) {
        cg_database_exec(database, "RELEASE cg_logout");
    }
    return unlocked < 0 ? -1 : 0;
}

static int save_checkpoint(cg_login_worker *worker, const cg_login_job *job)
{
    cg_database *database = worker->database;

    int owned;

    if (cg_database_exec(database, "SAVEPOINT cg_checkpoint") != CG_DATABASE_OK) return 0;
    owned = cg_character_sqlite_owns_lock(database, job->cdkey, worker->server_name,
                                        job->selection.registration, job->lock_time);
    if (owned == 1 &&
        cg_character_bundle_replace(database, job->cdkey, job->selection.registration, job->bundle) &&
        cg_database_exec(database, "RELEASE cg_checkpoint") == CG_DATABASE_OK) return 1;
    if (!cg_database_is_mysql(database) &&
        cg_database_exec(database, "ROLLBACK TO cg_checkpoint") == CG_DATABASE_OK) {
        cg_database_exec(database, "RELEASE cg_checkpoint");
    }
    return owned == 0 ? -1 : 0;
}

int cg_login_worker_step(cg_login_worker *worker, cg_login_queue *queue)
{
    cg_login_job job;
    cg_account_sqlite sqlite_context;
    cg_account_store store;
    size_t ticket;
    int result;

    if (worker == NULL || worker->database == NULL || queue == NULL) return -1;
    if (!cg_login_queue_take(queue, &job, &ticket)) return 0;
    if (cg_database_prepare_job(worker->database) != CG_DATABASE_OK)
        return cg_login_queue_return_unstarted(queue, ticket) ? 0 : -1;
    job.cdkey[sizeof(job.cdkey) - 1] = '\0';
    job.password[sizeof(job.password) - 1] = '\0';
    job.client_info[sizeof(job.client_info) - 1] = '\0';
    job.ip[sizeof(job.ip) - 1] = '\0';
    job.message[0] = '\0';
    if (job.kind != CG_LOGIN_JOB_SET_TRIAL) job.trial = 0;
    cg_account_sqlite_init(&sqlite_context, worker->database, &store);
    if (job.kind == CG_LOGIN_JOB_REGISTER_INFO || job.kind == CG_LOGIN_JOB_REGISTER) {
        cg_registration_process(worker->database, &worker->registration, &job);
        memset(job.password, 0, sizeof(job.password));
    } else if (job.kind == CG_LOGIN_JOB_AUTH) {
        int bad_message = 0;

        result = cg_account_authenticate(&store, job.cdkey, job.password, job.ip,
                                            worker->ip_limit, &bad_message);
        job.result = result != 0;
        if (job.result == 0) {
            int down;

            if (!cg_character_sqlite_user_flags(worker->database, job.cdkey, &job.trial, &down))
                job.result = 1;
            else if (job.trial != 8)
                job.result = CG_LOGIN_AUTH_VERSION_ERROR;
        }
        if (getenv("CG_LOGIN_TRACE"))
            fprintf(stderr, "[login] auth worker slot=%d serial=%d account_result=%d result=%d\n",
                    job.slot, job.serial, result, job.result);
    } else if (job.kind == CG_LOGIN_JOB_LIST) {
        int count = 0;

        if (worker->ip_limit != 0 &&
            store.count_ip(store.context, job.ip, &count) && count >= worker->ip_limit) {
            memcpy(job.message, "locked:", 8);
            job.result = 0;
        } else {
            job.result = cg_character_sqlite_list(worker->database, job.cdkey,
                            &worker->lookup, job.message, sizeof(job.message), &job.trial);
            if (job.result < 0) job.message[0] = '\0';
        }
    } else if (job.kind == CG_LOGIN_JOB_SELECT) {
        select_character(worker, &store, &job);
    } else if (job.kind == CG_LOGIN_JOB_UNLOCK_SELECTION) {
        job.result = cg_character_sqlite_unlock_selection(worker->database, job.cdkey,
                        worker->server_name, job.selection.registration, job.lock_time);
    } else if (job.kind == CG_LOGIN_JOB_UNLOCK) {
        job.result = cg_character_sqlite_unlock(worker->database, job.cdkey);
    } else if (job.save_created_guild && (job.kind == CG_LOGIN_JOB_SAVE || job.kind == CG_LOGIN_JOB_CHECKPOINT) &&
               !cg_character_bundle_set_guild_leader(job.bundle, job.guild_id, job.leader_sequence)) {
        job.result = 0;
        memcpy(job.message, "Cannot save", 12);
    } else if (job.kind == CG_LOGIN_JOB_SAVE) {
        job.result = save_and_unlock(worker, &job);
    } else if (job.kind == CG_LOGIN_JOB_CHECKPOINT) {
        job.result = save_checkpoint(worker, &job);
        if (!job.result) memcpy(job.message, "Cannot save", 12);
    } else if (job.kind == CG_LOGIN_JOB_CREATE) {
        const char *message = "";
        time_t current = time(NULL);

        job.result = current >= 0 && (uintmax_t)current <= UINT32_MAX &&
            cg_character_bundle_create(worker->database, job.cdkey, job.bundle,
                                        (uint32_t)current, &message);
        if (job.result) {
            job.selection.registration = atoi((const char *)job.bundle->character->values[49]);
        }
        snprintf(job.message, sizeof(job.message), "%s", message);
    } else if (job.kind == CG_LOGIN_JOB_GET_GUILD) {
        cg_database_statement *query = NULL;
        int step = cg_database_prepare(worker->database,
            "SELECT c.Name,(SELECT COUNT(*) FROM tbl_character m WHERE m.guildID=g.guildID) "
            "FROM tbl_guild g JOIN tbl_character c ON c.CdKey=g.CdKey AND c.RegistNumber=g.RegistNumber "
            "WHERE g.guildID=? AND g.serverNumber=?", &query);
        if (step == CG_DATABASE_OK) step = cg_database_bind_int(query, 1, job.guild_id);
        if (step == CG_DATABASE_OK) step = cg_database_bind_int(query, 2, job.guild_server);
        if (step == CG_DATABASE_OK) step = cg_database_step(query);
        job.result = step == CG_DATABASE_ROW;
        if (job.result) {
            const unsigned char *name = cg_database_column_text(query, 0);
            snprintf(job.message, sizeof(job.message), "Guild ID=%d Leader=%s Members=%d", job.guild_id,
                     name == NULL ? "" : (const char *)name, cg_database_column_int(query, 1));
        } else snprintf(job.message, sizeof(job.message), "%s",
                        step == CG_DATABASE_DONE ? "Guild or leader not found on this server." : "Guild lookup failed.");
        if (query != NULL) cg_database_finalize(query);
    } else if (job.kind == CG_LOGIN_JOB_CDKEY_SEARCH || job.kind == CG_LOGIN_JOB_ISAO_SEARCH) {
        cg_database_statement *query = NULL;
        const char *sql = job.kind == CG_LOGIN_JOB_CDKEY_SEARCH ?
            "SELECT u.CdKey,u.AccountID,u.SequenceNumber,u.EnableFlg,u.UseFlg,u.BadMsg,u.TrialFlg,u.DownFlg,u.ExpFlg,"
            "c.Name,c.RegistNumber,c.Lv,c.Fame,c.MainJob,c.DuelPoint,c.CdKey "
            "FROM tbl_user u INNER JOIN tbl_character c ON c.CdKey=u.CdKey "
            "WHERE u.CdKey=? ORDER BY c.RegistNumber" :
            "SELECT CdKey,AccountID,SequenceNumber,EnableFlg,UseFlg,BadMsg,TrialFlg,DownFlg,ExpFlg FROM tbl_user WHERE AccountID=? ORDER BY CdKey";
        int step = cg_database_prepare(worker->database, sql, &query);
        if (step == CG_DATABASE_OK) step = cg_database_bind_text(query, 1, job.search_account, -1);
        size_t used = 0;
        size_t omitted = 0;
        char *output = job.message;
        size_t capacity = sizeof(job.message);
        if (step == CG_DATABASE_OK) {
            while ((step = cg_database_step(query)) == CG_DATABASE_ROW) {
                if (omitted != 0) {
                    ++omitted;
                    continue;
                }
                char row[640];
                int n = 0;
                if (used == 0 || job.kind == CG_LOGIN_JOB_ISAO_SEARCH) {
                    const unsigned char *key = cg_database_column_text(query, 0);
                    const unsigned char *id = cg_database_column_text(query, 1);
                    n = snprintf(row, sizeof(row),
                        "CdKey=%s\nSequenceNumber=%d\nAccountID=%s\nEnableFlg=%d\nUseFlg=%d\nBadMsg=%d\nTrialFlg=%d\nDownFlg=%d\nExpFlg=%d, ",
                        key ? (const char *)key : "NULL", cg_database_column_int(query, 2),
                        id ? (const char *)id : "NULL", cg_database_column_int(query, 3),
                        cg_database_column_int(query, 4), cg_database_column_int(query, 5),
                        cg_database_column_int(query, 6), cg_database_column_int(query, 7), cg_database_column_int(query, 8));
                }
                if (job.kind == CG_LOGIN_JOB_CDKEY_SEARCH && n >= 0 && (size_t)n < sizeof(row)) {
                    const unsigned char *name = cg_database_column_text(query, 9);
                    if (name != NULL) {
                        const unsigned char *character_key = cg_database_column_text(query, 15);
                        int extra = snprintf(row + n, sizeof(row) - (size_t)n,
                            "CdKey=%s\nName=%s\nRegistNumber=%d\nLv=%d\nFame=%d\nMainJob=%d\nDuelPoint=%d, ",
                            character_key ? (const char *)character_key : "", (const char *)name,
                            cg_database_column_int(query, 10), cg_database_column_int(query, 11),
                            cg_database_column_int(query, 12), cg_database_column_int(query, 13), cg_database_column_int(query, 14));
                        n = extra < 0 ? -1 : n + extra;
                    }
                }
                if (n < 0 || (size_t)n >= sizeof(row)) {
                    step = -1;
                    break;
                }
                size_t needed = used + (size_t)n + sizeof("\nAdditional matches omitted: ") +
                                3 * sizeof(omitted);
                if (needed > capacity && output == job.message) {
                    job.account_lookup_text = malloc(4096);
                    if (job.account_lookup_text != NULL) {
                        memcpy(job.account_lookup_text, output, used + 1);
                        output = job.account_lookup_text;
                        capacity = 4096;
                    }
                }
                if (needed > capacity) {
                    ++omitted;
                    continue;
                }
                memcpy(output + used, row, (size_t)n + 1);
                used += (size_t)n;
            }
        }
        if (query != NULL) cg_database_finalize(query);
        job.result = step == CG_DATABASE_DONE;
        if (!job.result)
            snprintf(output, capacity, "Account lookup failed or result too large.");
        else if (omitted != 0)
            snprintf(output + used, capacity - used, "\nAdditional matches omitted: %zu", omitted);
    } else if (job.kind == CG_LOGIN_JOB_MOVE_CHARACTER) {
        int moved, returned;
        job.result = cg_character_sqlite_transfer(worker->database, job.source_cdkey, job.selection.registration,
                                                 job.target_cdkey, &moved);
        job.forward_moved = job.result;
        if (!job.result) snprintf(job.message, sizeof(job.message), "MoveChar failed.");
        else if (job.reverse_registration < 0)
            snprintf(job.message, sizeof(job.message), "MoveChar success: %s registration=%d.", job.target_cdkey, moved);
        else if (job.reverse_registration == moved) {
            job.result = 0;
            snprintf(job.message, sizeof(job.message),
                     "MoveChar: moved to %s registration=%d; reverse registration refers to the character just moved.",
                     job.target_cdkey, moved);
        } else if (cg_character_sqlite_transfer(worker->database,
                     job.target_cdkey, job.reverse_registration, job.source_cdkey, &returned))
            snprintf(job.message, sizeof(job.message), "MoveChar success: %s registration=%d; %s registration=%d.",
                     job.target_cdkey, moved, job.source_cdkey, returned);
        else {
            job.result = 0;
            snprintf(job.message, sizeof(job.message), "MoveChar: moved to %s registration=%d; reverse transfer failed.",
                     job.target_cdkey, moved);
        }
    } else if (job.kind == CG_LOGIN_JOB_CHANGE_ISAO_ID) {
        cg_database_statement *query = NULL;
        job.result = cg_database_prepare(worker->database,
            "UPDATE tbl_user SET AccountID=? WHERE CdKey=?", &query) == CG_DATABASE_OK &&
            cg_database_bind_text(query, 1, job.search_account, -1) == CG_DATABASE_OK &&
            cg_database_bind_text(query, 2, job.target_cdkey, -1) == CG_DATABASE_OK &&
            cg_database_step(query) == CG_DATABASE_DONE;
        if (query != NULL) cg_database_finalize(query);
        if (job.result && cg_database_changes(worker->database) == 0) {
            query = NULL;
            job.result = cg_database_prepare(worker->database,
                "SELECT AccountID FROM tbl_user WHERE CdKey=?", &query) == CG_DATABASE_OK &&
                cg_database_bind_text(query, 1, job.target_cdkey, -1) == CG_DATABASE_OK &&
                cg_database_step(query) == CG_DATABASE_ROW;
            const unsigned char *stored = job.result ? cg_database_column_text(query, 0) : NULL;
            job.result = stored != NULL && strcmp((const char *)stored, job.search_account) == 0;
            if (query != NULL) cg_database_finalize(query);
        }
    } else if (job.kind == CG_LOGIN_JOB_VERUP) {
        job.result = upgrade_account(worker->database, &job);
    } else if (job.kind == CG_LOGIN_JOB_RESET_VERUP_KEY) {
        cg_database_statement *query = NULL;
        job.result = cg_database_prepare(worker->database,
            "UPDATE tbl_product SET UseFlg=0 WHERE ProductKey=?", &query) == CG_DATABASE_OK &&
            cg_database_bind_text(query, 1, job.product_key, -1) == CG_DATABASE_OK &&
            cg_database_step(query) == CG_DATABASE_DONE;
        if (query != NULL) cg_database_finalize(query);
        if (job.result && cg_database_changes(worker->database) == 0) {
            query = NULL;
            job.result = cg_database_prepare(worker->database,
                "SELECT UseFlg FROM tbl_product WHERE ProductKey=?", &query) == CG_DATABASE_OK &&
                cg_database_bind_text(query, 1, job.product_key, -1) == CG_DATABASE_OK &&
                cg_database_step(query) == CG_DATABASE_ROW && cg_database_column_int(query, 0) == 0;
            if (query != NULL) cg_database_finalize(query);
        }
    } else if (job.kind == CG_LOGIN_JOB_SET_TRIAL) {
        cg_database_statement *query = NULL;
        job.result = job.trial >= 0 && job.trial <= 8 &&
            cg_database_prepare(worker->database, "UPDATE tbl_user SET TrialFlg=? WHERE CdKey=?", &query) == CG_DATABASE_OK &&
            cg_database_bind_int(query, 1, job.trial) == CG_DATABASE_OK &&
            cg_database_bind_text(query, 2, job.cdkey, -1) == CG_DATABASE_OK &&
            cg_database_step(query) == CG_DATABASE_DONE;
        if (query != NULL) cg_database_finalize(query);
        if (job.result && cg_database_changes(worker->database) == 0) {
            int stored, down;
            job.result = cg_character_sqlite_user_flags(worker->database, job.cdkey, &stored, &down) &&
                stored == job.trial;
        }
    } else if (job.kind == CG_LOGIN_JOB_CREATE_GUILD) {
        cg_guild *guild = job.new_guild;
        job.result = guild != NULL && guild->members[0].present && guild->members[0].title_id == 0 &&
            guild->server_number == job.guild_server && guild->registration == job.selection.registration &&
            strncmp(guild->cdkey, job.cdkey, sizeof(job.cdkey)) == 0 &&
            cg_guild_sqlite_create_records(worker->database, guild, job.guild_limit, guild->members[0].sequence);
        if (job.result) {
            job.guild_id = guild->id;
            guild->state = 0;
            guild->members[0].guild_id = guild->id;
        }
    } else if (job.kind == CG_LOGIN_JOB_GUILD_REVIEW) {
        job.result = cg_guild_sqlite_finish_review(worker->database, &job.guild_review);
    } else if (job.kind == CG_LOGIN_JOB_GUILD_DISSOLVE) {
        job.result = cg_guild_sqlite_dissolve(worker->database, job.guild_id, &job.guild_review, &job.failed_queries);
        if (job.failed_queries != 0) {
            snprintf(job.message, sizeof(job.message), "guild queries failed: %u", (unsigned)job.failed_queries);
        }
    } else if (job.kind == CG_LOGIN_JOB_DELETE) {
        result = cg_character_sqlite_delete(worker->database, job.cdkey,
                                                job.selection.registration, &worker->deletion);
        job.result = result > 0;
        if (result < 0) memcpy(job.message, "delete failed guildIDNotGet", 28);
        else if (!result) memcpy(job.message, "delete failed", 14);
    } else {
        job.result = -1;
    }
    cg_account_sqlite_clear(&sqlite_context);
    if ((job.kind == CG_LOGIN_JOB_SAVE || job.kind == CG_LOGIN_JOB_CHECKPOINT) && job.result != 1) {
        cg_database_rollback_mysql_save(worker->database);
    }
    if (!cg_login_queue_complete(queue, ticket, &job)) {
        free(job.account_lookup_text);
        return -1;
    }
    return 1;
}
