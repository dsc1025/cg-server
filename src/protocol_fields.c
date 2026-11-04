#include "protocol_fields.h"

#include <string.h>

int32_t cg_protocol_integer_decode(const char *text)
{
    uint32_t value = 0;
    int negative = 0;

    if (text == NULL) return 0;
    if (*text == '-') {
        negative = 1;
        ++text;
    }
    while (*text != '\0') {
        unsigned char c = (unsigned char)*text++;
        uint32_t digit;

        if (c >= '0' && c <= '9') digit = c - '0';
        else if (c >= 'a' && c <= 'z') digit = c - 'a' + 10;
        else if (c >= 'A' && c <= 'Z') digit = c - 'A' + 36;
        else return 0;
        value = value * 62 + digit;
    }
    if (negative) value = 0u - value;
    if (value <= INT32_MAX) return (int32_t)value;
    return -1 - (int32_t)(UINT32_MAX - value);
}

int cg_protocol_integer_encode(int32_t value, char *output, size_t capacity)
{
    static const char digits[] = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
    char reversed[6];
    uint32_t magnitude = value < 0 ? 0u - (uint32_t)value : (uint32_t)value;
    size_t count = 0;
    size_t written = 0;

    if (output == NULL) return 0;
    do {
        reversed[count++] = digits[magnitude % 62];
        magnitude /= 62;
    } while (magnitude != 0);
    if (capacity <= count + (value < 0 ? 1u : 0u)) return 0;
    if (value < 0) output[written++] = '-';
    while (count != 0) output[written++] = reversed[--count];
    output[written] = '\0';
    return 1;
}

static int string_convert(const char *text, char *output, size_t capacity,
                            int decode)
{
    size_t input = 0;
    size_t length = 0;
    size_t written = 0;
    int pass;

    if (text == NULL || output == NULL || capacity == 0) return 0;
    length = strlen(text);
    for (pass = 0; pass < 2; ++pass) {
        input = 0;
        written = 0;
        while (input < length) {
            unsigned char c = (unsigned char)text[input++];
            unsigned char bytes[2];
            size_t count = 1;

            bytes[0] = c;
            if (c >= 0x80) {
                if (input == length) return 0;
                bytes[1] = (unsigned char)text[input++];
                count = 2;
            } else if (decode) {
                if (c == '\\' && input < length) {
                    c = (unsigned char)text[input++];
                    if (c == 'S') bytes[0] = ' ';
                    else if (c == 'n') bytes[0] = '\n';
                    else if (c == 'r') bytes[0] = '\r';
                    else bytes[0] = '\\';
                }
            } else if (c == '\\' || c == ' ' || c == '\n' || c == '\r') {
                bytes[0] = '\\';
                bytes[1] = c == ' ' ? 'S' : c == '\n' ? 'n' : c == '\r' ? 'r' : '\\';
                count = 2;
            }
            if (count >= capacity - written) return 0;
            if (pass != 0) memcpy(output + written, bytes, count);
            written += count;
        }
    }
    output[written] = '\0';
    return 1;
}

int cg_protocol_string_encode(const char *text, char *output, size_t capacity)
{
    return string_convert(text, output, capacity, 0);
}

int cg_protocol_string_decode(const char *text, char *output, size_t capacity)
{
    return string_convert(text, output, capacity, 1);
}

static int split_fields(char *text, char **fields, size_t capacity,
                        size_t *count, int client)
{
    size_t required;
    size_t used = 0;
    char *cursor;

    if (text == NULL || fields == NULL || count == NULL) return 0;
    required = *text == '\0' ? 0 : 1;
    for (cursor = text; *cursor != '\0'; ++cursor) {
        if (*cursor == ' ' || (client && (unsigned char)*cursor == 0x17)) ++required;
    }
    if (required >= capacity) return 0;
    if (*text != '\0') fields[used++] = text;
    for (cursor = text; *cursor != '\0'; ++cursor) {
        if (*cursor == ' ' || (client && (unsigned char)*cursor == 0x17)) fields[used++] = cursor + 1;
    }
    fields[used] = NULL;
    for (cursor = text; *cursor != '\0'; ++cursor) {
        if (*cursor == ' ' || *cursor == '\n' || *cursor == '\r') *cursor = '\0';
    }
    *count = used;
    return 1;
}

int cg_protocol_fields_split(char *text, char **fields, size_t capacity, size_t *count)
{
    return split_fields(text, fields, capacity, count, 1);
}

int cg_protocol_fields_split_upstream(char *text, char **fields, size_t capacity, size_t *count)
{
    return split_fields(text, fields, capacity, count, 0);
}
