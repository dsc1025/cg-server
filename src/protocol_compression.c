#include "protocol_compression.h"

#include <lz4.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct cg_protocol_compression {
    unsigned char dictionary[0x10400];
    int dictionary_length;
};

int cg_protocol_compression_load(const char *path, cg_protocol_compression **out)
{
    cg_protocol_compression *compression;
    FILE *file;

    if (out == NULL) return 0;
    compression = calloc(1, sizeof(*compression));
    if (compression == NULL) return 0;
    file = path == NULL ? NULL : fopen(path, "rb");
    if (file != NULL) {
        compression->dictionary_length = (int)fread(compression->dictionary, 1,
                                                    sizeof(compression->dictionary), file);
        fclose(file);
    }
    *out = compression;
    return 1;
}

void cg_protocol_compression_free(cg_protocol_compression *compression)
{
    free(compression);
}

int cg_protocol_compression_encode(const cg_protocol_compression *compression,
                                    const void *data, size_t length,
                                    unsigned char **output, size_t *output_length)
{
    const unsigned char *input = data;
    LZ4_stream_t *stream = NULL;
    unsigned char *frame = NULL;
    char *buffers = NULL;
    size_t blocks;
    size_t capacity;
    size_t used = 4;
    size_t consumed = 0;
    size_t block = 0;
    int result = 0;

    if ((data == NULL && length != 0) || output == NULL || output_length == NULL ||
        length > 0xffffffu) return 0;
    blocks = length == 0 ? 1 : (length + 0x3fff) / 0x4000;
    capacity = 4 + blocks * (0x4050 + 2);
    if (capacity > 0xffffffu) return 0;
    stream = LZ4_createStream();
    frame = malloc(capacity);
    buffers = malloc(0x8000);
    if (stream == NULL || frame == NULL || buffers == NULL) goto done;
    if (compression != NULL && compression->dictionary_length != 0) {
        LZ4_loadDict(stream, (const char *)compression->dictionary, compression->dictionary_length);
    }
    do {
        size_t count = length - consumed;
        char *source = buffers + (block & 1u) * 0x4000;
        int compressed;

        if (count > 0x4000) count = 0x4000;
        if (count != 0) memcpy(source, input + consumed, count);
        compressed = LZ4_compress_fast_continue(stream, source, (char *)frame + used + 2,
                                                (int)count, 0x4050, 1);
        if (compressed <= 0 || compressed > 0x4050) goto done;
        frame[used] = (unsigned char)((unsigned)compressed >> 8);
        frame[used + 1] = (unsigned char)compressed;
        used += (size_t)compressed + 2;
        consumed += count;
        ++block;
    } while (consumed < length);
    frame[0] = 0xef;
    frame[1] = (unsigned char)(used >> 16);
    frame[2] = (unsigned char)(used >> 8);
    frame[3] = (unsigned char)used;
    *output = frame;
    *output_length = used;
    frame = NULL;
    result = 1;

done:
    LZ4_freeStream(stream);
    free(frame);
    free(buffers);
    return result;
}
