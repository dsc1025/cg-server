#define _POSIX_C_SOURCE 200809L

#include "login_upstream.h"
#include "network_socket.h"

#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

struct cg_login_upstream {
    pthread_mutex_t mutex;
    pthread_cond_t condition;
    pthread_t thread;
    char *host;
    uint16_t port;
    int stopping;
    int connected;
    int pending_socket;
    char pending_ip[16];
};

static void *upstream_main(void *argument)
{
    cg_login_upstream *upstream = argument;

    pthread_mutex_lock(&upstream->mutex);
    while (!upstream->stopping) {
        struct timespec deadline;
        int result = 0;

        if (!upstream->connected && upstream->pending_socket < 0) {
            char ip[16] = {0};
            int socket_fd;

            pthread_mutex_unlock(&upstream->mutex);
            socket_fd = cg_network_connect(upstream->host, upstream->port, ip);
            pthread_mutex_lock(&upstream->mutex);
            if (socket_fd >= 0) {
                if (upstream->stopping || upstream->connected) close(socket_fd);
                else {
                    upstream->pending_socket = socket_fd;
                    memcpy(upstream->pending_ip, ip, sizeof(ip));
                }
            }
        }
        if (upstream->stopping) break;
        if (clock_gettime(CLOCK_MONOTONIC, &deadline) != 0) break;
        deadline.tv_sec += 120;
        while (!upstream->stopping && result == 0) {
            result = pthread_cond_timedwait(&upstream->condition, &upstream->mutex, &deadline);
        }
        if (result != 0 && result != ETIMEDOUT) break;
    }
    pthread_mutex_unlock(&upstream->mutex);
    return NULL;
}

void cg_login_upstream_stop(cg_login_upstream *upstream)
{
    if (upstream == NULL) return;
    pthread_mutex_lock(&upstream->mutex);
    upstream->stopping = 1;
    pthread_cond_signal(&upstream->condition);
    pthread_mutex_unlock(&upstream->mutex);
    pthread_join(upstream->thread, NULL);
    if (upstream->pending_socket >= 0) close(upstream->pending_socket);
    pthread_cond_destroy(&upstream->condition);
    pthread_mutex_destroy(&upstream->mutex);
    free(upstream->host);
    free(upstream);
}

int cg_login_upstream_start(const char *host, uint16_t port, cg_login_upstream **out)
{
    cg_login_upstream *upstream;
    pthread_condattr_t attributes;
    int result;

    if (host == NULL || out == NULL) return 0;
    upstream = calloc(1, sizeof(*upstream));
    if (upstream == NULL) return 0;
    upstream->host = strdup(host);
    upstream->port = port;
    upstream->pending_socket = -1;
    if (upstream->host == NULL) goto failed;
    if (pthread_mutex_init(&upstream->mutex, NULL) != 0) goto failed;
    if (pthread_condattr_init(&attributes) != 0) goto failed_mutex;
    result = pthread_condattr_setclock(&attributes, CLOCK_MONOTONIC);
    if (result == 0) result = pthread_cond_init(&upstream->condition, &attributes);
    pthread_condattr_destroy(&attributes);
    if (result != 0) goto failed_mutex;
    if (pthread_create(&upstream->thread, NULL, upstream_main, upstream) != 0) {
        pthread_cond_destroy(&upstream->condition);
        goto failed_mutex;
    }
    *out = upstream;
    return 1;

failed_mutex:
    pthread_mutex_destroy(&upstream->mutex);
failed:
    free(upstream->host);
    free(upstream);
    return 0;
}

void cg_login_upstream_connected(cg_login_upstream *upstream, int connected)
{
    if (upstream == NULL) return;
    pthread_mutex_lock(&upstream->mutex);
    upstream->connected = connected != 0;
    pthread_mutex_unlock(&upstream->mutex);
}

int cg_login_upstream_collect(cg_login_upstream *upstream, char ip[16])
{
    int socket_fd;

    if (upstream == NULL || ip == NULL) return -1;
    pthread_mutex_lock(&upstream->mutex);
    socket_fd = upstream->pending_socket;
    if (socket_fd >= 0) {
        memcpy(ip, upstream->pending_ip, 16);
        upstream->pending_socket = -1;
        upstream->connected = 1;
    }
    pthread_mutex_unlock(&upstream->mutex);
    return socket_fd;
}
