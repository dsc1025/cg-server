#ifndef CG_RESOURCE_TEXT_H
#define CG_RESOURCE_TEXT_H

#include "map_file.h"

#include <iconv.h>
#include <stdio.h>

cg_map_result cg_resource_text_detect_utf8(FILE *file, int *utf8);
cg_map_result cg_resource_text_open(FILE *file, iconv_t *converter);
int cg_resource_text_convert(iconv_t converter, char *input, char *output, size_t capacity);

#endif
