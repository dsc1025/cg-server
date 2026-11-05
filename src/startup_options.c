#include "startup_options.h"

#include <stdlib.h>
#include <string.h>

static void copy_name(char out[32], const char *text)
{
    size_t length = strlen(text);

    if (length >= 32) {
        length = 0;
        while (text[length] != '\0') {
            size_t width = (unsigned char)text[length] >= 0x80 && text[length + 1] != '\0' ? 2 : 1;

            if (length + width >= 32) break;
            length += width;
        }
    }
    memcpy(out, text, length);
    out[length] = '\0';
}

cg_startup_action cg_startup_options_parse(int argc, char *const argv[], cg_startup_options *out)
{
    cg_startup_options options = {0};
    const char *name;

    if (argc < 1 || argv == NULL || argv[0] == NULL || out == NULL) return CG_STARTUP_INVALID_ARGUMENT;
    name = strrchr(argv[0], '\\');
    copy_name(options.program_name, name == NULL ? argv[0] : name + 1);
    copy_name(options.setup_path, "setup.cf");
    for (int i = 1; i < argc; ++i) {
        const char *option = argv[i];
        char key;
        const char *value;

        if (option == NULL) return CG_STARTUP_INVALID_ARGUMENT;
        if (*option != '-' || option[1] == '\0' || strcmp(option, "--") == 0) break;
        key = option[1];
        if (key != 'd' && key != 'f' && key != 'e') {
            *out = options;
            return CG_STARTUP_USAGE;
        }
        value = option + 2;
        if (*value == '\0') {
            if (++i >= argc) {
                *out = options;
                return CG_STARTUP_USAGE;
            }
            value = argv[i];
            if (value == NULL) return CG_STARTUP_INVALID_ARGUMENT;
        }
        if (key == 'e') {
            options.export_path = value;
            *out = options;
            return CG_STARTUP_EXPORT_MESSAGES;
        }
        if (key == 'f') {
            copy_name(options.setup_path, value);
        } else {
            char *end;
            long long number = strtoll(value, &end, 10);

            if (*end != '\0') {
                *out = options;
                return CG_STARTUP_INVALID_DEBUG;
            }
            if (number > INT32_MAX) number = INT32_MAX;
            if (number < INT32_MIN) number = INT32_MIN;
            options.debug_level = (uint8_t)number;
        }
    }
    *out = options;
    return CG_STARTUP_SERVE;
}
