#ifndef CG_PROTOCOL_STREAM_H
#define CG_PROTOCOL_STREAM_H

#include <stddef.h>

typedef struct {
    unsigned char *data;
    size_t capacity;
    size_t used;
    size_t scanned_size;
} cg_protocol_stream;

int cg_protocol_stream_init(cg_protocol_stream *stream, size_t capacity);
void cg_protocol_stream_free(cg_protocol_stream *stream);
int cg_protocol_stream_append(cg_protocol_stream *stream, const void *data, size_t length);
int cg_protocol_stream_next(cg_protocol_stream *stream, char *output,
                            size_t capacity, size_t *length);

enum { CG_WIRE_REGISTRATION = 3 };

typedef struct {
    unsigned char receive_key[16];
    unsigned char send_key[16];
    char account[52];
    char password[52];
    size_t preauth_bytes;
    int active;
    int auth_reply_queued;
} cg_protocol_client_wire;

int cg_protocol_client_wire_next(cg_protocol_client_wire *client, cg_protocol_stream *input,
                                    char *packet, size_t capacity, size_t *length);
int cg_protocol_client_wire_queue(cg_protocol_client_wire *client, cg_protocol_stream *wire,
                                     const unsigned char *data, size_t length);

#endif
