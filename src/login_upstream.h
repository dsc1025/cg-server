#ifndef CG_LOGIN_UPSTREAM_H
#define CG_LOGIN_UPSTREAM_H

#include <stdint.h>

typedef struct cg_login_upstream cg_login_upstream;

int cg_login_upstream_start(const char *host, uint16_t port, cg_login_upstream **out);
void cg_login_upstream_stop(cg_login_upstream *upstream);
void cg_login_upstream_connected(cg_login_upstream *upstream, int connected);
/* Transfers ownership of a connected socket; -1 means no socket is ready. */
int cg_login_upstream_collect(cg_login_upstream *upstream, char ip[16]);

#endif
