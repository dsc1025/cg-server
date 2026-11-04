#ifndef CG_PROTOCOL_FIELDS_H
#define CG_PROTOCOL_FIELDS_H

#include <stddef.h>
#include <stdint.h>

int32_t cg_protocol_integer_decode(const char *text);
int cg_protocol_integer_encode(int32_t value, char *output, size_t capacity);
int cg_protocol_string_encode(const char *text, char *output, size_t capacity);
int cg_protocol_string_decode(const char *text, char *output, size_t capacity);
int cg_protocol_fields_split(char *text, char **fields, size_t capacity,
                                size_t *count);
int cg_protocol_fields_split_upstream(char *text, char **fields, size_t capacity,
                                        size_t *count);

#endif
