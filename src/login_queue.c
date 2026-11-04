#include "login_queue.h"

#include <stdlib.h>
#include <string.h>

void cg_login_job_clear(cg_login_job *job)
{
    if (job == NULL) return;
    cg_character_bundle_free(job->bundle);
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

int cg_login_queue_submit(cg_login_queue *queue, const cg_login_job *job)
{
    size_t i;

    if (queue == NULL || queue->jobs == NULL || job == NULL ||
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
    queue->states[i] = 1;
    queue->pending[(queue->pending_head + queue->pending_count) % queue->capacity] = i;
    ++queue->pending_count;
    pthread_mutex_unlock(&queue->mutex);
    return 1;
}

int cg_login_queue_take(cg_login_queue *queue, cg_login_job *job, size_t *ticket)
{
    size_t index;

    if (queue == NULL || queue->jobs == NULL || job == NULL || ticket == NULL) return 0;
    if (pthread_mutex_lock(&queue->mutex) != 0) return 0;
    if (queue->pending_count == 0) {
        pthread_mutex_unlock(&queue->mutex);
        return 0;
    }
    index = queue->pending[queue->pending_head];
    queue->pending_head = (queue->pending_head + 1) % queue->capacity;
    --queue->pending_count;
    queue->states[index] = 2;
    *job = queue->jobs[index];
    *ticket = index;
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
    queue->states[ticket] = 3;
    queue->completed[(queue->completed_head + queue->completed_count) % queue->capacity] = ticket;
    ++queue->completed_count;
    pthread_mutex_unlock(&queue->mutex);
    return 1;
}

int cg_login_queue_collect(cg_login_queue *queue, cg_login_job *job)
{
    size_t index;

    if (queue == NULL || queue->jobs == NULL || job == NULL) return 0;
    if (pthread_mutex_lock(&queue->mutex) != 0) return 0;
    if (queue->completed_count == 0) {
        pthread_mutex_unlock(&queue->mutex);
        return 0;
    }
    index = queue->completed[queue->completed_head];
    queue->completed_head = (queue->completed_head + 1) % queue->capacity;
    --queue->completed_count;
    *job = queue->jobs[index];
    memset(queue->jobs + index, 0, sizeof(*queue->jobs));
    queue->states[index] = 0;
    pthread_mutex_unlock(&queue->mutex);
    return 1;
}
