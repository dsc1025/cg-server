#define _POSIX_C_SOURCE 200809L

#include "login_workers.h"

#include <errno.h>
#include <stdlib.h>
#include <time.h>

typedef struct {
    struct cg_login_workers *pool;
    cg_login_worker *worker;
    pthread_t thread;
} worker_thread;

struct cg_login_workers {
    pthread_mutex_t mutex;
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
    return NULL;
}

void cg_login_workers_stop(cg_login_workers *workers)
{
    size_t i;

    if (workers == NULL) return;
    pthread_mutex_lock(&workers->mutex);
    workers->stopping = 1;
    pthread_mutex_unlock(&workers->mutex);
    for (i = 0; i < workers->count; ++i) pthread_join(workers->threads[i].thread, NULL);
    pthread_mutex_destroy(&workers->mutex);
    free(workers->threads);
    free(workers);
}

int cg_login_workers_start(cg_login_worker *workers, size_t count,
                            cg_login_queue *queue, unsigned idle_milliseconds,
                            cg_login_workers **out)
{
    cg_login_workers *pool;
    size_t i;

    if (workers == NULL || count == 0 || queue == NULL || out == NULL ||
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
    pool->queue = queue;
    pool->idle_milliseconds = idle_milliseconds;
    for (i = 0; i < count; ++i) {
        pool->threads[i].pool = pool;
        pool->threads[i].worker = workers + i;
        if (pthread_create(&pool->threads[i].thread, NULL, worker_main, pool->threads + i) != 0) {
            cg_login_workers_stop(pool);
            return 0;
        }
        ++pool->count;
    }
    *out = pool;
    return 1;
}
