#include "resource_text.h"

#include <string.h>

int cg_resource_text_convert(iconv_t converter, char *input, char *output, size_t capacity)
{
    size_t remaining = strlen(input);
    size_t available = capacity - 1;

    if (iconv(converter, &input, &remaining, &output, &available) == (size_t)-1) return 0;
    *output = '\0';
    return 1;
}

static cg_map_result check_encoding(FILE *file, const char *encoding, int *valid)
{
    char line[65536];
    char checked[sizeof(line) * 2];
    iconv_t validator = iconv_open("UTF-8", encoding);

    if (validator == (iconv_t)-1) return CG_MAP_IO_ERROR;
    *valid = 1;
    while (fgets(line, sizeof(line), file) != NULL) {
        if (line[0] == '#') continue;
        if (!cg_resource_text_convert(validator, line, checked, sizeof(checked))) {
            *valid = 0;
            break;
        }
    }
    iconv_close(validator);
    if (ferror(file) || fseek(file, 0, SEEK_SET) != 0) return CG_MAP_IO_ERROR;
    return CG_MAP_OK;
}

cg_map_result cg_resource_text_open(FILE *file, iconv_t *converter)
{
    int valid;
    cg_map_result result;

    *converter = (iconv_t)-1;
    result = check_encoding(file, "UTF-8", &valid);
    if (result != CG_MAP_OK || valid) return result;
    result = check_encoding(file, "CP950", &valid);
    if (result != CG_MAP_OK) return result;
    *converter = iconv_open("UTF-8", valid ? "CP950" : "GBK");
    return *converter == (iconv_t)-1 ? CG_MAP_IO_ERROR : CG_MAP_OK;
}
