#include "login_queue.h"

#include <stdlib.h>
#include <string.h>

void cg_login_job_clear(cg_login_job *job)
{
    if (job == NULL) return;
    cg_character_bundle_free(job->bundle);
    free(job->new_guild);
    free(job->account_lookup_text);
    memset(job, 0, sizeof(*job));
}

int cg_login_queue_init(cg_login_queue *queue, size_t capacity)
{
    cg_login_job *jobs;
    unsigned char *states;
    size_t *pending;
    size_t *completed;

    if (queue == NULL || capacity == 0 || capacity > SIZE_MAX / sizeof(*jobs) ||
        capacity > SIZE_MAX / sizeof(*pending)) return 0;
    jobs = calloc(capacity, sizeof(*jobs));
    states = calloc(capacity, sizeof(*states));
    pending = malloc(capacity * sizeof(*pending));
    completed = malloc(capacity * sizeof(*completed));
    if (jobs == NULL || states == NULL || pending == NULL || completed == NULL) goto failed;
    memset(queue, 0, sizeof(*queue));
    if (pthread_mutex_init(&queue->mutex, NULL) != 0) goto failed;
    queue->jobs = jobs;
    queue->states = states;
    queue->pending = pending;
    queue->completed = completed;
    queue->capacity = capacity;
    return 1;

failed:
    free(jobs);
    free(states);
    free(pending);
    free(completed);
    return 0;
}

void cg_login_queue_free(cg_login_queue *queue)
{
    size_t i;

    if (queue == NULL || queue->jobs == NULL) return;
    pthread_mutex_destroy(&queue->mutex);
    for (i = 0; i < queue->capacity; ++i) cg_login_job_clear(queue->jobs + i);
    free(queue->jobs);
    free(queue->states);
    free(queue->pending);
    free(queue->completed);
    memset(queue, 0, sizeof(*queue));
}

int cg_login_queue_idle(cg_login_queue *queue)
{
    int idle = 1;

    if (queue == NULL || queue->jobs == NULL || pthread_mutex_lock(&queue->mutex) != 0) return 0;
    for (size_t i = 0; i < queue->capacity; ++i) {
        if (queue->states[i] != 0) {
            idle = 0;
            break;
        }
    }
    pthread_mutex_unlock(&queue->mutex);
    return idle;
}

static void preserve_created_guild(cg_login_job *save, const cg_login_job *creation)
{
    if ((save->kind != CG_LOGIN_JOB_SAVE && save->kind != CG_LOGIN_JOB_CHECKPOINT) ||
        creation->kind != CG_LOGIN_JOB_CREATE_GUILD || !creation->result ||
        save->selection.registration != creation->selection.registration ||
        strncmp(save->cdkey, creation->cdkey, sizeof(save->cdkey)) != 0) return;
    save->save_created_guild = 1;
    save->guild_id = creation->guild_id;
    save->leader_sequence = creation->new_guild->members[0].sequence;
}

int cg_login_queue_submit(cg_login_queue *queue, const cg_login_job *job)
{
    size_t i;

    if (queue == NULL || queue->jobs == NULL || job == NULL ||
        ((job->kind == CG_LOGIN_JOB_CREATE_GUILD) != (job->new_guild != NULL)) ||
        ((job->kind == CG_LOGIN_JOB_SAVE || job->kind == CG_LOGIN_JOB_CHECKPOINT ||
          job->kind == CG_LOGIN_JOB_CREATE) ?
            job->bundle == NULL : job->bundle != NULL)) return 0;
    if (pthread_mutex_lock(&queue->mutex) != 0) return 0;
    for (i = 0; i < queue->capacity; ++i) {
        if (queue->states[i] == 0) break;
    }
    if (i == queue->capacity) {
        pthread_mutex_unlock(&queue->mutex);
        return 0;
    }
    queue->jobs[i] = *job;
    if (job->kind == CG_LOGIN_JOB_SAVE || job->kind == CG_LOGIN_JOB_CHECKPOINT) {
        for (size_t j = 0; j < queue->capacity; ++j)
            if (queue->states[j] == 3) preserve_created_guild(queue->jobs + i, queue->jobs + j);
    }
    queue->states[i] = 1;
    if (job->kind == CG_LOGIN_JOB_UNLOCK_SELECTION) {
        queue->pending_head = (queue->pending_head + queue->capacity - 1) % queue->capacity;
        queue->pending[queue->pending_head] = i;
    } else {
        queue->pending[(queue->pending_head + queue->pending_count) % queue->capacity] = i;
    }
    ++queue->pending_count;
    pthread_mutex_unlock(&queue->mutex);
    return 1;
}

static int is_character_save(cg_login_job_kind kind)
{
    return kind == CG_LOGIN_JOB_SAVE || kind == CG_LOGIN_JOB_CHECKPOINT;
}

