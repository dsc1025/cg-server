#include "login_worker.h"
#include "guild_sqlite.h"

#include "database.h"
#include <string.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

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
    if (cg_database_exec(database, "ROLLBACK TO cg_logout") == CG_DATABASE_OK) {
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
    if (cg_database_exec(database, "ROLLBACK TO cg_checkpoint") == CG_DATABASE_OK) {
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
    job.cdkey[sizeof(job.cdkey) - 1] = '\0';
    job.password[sizeof(job.password) - 1] = '\0';
    job.client_info[sizeof(job.client_info) - 1] = '\0';
    job.ip[sizeof(job.ip) - 1] = '\0';
    job.message[0] = '\0';
    job.trial = 0;
    cg_account_sqlite_init(&sqlite_context, worker->database, &store);
    if (job.kind == CG_LOGIN_JOB_AUTH) {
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
    } else if (job.kind == CG_LOGIN_JOB_GUILD_DISSOLVE) {
        job.result = cg_guild_sqlite_dissolve(worker->database, job.guild_id, &job.failed_queries);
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
    if (!cg_login_queue_complete(queue, ticket, &job)) return -1;
    return 1;
}
