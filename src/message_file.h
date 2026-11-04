#ifndef CG_MESSAGE_FILE_H
#define CG_MESSAGE_FILE_H

#include "map_file.h"

typedef struct {
    int id;
    char *text;
} cg_message;

typedef struct {
    cg_message *entries;
    size_t count;
} cg_message_file;

cg_map_result cg_message_file_load(const char *path, cg_message_file **out);
cg_map_result cg_bad_message_file_load(const char *path, cg_message_file **out);
void cg_message_file_free(cg_message_file *messages);
const char *cg_message_file_get(const cg_message_file *messages, int id);
const char *cg_bad_message_file_get(const cg_message_file *messages, int id);
int cg_bad_message_line(const cg_message_file *messages, int id, size_t index,
                         char *out, size_t capacity);

#endif