static int is_character_write(cg_login_job_kind kind)
{
    return is_character_save(kind) || kind == CG_LOGIN_JOB_DELETE || kind == CG_LOGIN_JOB_CREATE_GUILD;
}

static int is_version_write(cg_login_job_kind kind)
{
    return kind == CG_LOGIN_JOB_SET_TRIAL || kind == CG_LOGIN_JOB_VERUP || kind == CG_LOGIN_JOB_RESET_VERUP_KEY;
}

static int character_job_waits(const cg_login_queue *queue, const cg_login_job *pending)
{
    if (pending->kind == CG_LOGIN_JOB_CREATE_GUILD) {
        for (size_t i = 0; i < queue->capacity; ++i) {
            if (queue->states[i] == 2 && queue->jobs[i].kind == CG_LOGIN_JOB_CREATE_GUILD &&
                queue->jobs[i].guild_server == pending->guild_server) return 1;
        }
    }
    if (pending->kind == CG_LOGIN_JOB_CHANGE_ISAO_ID) {
        for (size_t i = 0; i < queue->capacity; ++i) {
            if (queue->states[i] == 2 && queue->jobs[i].kind == CG_LOGIN_JOB_CHANGE_ISAO_ID) return 1;
        }
        return 0;
    }
    if (is_version_write(pending->kind)) {
        for (size_t i = 0; i < queue->capacity; ++i) {
            if (queue->states[i] == 2 && is_version_write(queue->jobs[i].kind)) return 1;
        }
        return 0;
    }
    if (!is_character_write(pending->kind) && pending->kind != CG_LOGIN_JOB_SELECT) return 0;
    for (size_t i = 0; i < queue->capacity; ++i) {
        const cg_login_job *running = queue->jobs + i;

        if (strncmp(running->cdkey, pending->cdkey, sizeof(pending->cdkey)) != 0) continue;
        if (pending->kind == CG_LOGIN_JOB_SELECT &&
            ((running->kind == CG_LOGIN_JOB_SELECT &&
              (queue->states[i] == 2 || (queue->states[i] == 3 &&
               (running->result > 0 || running->selection_unlock_pending)))) ||
             (is_character_save(running->kind) && (queue->states[i] == 2 ||
              (queue->states[i] == 3 && (running->kind == CG_LOGIN_JOB_SAVE || running->result == 0)))) ||
             (running->kind == CG_LOGIN_JOB_UNLOCK_SELECTION &&
              (queue->states[i] == 2 || (queue->states[i] == 3 && running->result == 0))))) return 1;
        if ((queue->states[i] == 2 || (queue->states[i] == 3 &&
             is_character_save(running->kind) && running->result == 0)) &&
            is_character_write(running->kind) &&
            running->selection.registration == pending->selection.registration) return 1;
    }
    return 0;
}

int cg_login_queue_take(cg_login_queue *queue, cg_login_job *job, size_t *ticket)
{
    size_t index = 0;
    size_t position;

    if (queue == NULL || queue->jobs == NULL || job == NULL || ticket == NULL) return 0;
    if (pthread_mutex_lock(&queue->mutex) != 0) return 0;
    for (position = 0; position < queue->pending_count; ++position) {
        index = queue->pending[(queue->pending_head + position) % queue->capacity];
        const cg_login_job *candidate = queue->jobs + index;
        if (character_job_waits(queue, candidate)) continue;
        if (is_character_save(candidate->kind)) {
            size_t earlier;
            for (earlier = 0; earlier < position; ++earlier) {
                const cg_login_job *prior = queue->jobs + queue->pending[(queue->pending_head + earlier) % queue->capacity];
                if (prior->kind == CG_LOGIN_JOB_CREATE_GUILD &&
                    prior->selection.registration == candidate->selection.registration &&
                    strcmp(prior->cdkey, candidate->cdkey) == 0) break;
            }
            if (earlier < position) continue;
        }
        break;
    }
    if (position == queue->pending_count) {
        pthread_mutex_unlock(&queue->mutex);
        return 0;
    }
    for (; position > 0; --position) {
        queue->pending[(queue->pending_head + position) % queue->capacity] =
            queue->pending[(queue->pending_head + position - 1) % queue->capacity];
    }
    queue->pending_head = (queue->pending_head + 1) % queue->capacity;
    --queue->pending_count;
    queue->states[index] = 2;
    *job = queue->jobs[index];
    *ticket = index;
    pthread_mutex_unlock(&queue->mutex);
    return 1;
}

int cg_login_queue_return_unstarted(cg_login_queue *queue, size_t ticket)
{
    if (pthread_mutex_lock(&queue->mutex) != 0) return 0;
    if (ticket >= queue->capacity || queue->states[ticket] != 2) {
        pthread_mutex_unlock(&queue->mutex);
        return 0;
    }
    queue->pending_head = (queue->pending_head + queue->capacity - 1) % queue->capacity;
    queue->pending[queue->pending_head] = ticket;
    ++queue->pending_count;
    queue->states[ticket] = 1;
    pthread_mutex_unlock(&queue->mutex);
    return 1;
}

