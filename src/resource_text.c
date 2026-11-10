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

cg_map_result cg_resource_text_open(FILE *file, iconv_t *converter)
{
    char line[65536];
    char checked[sizeof(line)];
    iconv_t validator = iconv_open("UTF-8", "UTF-8");
    int utf8 = 1;

    *converter = (iconv_t)-1;
    if (validator == (iconv_t)-1) return CG_MAP_IO_ERROR;
    while (fgets(line, sizeof(line), file) != NULL) {
        if (line[0] == '#') continue;
        if (!cg_resource_text_convert(validator, line, checked, sizeof(checked))) {
            utf8 = 0;
            break;
        }
    }
    iconv_close(validator);
    if (ferror(file) || fseek(file, 0, SEEK_SET) != 0) return CG_MAP_IO_ERROR;
    if (!utf8) return CG_MAP_OK;
    *converter = iconv_open("CP950", "UTF-8");
    return *converter == (iconv_t)-1 ? CG_MAP_IO_ERROR : CG_MAP_OK;
}
