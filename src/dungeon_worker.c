#include "dungeon_worker.h"

#include <stdlib.h>
#include <time.h>

static int valid_worker_job(const cg_dungeon_generation_job *job)
{
    if (job == NULL) return 0;
    return !(job->data == NULL || job->data->maps == NULL || job->data->dungeon_configs == NULL ||
        job->data->encounters == NULL || !job->data->encounters->fixed_capacity ||
        job->data->encounters->mutex == NULL ||
        (job->data->dungeon_configs->count != 0 && job->data->dungeon_configs->entries == NULL) ||
        job->workspace == NULL || job->slots == NULL || job->entries == NULL ||
        job->boxes == NULL || job->counter == NULL || job->base_name == NULL || job->hooks == NULL ||
        job->workspace->context.random == NULL || job->workspace->context.shuffle_random == NULL ||
        job->workspace->rooms == NULL || job->workspace->links == NULL ||
        job->workspace->visited == NULL || job->hooks->position == NULL || job->hooks->ready == NULL);
}

int cg_dungeon_worker_wait(const int *queue, size_t count, size_t cursor,
                              const int current_config_ids[2], unsigned worker,
                              pthread_mutex_t *queue_mutex, pthread_cond_t *queue_changed,
                              const int *stopping)
{
    size_t index;
    int result;

    if (queue == NULL || current_config_ids == NULL || worker > 1 || queue_mutex == NULL ||
        queue_changed == NULL || stopping == NULL || (count != 0 && cursor >= count)) return -1;
    if (pthread_mutex_lock(queue_mutex) != 0) return -1;
    if (current_config_ids[worker] != -1) {
        pthread_mutex_unlock(queue_mutex);
        return -1;
    }
    while (!*stopping && !cg_dungeon_queue_select(queue, count, cursor,
                                                    current_config_ids[worker ^ 1u], &index)) {
        if (pthread_cond_wait(queue_changed, queue_mutex) != 0) {
            pthread_mutex_unlock(queue_mutex);
            return -1;
        }
    }
    result = *stopping ? 0 : 1;
    pthread_mutex_unlock(queue_mutex);
    return result;
}

int cg_dungeon_worker_step(cg_dungeon_generation_job *job, int *queue, size_t count,
                              size_t *cursor, int current_config_ids[2], unsigned worker,
                              pthread_mutex_t *queue_mutex, pthread_cond_t *queue_changed,
                              const int *stopping)
{
    size_t index;
    int config_id;
    int claimed;
    int completed;

    if (job == NULL) return -1;
    job->result = CG_MAP_INVALID_ARGUMENT;
    job->generated = 0;
    job->registered = 0;
    job->box_registered = 0;
    if (queue == NULL || cursor == NULL || current_config_ids == NULL ||
        worker > 1 || queue_mutex == NULL || stopping == NULL) return -1;
    if (!valid_worker_job(job)) return -1;
    if (pthread_mutex_lock(queue_mutex) != 0) return -1;
    if (*stopping) {
        job->result = CG_MAP_OK;
        pthread_mutex_unlock(queue_mutex);
        return 0;
    }
    claimed = cg_dungeon_queue_claim(queue, count, *cursor, current_config_ids + worker,
                                       current_config_ids[worker ^ 1u], &index);
    if (claimed != 1) {
        if (claimed == 0) job->result = CG_MAP_OK;
        pthread_mutex_unlock(queue_mutex);
        return claimed;
    }
    config_id = current_config_ids[worker];
    pthread_mutex_unlock(queue_mutex);

    cg_map_data_generate_config(job, config_id);

    if (pthread_mutex_lock(queue_mutex) != 0) return -1;
    completed = cg_dungeon_queue_complete(queue, count, index, current_config_ids + worker, cursor);
    if (queue_changed != NULL) pthread_cond_broadcast(queue_changed);
    pthread_mutex_unlock(queue_mutex);
    return completed ? 1 : -1;
}

typedef struct {
    struct cg_dungeon_workers *pool;
    cg_dungeon_generation_job *job;
    pthread_t thread;
    unsigned index;
    int started;
} dungeon_worker_thread;

struct cg_dungeon_workers {
    dungeon_worker_thread threads[2];
    int *queue;
    size_t count;
    size_t *cursors;
    int *current_config_ids;
    pthread_mutex_t *mutex;
    pthread_cond_t *changed;
    int stopping;
    int claims_disabled;
    int failed;
};

static void fail_dungeon_workers(cg_dungeon_workers *pool)
{
    if (pthread_mutex_lock(pool->mutex) != 0) return;
    pool->failed = 1;
    pool->stopping = 1;
    pool->claims_disabled = 1;
    pthread_cond_broadcast(pool->changed);
    pthread_mutex_unlock(pool->mutex);
}

static void *dungeon_worker_main(void *argument)
{
    dungeon_worker_thread *thread = argument;
    cg_dungeon_workers *pool = thread->pool;

    for (;;) {
        int result = cg_dungeon_worker_wait(pool->queue, pool->count,
                         pool->cursors[thread->index], pool->current_config_ids, thread->index,
                         pool->mutex, pool->changed, &pool->claims_disabled);

        if (result <= 0) {
            if (result < 0) fail_dungeon_workers(pool);
            break;
        }
        thread->job->now = (int32_t)(uint32_t)time(NULL);
        result = cg_dungeon_worker_step(thread->job, pool->queue, pool->count,
                     pool->cursors + thread->index, pool->current_config_ids, thread->index,
                     pool->mutex, pool->changed, &pool->claims_disabled);
        if (result < 0) {
            fail_dungeon_workers(pool);
            break;
        }
    }
    return NULL;
}

