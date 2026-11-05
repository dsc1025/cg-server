#ifndef CG_LOGIN_WORKERS_H
#define CG_LOGIN_WORKERS_H

#include "login_worker.h"

typedef struct cg_login_workers cg_login_workers;

/* On failure, a non-NULL output retains threads that must be joined before releasing resources. */
int cg_login_workers_start(cg_login_worker *workers, size_t count,
                            cg_login_queue *queue, unsigned idle_milliseconds,
                            cg_login_workers **out);
/* Compatibility wrapper; use join when the caller needs completion/failure status. */
void cg_login_workers_stop(cg_login_workers *workers);
/* Returns 1 after all threads join and clears the handle; failure retains it for retry. */
int cg_login_workers_join(cg_login_workers **workers);

#endif
