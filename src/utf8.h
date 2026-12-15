#ifndef CG_UTF8_H
#define CG_UTF8_H

#include <stddef.h>

static inline size_t cg_utf8_width(unsigned char lead)
{
    if (lead < 0x80) return 1;
    if (lead < 0xc2 || lead > 0xf4) return 0;
    if (lead < 0xe0) return 2;
    return lead < 0xf0 ? 3 : 4;
}

static inline size_t cg_utf8_next(const char *text)
{
    const unsigned char *p = (const unsigned char *)text;
    size_t width = cg_utf8_width(*p);
    size_t i;

    for (i = 1; i < width; ++i) {
        if ((p[i] & 0xc0) != 0x80) return 0;
    }
    if ((*p == 0xe0 && p[1] < 0xa0) || (*p == 0xed && p[1] >= 0xa0) ||
        (*p == 0xf0 && p[1] < 0x90) || (*p == 0xf4 && p[1] >= 0x90)) return 0;
    return width;
}

static inline int cg_utf8_valid(const char *text)
{
    while (*text != 0) {
        size_t width = cg_utf8_next(text);

        if (width == 0) return 0;
        text += width;
    }
    return 1;
}

#endif
