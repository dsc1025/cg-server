#ifndef CG_NETWORK_SOCKET_H
#define CG_NETWORK_SOCKET_H

#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

int cg_network_listen(uint16_t port, int reuse_address);
/* Resolves and connects synchronously, then returns a nonblocking socket. */
int cg_network_connect(const char *host, uint16_t port, char ip[16]);
int cg_network_accept(int listener, int no_delay, char ip[16]);
ssize_t cg_network_receive(int socket_fd, void *data, size_t capacity);
int cg_network_send(int socket_fd, const void *data, size_t length, size_t *sent);

#endif
