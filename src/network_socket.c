#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200112L
#endif

#include "network_socket.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/tcp.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static int nonblocking(int socket_fd)
{
    int flags = fcntl(socket_fd, F_GETFL, 0);

    return flags >= 0 && fcntl(socket_fd, F_SETFL, flags | O_NONBLOCK) == 0;
}

static int close_error(int socket_fd)
{
    int error = errno;

    close(socket_fd);
    errno = error;
    return -1;
}

int cg_network_listen(uint16_t port, int reuse_address)
{
    struct sockaddr_in address;
    int socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    int enabled = 1;

    if (socket_fd < 0) return -1;
    if (reuse_address && setsockopt(socket_fd, SOL_SOCKET, SO_REUSEADDR,
                                    &enabled, sizeof(enabled)) != 0) return close_error(socket_fd);
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(socket_fd, (struct sockaddr *)&address, sizeof(address)) != 0 ||
        listen(socket_fd, 5) != 0 || !nonblocking(socket_fd)) return close_error(socket_fd);
    return socket_fd;
}

int cg_network_connect(const char *host, uint16_t port, char ip[16])
{
    struct sockaddr_in address;
    struct addrinfo hints;
    struct addrinfo *resolved;
    int socket_fd;

    if (host == NULL || ip == NULL) {
        errno = EINVAL;
        return -1;
    }
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    if (inet_pton(AF_INET, host, &address.sin_addr) != 1) {
        memset(&hints, 0, sizeof(hints));
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        if (getaddrinfo(host, NULL, &hints, &resolved) != 0) {
            errno = EHOSTUNREACH;
            return -1;
        }
        if (resolved == NULL || resolved->ai_addr == NULL ||
            resolved->ai_addrlen < sizeof(address)) {
            if (resolved != NULL) freeaddrinfo(resolved);
            errno = EHOSTUNREACH;
            return -1;
        }
        address = *(const struct sockaddr_in *)resolved->ai_addr;
        freeaddrinfo(resolved);
    }
    address.sin_port = htons(port);
    socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd < 0) return -1;
    if (connect(socket_fd, (const struct sockaddr *)&address, sizeof(address)) != 0 ||
        !nonblocking(socket_fd) ||
        inet_ntop(AF_INET, &address.sin_addr, ip, 16) == NULL) return close_error(socket_fd);
    return socket_fd;
}

int cg_network_accept(int listener, int no_delay, char ip[16])
{
    struct sockaddr_in address;
    socklen_t length = sizeof(address);
    int socket_fd;
    int enabled = 1;

    if (ip == NULL) {
        errno = EINVAL;
        return -1;
    }
    do {
        socket_fd = accept(listener, (struct sockaddr *)&address, &length);
    } while (socket_fd < 0 && errno == EINTR);
    if (socket_fd < 0) return errno == EAGAIN || errno == EWOULDBLOCK ? -2 : -1;
    if (!nonblocking(socket_fd) ||
        (no_delay && setsockopt(socket_fd, IPPROTO_TCP, TCP_NODELAY,
                                &enabled, sizeof(enabled)) != 0) ||
        inet_ntop(AF_INET, &address.sin_addr, ip, 16) == NULL) return close_error(socket_fd);
    return socket_fd;
}

ssize_t cg_network_receive(int socket_fd, void *data, size_t capacity)
{
    ssize_t received;

    if (data == NULL || capacity == 0) {
        errno = EINVAL;
        return -1;
    }
    do {
        received = recv(socket_fd, data, capacity, 0);
    } while (received < 0 && errno == EINTR);
    if (received < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) return -2;
    return received;
}

int cg_network_send(int socket_fd, const void *data, size_t length, size_t *sent)
{
    const unsigned char *bytes = data;

    if (sent == NULL || *sent > length || (data == NULL && length != 0)) {
        errno = EINVAL;
        return -1;
    }
    while (*sent < length) {
        ssize_t result = send(socket_fd, bytes + *sent, length - *sent, MSG_NOSIGNAL);

        if (result > 0) *sent += (size_t)result;
        else if (result < 0 && errno == EINTR) continue;
        else if (result == 0 || errno == EAGAIN || errno == EWOULDBLOCK) return 0;
        else return -1;
    }
    return 1;
}
