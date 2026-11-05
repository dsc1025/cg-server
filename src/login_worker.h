#ifndef CG_LOGIN_WORKER_H
#define CG_LOGIN_WORKER_H

#include "character_sqlite.h"
#include "login_queue.h"

typedef struct {
    cg_database *database;
    int ip_limit;
    cg_character_list_lookup lookup;
    const char *server_name;
    cg_character_delete_hooks deletion;
} cg_login_worker;

int cg_login_worker_step(cg_login_worker *worker, cg_login_queue *queue);

#endif
