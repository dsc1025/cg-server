#ifndef CG_LOGIN_WORKERS_H
#define CG_LOGIN_WORKERS_H

#include "login_worker.h"

typedef struct cg_login_workers cg_login_workers;

int cg_login_workers_start(cg_login_worker *workers, size_t count,
                            cg_login_queue *queue, unsigned idle_milliseconds,
                            cg_login_workers **out);
void cg_login_workers_stop(cg_login_workers *workers);

#endif