int cg_login_queue_complete(cg_login_queue *queue, size_t ticket, const cg_login_job *job)
{
    if (queue == NULL || queue->jobs == NULL || job == NULL || ticket >= queue->capacity) return 0;
    if (pthread_mutex_lock(&queue->mutex) != 0) return 0;
    if (queue->states[ticket] != 2 || queue->jobs[ticket].serial != job->serial ||
        queue->jobs[ticket].slot != job->slot || queue->jobs[ticket].kind != job->kind) {
        pthread_mutex_unlock(&queue->mutex);
        return 0;
    }
    queue->jobs[ticket] = *job;
    if (job->kind == CG_LOGIN_JOB_CREATE_GUILD && job->result) {
        for (size_t i = 0; i < queue->capacity; ++i)
            if (queue->states[i] == 1) preserve_created_guild(queue->jobs + i, job);
    }
    queue->states[ticket] = 3;
    queue->completed[(queue->completed_head + queue->completed_count) % queue->capacity] = ticket;
    ++queue->completed_count;
    pthread_mutex_unlock(&queue->mutex);
    return 1;
}

static int collect_job(cg_login_queue *queue, cg_login_job *job, int retry_failed,
                       int (*discard_selection)(void *, const cg_login_job *), void *context)
{
    size_t index;
    cg_login_job *completed;
    cg_character_bundle *discarded = NULL;
    int unlock_selection;
    int report_selection_failure;

    if (queue == NULL || queue->jobs == NULL || job == NULL) return 0;
    if (pthread_mutex_lock(&queue->mutex) != 0) return 0;
    if (queue->completed_count == 0) {
        pthread_mutex_unlock(&queue->mutex);
        return 0;
    }
    index = queue->completed[queue->completed_head];
    queue->completed_head = (queue->completed_head + 1) % queue->capacity;
    --queue->completed_count;
    completed = queue->jobs + index;
    unlock_selection = discard_selection != NULL && completed->kind == CG_LOGIN_JOB_SELECT &&
        completed->result > 0 && discard_selection(context, completed);
    report_selection_failure = retry_failed && completed->kind == CG_LOGIN_JOB_SELECT &&
        completed->selection_unlock_pending;
    if (report_selection_failure) *job = *completed;
    if (unlock_selection || report_selection_failure) {
        if (!report_selection_failure) discarded = completed->bundle;
        completed->selection_unlock_pending = 0;
        completed->bundle = NULL;
        completed->kind = CG_LOGIN_JOB_UNLOCK_SELECTION;
        completed->slot = -1;
    }
    if (unlock_selection || report_selection_failure || (retry_failed && completed->result == 0 &&
        (is_character_save(completed->kind) || completed->kind == CG_LOGIN_JOB_UNLOCK_SELECTION))) {
        size_t position = queue->pending_count;

        queue->states[index] = 1;

        if (is_character_save(completed->kind) || completed->kind == CG_LOGIN_JOB_UNLOCK_SELECTION) {
            for (size_t i = 0; i < queue->pending_count; ++i) {
                const cg_login_job *next = queue->jobs + queue->pending[(queue->pending_head + i) % queue->capacity];

                if ((next->kind == CG_LOGIN_JOB_SELECT ||
                     (is_character_save(completed->kind) && is_character_write(next->kind) &&
                      next->selection.registration == completed->selection.registration)) &&
                    strncmp(next->cdkey, completed->cdkey, sizeof(completed->cdkey)) == 0) {
                    position = i;
                    break;
                }
            }
        }
        for (size_t i = queue->pending_count; i > position; --i) {
            queue->pending[(queue->pending_head + i) % queue->capacity] =
                queue->pending[(queue->pending_head + i - 1) % queue->capacity];
        }
        queue->pending[(queue->pending_head + position) % queue->capacity] = index;
        ++queue->pending_count;
        pthread_mutex_unlock(&queue->mutex);
        cg_character_bundle_free(discarded);
        return report_selection_failure ? CG_LOGIN_QUEUE_COLLECTED : CG_LOGIN_QUEUE_RETRIED;
    }
    *job = queue->jobs[index];
    memset(queue->jobs + index, 0, sizeof(*queue->jobs));
    queue->states[index] = 0;
    pthread_mutex_unlock(&queue->mutex);
    return CG_LOGIN_QUEUE_COLLECTED;
}

int cg_login_queue_collect(cg_login_queue *queue, cg_login_job *job)
{
    return collect_job(queue, job, 0, NULL, NULL);
}

int cg_login_queue_collect_or_retry(cg_login_queue *queue, cg_login_job *job,
                                    int (*discard_selection)(void *, const cg_login_job *), void *context)
{
    return collect_job(queue, job, 1, discard_selection, context);
}
