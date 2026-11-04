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

#endif
