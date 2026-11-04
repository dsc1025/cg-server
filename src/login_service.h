#ifndef CG_LOGIN_SERVICE_H
#define CG_LOGIN_SERVICE_H

#include "login_protocol.h"
#include "login_queue.h"

typedef int (*cg_login_emit)(void *context, int slot, const char *data, size_t length);

typedef struct {
    cg_login_emit emit;
    void *context;
    int slot;
} cg_login_upstream_binding;

int cg_login_service_receive(cg_login_session *session, int slot, const char *ip,
                            char *packet, cg_login_queue *queue,
                            cg_login_emit emit, void *context);
int cg_login_service_receive_with_upstream(cg_login_session *session, int slot, const char *ip,
                            char *packet, cg_login_queue *queue, cg_login_emit emit, void *context,
                            const cg_login_upstream_binding *upstream);
int cg_login_service_complete(cg_login_session *session, int slot, const cg_login_job *job,
                                cg_login_emit emit, void *context);

#endif
