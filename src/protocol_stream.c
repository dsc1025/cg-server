#include "protocol_stream.h"

#include <stdlib.h>
#include <string.h>

int cg_protocol_stream_init(cg_protocol_stream *stream, size_t capacity)
{
    unsigned char *data;

    if (stream == NULL || capacity == 0) return 0;
    data = malloc(capacity);
    if (data == NULL) return 0;
    stream->data = data;
    stream->capacity = capacity;
    stream->used = 0;
    stream->scanned_size = 0;
    return 1;
}

void cg_protocol_stream_free(cg_protocol_stream *stream)
{
    if (stream == NULL) return;
    free(stream->data);
    memset(stream, 0, sizeof(*stream));
}

int cg_protocol_stream_append(cg_protocol_stream *stream, const void *data, size_t length)
{
    if (stream == NULL || stream->data == NULL ||
        (data == NULL && length != 0) || stream->used > stream->capacity ||
        length > stream->capacity - stream->used) return 0;
    if (length != 0) memcpy(stream->data + stream->used, data, length);
    stream->used += length;
    return 1;
}

int cg_protocol_stream_next(cg_protocol_stream *stream, char *output,
                            size_t capacity, size_t *length)
{
    size_t limit;
    size_t i;

    if (stream == NULL || stream->data == NULL || output == NULL || length == NULL ||
        stream->used > stream->capacity) return -1;
    if (stream->used == 0 || stream->used == stream->scanned_size) return 0;
    limit = stream->used < 65535 ? stream->used : 65535;
    for (i = 0; i < limit; ++i) {
        if (stream->data[i] == '\n') {
            size_t consumed = i + 1;

            if (capacity <= consumed) return -1;
            memcpy(output, stream->data, consumed);
            output[consumed] = '\0';
            memmove(stream->data, stream->data + consumed, stream->used - consumed);
            stream->used -= consumed;
            stream->scanned_size = 0;
            *length = consumed;
            return 1;
        }
    }
    stream->scanned_size = stream->used;
    return 0;
}
