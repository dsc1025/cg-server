#define _POSIX_C_SOURCE 200809L

#include "login_workers.h"

#include <errno.h>
#include <stdlib.h>
#include <time.h>

typedef struct {
    struct cg_login_workers *pool;
    cg_login_worker *worker;
    pthread_t thread;
    int started;
} worker_thread;

struct cg_login_workers {
    pthread_mutex_t mutex;
    pthread_cond_t ready;
    size_t initialized;
    int initialization_failed;
    int stopping;
    worker_thread *threads;
    size_t count;
    cg_login_queue *queue;
    unsigned idle_milliseconds;
};

static void *worker_main(void *argument)
{
    worker_thread *thread = argument;
    cg_login_workers *pool = thread->pool;
    int initialized = cg_database_thread_init(thread->worker->database);

    pthread_mutex_lock(&pool->mutex);
    if (!initialized) pool->initialization_failed = 1;
    ++pool->initialized;
    pthread_cond_signal(&pool->ready);
    pthread_mutex_unlock(&pool->mutex);
    if (!initialized) return NULL;

    for (;;) {
        int stopping;
        int result;

        pthread_mutex_lock(&pool->mutex);
        stopping = pool->stopping;
        pthread_mutex_unlock(&pool->mutex);
        if (stopping) break;
        result = cg_login_worker_step(thread->worker, pool->queue);
        if (result <= 0) {
            struct timespec delay;

            delay.tv_sec = pool->idle_milliseconds / 1000;
            delay.tv_nsec = (long)(pool->idle_milliseconds % 1000) * 1000000L;
            while (nanosleep(&delay, &delay) < 0 && errno == EINTR) {
            }
        }
    }
    cg_database_thread_end(thread->worker->database);
    return NULL;
}

int cg_login_workers_join(cg_login_workers **handle)
{
    cg_login_workers *workers;
    size_t i;
    int joined = 1;

    if (handle == NULL) return 0;
    workers = *handle;
    if (workers == NULL) return 1;
    if (pthread_mutex_lock(&workers->mutex) != 0) return 0;
    workers->stopping = 1;
    pthread_mutex_unlock(&workers->mutex);
    for (i = 0; i < workers->count; ++i) {
        if (!workers->threads[i].started) continue;
        if (pthread_join(workers->threads[i].thread, NULL) != 0) joined = 0;
        else workers->threads[i].started = 0;
    }
    if (!joined) return 0;
    pthread_cond_destroy(&workers->ready);
    pthread_mutex_destroy(&workers->mutex);
    free(workers->threads);
    free(workers);
    *handle = NULL;
    return 1;
}

void cg_login_workers_stop(cg_login_workers *workers)
{
    cg_login_workers_join(&workers);
}

int cg_login_workers_start(cg_login_worker *workers, size_t count,
                            cg_login_queue *queue, unsigned idle_milliseconds,
                            cg_login_workers **out)
{
    cg_login_workers *pool;
    size_t i;

    if (out == NULL) return 0;
    *out = NULL;
    if (workers == NULL || count == 0 || queue == NULL ||
        count > SIZE_MAX / sizeof(worker_thread)) return 0;
    for (i = 0; i < count; ++i) {
        size_t j;

        if (workers[i].database == NULL) return 0;
        for (j = 0; j < i; ++j) {
            if (workers[i].database == workers[j].database) return 0;
        }
    }
    pool = calloc(1, sizeof(*pool));
    if (pool == NULL) return 0;
    pool->threads = calloc(count, sizeof(*pool->threads));
    if (pool->threads == NULL || pthread_mutex_init(&pool->mutex, NULL) != 0) {
        free(pool->threads);
        free(pool);
        return 0;
    }
    if (pthread_cond_init(&pool->ready, NULL) != 0) {
        pthread_mutex_destroy(&pool->mutex);
        free(pool->threads);
        free(pool);
        return 0;
    }
    pool->queue = queue;
    pool->idle_milliseconds = idle_milliseconds;
    for (i = 0; i < count; ++i) {
        pool->threads[i].pool = pool;
        pool->threads[i].worker = workers + i;
        if (pthread_create(&pool->threads[i].thread, NULL, worker_main, pool->threads + i) != 0) {
            *out = pool;
            cg_login_workers_join(out);
            return 0;
        }
        pool->threads[i].started = 1;
        ++pool->count;
    }
    pthread_mutex_lock(&pool->mutex);
    while (pool->initialized != count) {
        if (pthread_cond_wait(&pool->ready, &pool->mutex) != 0) {
            pool->initialization_failed = 1;
            break;
        }
    }
    if (pool->initialization_failed) {
        pthread_mutex_unlock(&pool->mutex);
        *out = pool;
        cg_login_workers_join(out);
        return 0;
    }
    pthread_mutex_unlock(&pool->mutex);
    *out = pool;
    return 1;
}
