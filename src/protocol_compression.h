#ifndef CG_PROTOCOL_COMPRESSION_H
#define CG_PROTOCOL_COMPRESSION_H

#include <stddef.h>

typedef struct cg_protocol_compression cg_protocol_compression;

/* A missing or NULL dictionary path uses an empty dictionary. */
int cg_protocol_compression_load(const char *path, cg_protocol_compression **out);
void cg_protocol_compression_free(cg_protocol_compression *compression);
/* Success transfers a complete frame to the caller, which frees it. */
int cg_protocol_compression_encode(const cg_protocol_compression *compression,
                                    const void *data, size_t length,
                                    unsigned char **output, size_t *output_length);

#endif
