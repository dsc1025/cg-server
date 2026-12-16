#ifndef CG_LOGIN_QUEUE_H
#define CG_LOGIN_QUEUE_H

#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include "character_bundle.h"
#include "guild_runtime.h"
#include "login_session.h"

typedef enum {
    CG_LOGIN_JOB_AUTH = 1,
    CG_LOGIN_JOB_LIST = 2,
    CG_LOGIN_JOB_UNLOCK = 3,
    CG_LOGIN_JOB_SELECT = 4,
    CG_LOGIN_JOB_SAVE = 5,
    CG_LOGIN_JOB_DELETE = 6,
    CG_LOGIN_JOB_CREATE = 7,
    CG_LOGIN_JOB_CHECKPOINT = 8,
    CG_LOGIN_JOB_GUILD_DISSOLVE = 9,
    CG_LOGIN_JOB_UNLOCK_SELECTION = 10,
    CG_LOGIN_JOB_SET_TRIAL = 11,
    CG_LOGIN_JOB_RESET_VERUP_KEY = 12,
    CG_LOGIN_JOB_CDKEY_SEARCH = 13,
    CG_LOGIN_JOB_ISAO_SEARCH = 14,
    CG_LOGIN_JOB_CHANGE_ISAO_ID = 15,
    CG_LOGIN_JOB_VERUP = 16,
    CG_LOGIN_JOB_GET_GUILD = 17,
    CG_LOGIN_JOB_CREATE_GUILD = 18,
    CG_LOGIN_JOB_MOVE_CHARACTER = 19,
    CG_LOGIN_JOB_GUILD_REVIEW = 20,
    CG_LOGIN_JOB_REGISTER_INFO,
    CG_LOGIN_JOB_REGISTER
} cg_login_job_kind;

typedef struct {
    cg_login_job_kind kind;
    int slot;
    int32_t serial;
    char cdkey[32];
    char password[128];
    int upgrade_mode;
    int32_t upgrade_time;
    char product_key[64];
    char search_account[43];
    char target_cdkey[33];
    char source_cdkey[33];
    int reverse_registration;
    int forward_moved;
    char client_info[128];
    char ip[72];
    int result;
    int trial;
    int32_t guild_id;
    int guild_server;
    int guild_limit;
    cg_guild *new_guild;
    cg_guild_review guild_review;
    int report_dissolution;
    int save_created_guild;
    int leader_sequence;
    int32_t lock_time;
    int selection_unlock_pending;
    uint32_t failed_queries;
    char message[2048];
    char *account_lookup_text;
    cg_login_selection selection;
    cg_character_bundle *bundle;
} cg_login_job;

typedef struct {
    pthread_mutex_t mutex;
    cg_login_job *jobs;
    unsigned char *states;
    size_t *pending;
    size_t *completed;
    size_t capacity;
    size_t pending_head;
    size_t pending_count;
    size_t completed_head;
    size_t completed_count;
} cg_login_queue;

int cg_login_queue_init(cg_login_queue *queue, size_t capacity);
void cg_login_queue_free(cg_login_queue *queue);
int cg_login_queue_idle(cg_login_queue *queue);
/* Successful SAVE, CHECKPOINT and CREATE submissions transfer bundle ownership to the queue. */
/* A successful CREATE_GUILD submission transfers ownership of new_guild. */
int cg_login_queue_submit(cg_login_queue *queue, const cg_login_job *job);
int cg_login_queue_take(cg_login_queue *queue, cg_login_job *job, size_t *ticket);
int cg_login_queue_return_unstarted(cg_login_queue *queue, size_t ticket);
int cg_login_queue_complete(cg_login_queue *queue, size_t ticket, const cg_login_job *job);
int cg_login_queue_collect(cg_login_queue *queue, cg_login_job *job);
enum {
    CG_LOGIN_QUEUE_COLLECTED = 1,
    CG_LOGIN_QUEUE_RETRIED = 2
};
/* A retried job stays queue-owned. discard_selection runs under the queue mutex. */
int cg_login_queue_collect_or_retry(cg_login_queue *queue, cg_login_job *job,
                                    int (*discard_selection)(void *, const cg_login_job *), void *context);
void cg_login_job_clear(cg_login_job *job);

#endif
