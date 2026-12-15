#include "localized_messages.h"
#include "localized_messages_default.h"
#include "yaml_data.h"

#include <errno.h>
#include <iconv.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

struct cg_localized_messages {
    char *texts[8192];
};

static cg_map_result copy_message(const char *text, size_t length, iconv_t converter, char **out)
{
    size_t capacity;
    size_t used = 0;
    size_t remaining = length;
    char *input = (char *)text;
    char *copy;
    int flushing = 0;

    if (remaining == SIZE_MAX) return CG_MAP_NO_MEMORY;
    capacity = remaining + 1;
    copy = malloc(capacity);
    if (copy == NULL) return CG_MAP_NO_MEMORY;
    if (converter == (iconv_t)-1) {
        memcpy(copy, input, remaining);
        used = remaining;
    } else {
        iconv(converter, NULL, NULL, NULL, NULL);
        for (;;) {
            char *output = copy + used;
            size_t available = capacity - used - 1;
            size_t result = iconv(converter, flushing ? NULL : &input,
                                    flushing ? NULL : &remaining, &output, &available);

            used = capacity - available - 1;
            if (result != (size_t)-1) {
                if (flushing) break;
                flushing = 1;
            } else if (errno == E2BIG) {
                char *grown;

                if (capacity > SIZE_MAX / 2) {
                    free(copy);
                    return CG_MAP_NO_MEMORY;
                }
                grown = realloc(copy, capacity * 2);
                if (grown == NULL) {
                    free(copy);
                    return CG_MAP_NO_MEMORY;
                }
                copy = grown;
                capacity *= 2;
            } else {
                free(copy);
                return CG_MAP_INVALID_FORMAT;
            }
        }
    }
    copy[used] = '\0';
    *out = copy;
    return CG_MAP_OK;
}

void cg_localized_messages_free(cg_localized_messages *messages)
{
    size_t i;

    if (messages == NULL) return;
    for (i = 0; i < 8192; ++i) free(messages->texts[i]);
    free(messages);
}

static cg_map_result load_messages(const char *path, const char *encoding, int startup,
                                      cg_localized_messages **out)
{
    yaml_document_t document;
    yaml_node_t *root;
    yaml_node_pair_t *pair;
    cg_localized_messages *messages;
    cg_map_result result;
    iconv_t converter = (iconv_t)-1;
    size_t i;

    if (out == NULL) return CG_MAP_INVALID_ARGUMENT;
    messages = calloc(1, sizeof(*messages));
    if (messages == NULL) return CG_MAP_NO_MEMORY;
    if (startup) {
        converter = iconv_open("UTF-8", "CP950");
        if (converter == (iconv_t)-1) {
            cg_localized_messages_free(messages);
            return CG_MAP_IO_ERROR;
        }
    }
    for (i = 0; i < sizeof(default_messages) / sizeof(default_messages[0]); ++i) {
        char *copy;

        result = copy_message(default_messages[i].text, strlen(default_messages[i].text), converter, &copy);
        if (startup && result == CG_MAP_INVALID_FORMAT) continue;
        if (result != CG_MAP_OK) {
            if (converter != (iconv_t)-1) iconv_close(converter);
            cg_localized_messages_free(messages);
            return result;
        }
        messages->texts[default_messages[i].id] = copy;
    }
    if (converter != (iconv_t)-1) {
        iconv_close(converter);
        converter = (iconv_t)-1;
    }
    if (path == NULL) {
        *out = messages;
        return CG_MAP_OK;
    }
    result = cg_yaml_load(path, startup ? NULL : encoding, &document);
    if (startup && result == CG_MAP_INVALID_FORMAT && encoding != NULL) {
        result = cg_yaml_load(path, encoding, &document);
    }
    if (result != CG_MAP_OK) {
        if (startup) {
            *out = messages;
            return CG_MAP_OK;
        }
        cg_localized_messages_free(messages);
        return result;
    }
    root = yaml_document_get_root_node(&document);
    if (root != NULL && root->type != YAML_MAPPING_NODE) {
        result = CG_MAP_INVALID_FORMAT;
        goto failed;
    }
    if (!startup && encoding != NULL) {
        converter = iconv_open(encoding, "UTF-8");
        if (converter == (iconv_t)-1) {
            result = errno == ENOMEM ? CG_MAP_NO_MEMORY : CG_MAP_INVALID_ARGUMENT;
            goto failed;
        }
    }
    if (root != NULL) {
        for (pair = root->data.mapping.pairs.start; pair != root->data.mapping.pairs.top; ++pair) {
            yaml_node_t *key = yaml_document_get_node(&document, pair->key);
            yaml_node_t *value = yaml_document_get_node(&document, pair->value);
            char *copy;
            int id;

            if (!cg_yaml_integer(key, &id) || id < 0 || id >= 8192 || value == NULL ||
                value->type != YAML_SCALAR_NODE) {
                result = CG_MAP_INVALID_FORMAT;
                goto failed;
            }
            result = copy_message((const char *)value->data.scalar.value, value->data.scalar.length, converter, &copy);
            if (startup && result == CG_MAP_INVALID_FORMAT) continue;
            if (result != CG_MAP_OK) goto failed;
            free(messages->texts[id]);
            messages->texts[id] = copy;
        }
    }
    if (converter != (iconv_t)-1) iconv_close(converter);
    yaml_document_delete(&document);
    *out = messages;
    return CG_MAP_OK;

failed:
    if (converter != (iconv_t)-1) iconv_close(converter);
    yaml_document_delete(&document);
    if (startup) {
        *out = messages;
        return CG_MAP_OK;
    }
    cg_localized_messages_free(messages);
    return result;
}

cg_map_result cg_localized_messages_load(const char *path, const char *encoding,
                                            cg_localized_messages **out)
{
    return load_messages(path, encoding, 0, out);
}

cg_map_result cg_localized_messages_load_startup(const char *path, const char *encoding,
                                                    cg_localized_messages **out)
{
    return load_messages(path, encoding, 1, out);
}

const char *cg_localized_message_get(const cg_localized_messages *messages, int id)
{
    const char *text = cg_localized_message_find(messages, id);

    return text == NULL ? "" : text;
}

static pthread_once_t defaults_once = PTHREAD_ONCE_INIT;
static cg_localized_messages *utf8_defaults;

static void initialize_defaults(void)
{
    load_messages(NULL, NULL, 1, &utf8_defaults);
}

const char *cg_localized_message_find(const cg_localized_messages *messages, int id)
{
    if (id < 0 || id >= 8192) return NULL;
    if (messages == NULL) {
        if (pthread_once(&defaults_once, initialize_defaults) != 0) return NULL;
        messages = utf8_defaults;
    }
    return messages == NULL ? NULL : messages->texts[id];
}