int cg_dungeon_workers_lock_idle(cg_dungeon_workers *workers)
{
    if (workers == NULL || pthread_mutex_lock(workers->mutex) != 0) return 0;
    if (workers->current_config_ids[0] == -1 && workers->current_config_ids[1] == -1) return 1;
    pthread_mutex_unlock(workers->mutex);
    return 0;
}

void cg_dungeon_workers_unlock(cg_dungeon_workers *workers)
{
    pthread_mutex_unlock(workers->mutex);
}

int cg_dungeon_workers_disable_generation(cg_dungeon_workers *workers)
{
    if (workers == NULL || pthread_mutex_lock(workers->mutex) != 0) return 0;
    int available = !workers->stopping && !workers->failed;
    if (available) {
        workers->claims_disabled = 1;
        pthread_cond_broadcast(workers->changed);
    }
    pthread_mutex_unlock(workers->mutex);
    return available;
}

int cg_dungeon_workers_enqueue(cg_dungeon_workers *workers, int config_id)
{
    int queued = -1;
    if (workers == NULL || config_id < 0 || pthread_mutex_lock(workers->mutex) != 0) return -1;
    if (!workers->failed && !workers->stopping) {
        queued = cg_dungeon_queue_enqueue(workers->queue, workers->count, config_id);
        if (queued) pthread_cond_broadcast(workers->changed);
    }
    pthread_mutex_unlock(workers->mutex);
    return queued;
}

int cg_dungeon_workers_status(const cg_dungeon_workers *workers)
{
    int result;

    if (workers == NULL || pthread_mutex_lock(workers->mutex) != 0) return -1;
    result = workers->failed ? -1 : workers->stopping ? 0 : 1;
    pthread_mutex_unlock(workers->mutex);
    return result;
}

int cg_dungeon_workers_stop(cg_dungeon_workers **workers)
{
    cg_dungeon_workers *pool;
    unsigned i;
    int joined = 1;

    if (workers == NULL) return 0;
    pool = *workers;
    if (pool == NULL) return 1;
    if (pthread_mutex_lock(pool->mutex) != 0) return 0;
    pool->stopping = 1;
    pool->claims_disabled = 1;
    pthread_cond_broadcast(pool->changed);
    pthread_mutex_unlock(pool->mutex);
    for (i = 0; i < 2; ++i) {
        if (!pool->threads[i].started) continue;
        if (pthread_join(pool->threads[i].thread, NULL) != 0) {
            joined = 0;
        } else {
            pool->threads[i].started = 0;
        }
    }
    if (!joined) return 0;
    free(pool);
    *workers = NULL;
    return 1;
}

int cg_dungeon_workers_start(cg_dungeon_generation_job jobs[2], int *queue, size_t count,
                               size_t cursors[2], int current_config_ids[2],
                               pthread_mutex_t *queue_mutex, pthread_cond_t *queue_changed,
                               cg_dungeon_workers **out)
{
    cg_dungeon_workers *pool;
    unsigned i;

    if (out == NULL) return 0;
    *out = NULL;
    if (jobs == NULL || queue == NULL || count == 0 || cursors == NULL ||
        current_config_ids == NULL || queue_mutex == NULL || queue_changed == NULL ||
        !valid_worker_job(jobs) || !valid_worker_job(jobs + 1) ||
        jobs[0].workspace == jobs[1].workspace || jobs[0].hooks == NULL || jobs[1].hooks == NULL ||
        jobs[0].hooks->specials == NULL || jobs[1].hooks->specials == NULL ||
        jobs[0].hooks->specials == jobs[1].hooks->specials ||
        jobs[0].workspace->context.random == jobs[1].workspace->context.random ||
        jobs[0].workspace->context.shuffle_random == jobs[1].workspace->context.shuffle_random ||
        jobs[0].workspace->rooms == jobs[1].workspace->rooms ||
        jobs[0].workspace->links == jobs[1].workspace->links ||
        jobs[0].workspace->visited == jobs[1].workspace->visited) return 0;
    if (pthread_mutex_lock(queue_mutex) != 0) return 0;
    for (i = 0; i < 2; ++i) {
        if (cursors[i] >= count || current_config_ids[i] != -1) {
            pthread_mutex_unlock(queue_mutex);
            return 0;
        }
    }
    pthread_mutex_unlock(queue_mutex);
    pool = calloc(1, sizeof(*pool));
    if (pool == NULL) return 0;
    pool->queue = queue;
    pool->count = count;
    pool->cursors = cursors;
    pool->current_config_ids = current_config_ids;
    pool->mutex = queue_mutex;
    pool->changed = queue_changed;
    *out = pool;
    for (i = 0; i < 2; ++i) {
        pool->threads[i].pool = pool;
        pool->threads[i].job = jobs + i;
        pool->threads[i].index = i;
        if (pthread_create(&pool->threads[i].thread, NULL, dungeon_worker_main, pool->threads + i) != 0) {
            cg_dungeon_workers_stop(out);
            return 0;
        }
        pool->threads[i].started = 1;
    }
    return 1;
}
