#ifndef CG_LOCALIZED_MESSAGES_H
#define CG_LOCALIZED_MESSAGES_H

#include "map_file.h"

typedef struct cg_localized_messages cg_localized_messages;

/* A NULL path loads built-in messages; a file overlays the built-in values. */
/* File values retain encoding after YAML parsing; NULL leaves UTF-8 values unchanged. */
cg_map_result cg_localized_messages_load(const char *path, const char *encoding,
                                            cg_localized_messages **out);
/* Native startup retains defaults and earlier overrides after an overlay error. */
cg_map_result cg_localized_messages_load_startup(const char *path, const char *encoding,
                                                    cg_localized_messages **out);
cg_map_result cg_localized_messages_export_defaults(const char *path);
/* A NULL messages table reads the built-in values. */
const char *cg_localized_message_get(const cg_localized_messages *messages, int id);
const char *cg_localized_message_find(const cg_localized_messages *messages, int id);
void cg_localized_messages_free(cg_localized_messages *messages);

#endif
