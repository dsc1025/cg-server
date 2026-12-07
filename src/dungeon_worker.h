#ifndef CG_DUNGEON_WORKER_H
#define CG_DUNGEON_WORKER_H

#include "map_data.h"

#include <pthread.h>

/* Both workers share queue_mutex and current_config_ids, initially {-1, -1}.
   Each owns its cursor/job workspace; map resources require separate synchronization. */
/* Checks stopping under queue_mutex before claiming; an active job finishes normally.
   Returns 1 consumed, 0 idle/stopped, -1 invalid; job holds the generation result. */
int cg_dungeon_worker_step(cg_dungeon_generation_job *job, int *queue, size_t count,
                              size_t *cursor, int current_config_ids[2], unsigned worker,
                              pthread_mutex_t *queue_mutex, pthread_cond_t *queue_changed,
                              const int *stopping);
/* stopping and worker IDs are read under queue_mutex; stop must set the flag
   under that mutex and broadcast queue_changed. Returns 1 ready, 0 stopped, -1 invalid. */
int cg_dungeon_worker_wait(const int *queue, size_t count, size_t cursor,
                              const int current_config_ids[2], unsigned worker,
                              pthread_mutex_t *queue_mutex, pthread_cond_t *queue_changed,
                              const int *stopping);

typedef struct cg_dungeon_workers cg_dungeon_workers;

/* Borrowed jobs, queue, synchronization and resources must outlive stop.
   Jobs need independent workspaces, random state, specials and mutable callback state.
   Start failure may retain a handle if joining failed; retry stop before releasing resources. */
int cg_dungeon_workers_start(cg_dungeon_generation_job jobs[2], int *queue, size_t count,
                               size_t cursors[2], int current_config_ids[2],
                               pthread_mutex_t *queue_mutex, pthread_cond_t *queue_changed,
                               cg_dungeon_workers **out);
/* Hold off new claims while replacing data shared with both idle workers. */
int cg_dungeon_workers_lock_idle(cg_dungeon_workers *workers);
void cg_dungeon_workers_unlock(cg_dungeon_workers *workers);
int cg_dungeon_workers_disable_generation(cg_dungeon_workers *workers);
/* Returns 1 queued, 0 full, -1 unavailable. */
int cg_dungeon_workers_enqueue(cg_dungeon_workers *workers, int config_id);
/* Returns 1 running, 0 stopping, -1 worker failure/invalid. Do not race handle destruction.
   Read individual job results only after stopping and joining both workers. */
int cg_dungeon_workers_status(const cg_dungeon_workers *workers);
/* Call from the owner thread. Returns 1 joined/freed, 0 retained for retry. */
int cg_dungeon_workers_stop(cg_dungeon_workers **workers);
#endif
