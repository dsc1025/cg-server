#include "account_password.h"

#include <ctype.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

int cg_account_password_hash(const char *password, const char *cdkey, char output[37])
{
    static const uint32_t constants[64] = {
        0xd76aa478u, 0xe8c7b756u, 0x242070dbu, 0xc1bdceeeu,
        0xf57c0fafu, 0x4787c62au, 0xa8304613u, 0xfd469501u,
        0x698098d8u, 0x8b44f7afu, 0xffff5bb1u, 0x895cd7beu,
        0x6b901122u, 0xfd987193u, 0xa679438eu, 0x49b40821u,
        0xf61e2562u, 0xc040b340u, 0x265e5a51u, 0xe9b6c7aau,
        0xd62f105du, 0x02441453u, 0xd8a1e681u, 0xe7d3fbc8u,
        0x21e1cde6u, 0xc33707d6u, 0xf4d50d87u, 0x455a14edu,
        0xa9e3e905u, 0xfcefa3f8u, 0x676f02d9u, 0x8d2a4c8au,
        0xfffa3942u, 0x8771f681u, 0x6d9d6122u, 0xfde5380cu,
        0xa4beea44u, 0x4bdecfa9u, 0xf6bb4b60u, 0xbebfbc70u,
        0x289b7ec6u, 0xeaa127fau, 0xd4ef3085u, 0x04881d05u,
        0xd9d4d039u, 0xe6db99e5u, 0x1fa27cf8u, 0xc4ac5665u,
        0xf4292244u, 0x432aff97u, 0xab9423a7u, 0xfc93a039u,
        0x655b59c3u, 0x8f0ccc92u, 0xffeff47du, 0x85845dd1u,
        0x6fa87e4fu, 0xfe2ce6e0u, 0xa3014314u, 0x4e0811a1u,
        0xf7537e82u, 0xbd3af235u, 0x2ad7d2bbu, 0xeb86d391u
    };
    static const unsigned shifts[64] = {
        7,12,17,22,7,12,17,22,7,12,17,22,7,12,17,22,
        5,9,14,20,5,9,14,20,5,9,14,20,5,9,14,20,
        4,11,16,23,4,11,16,23,4,11,16,23,4,11,16,23,
        6,10,15,21,6,10,15,21,6,10,15,21,6,10,15,21
    };
    static const char hex[] = "0123456789abcdef";
    uint32_t state[4] = {0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u};
    size_t password_length;
    size_t key_length;
    size_t length;
    size_t padded;
    size_t offset;
    size_t i;
    uint64_t bits;
    unsigned char *data;

    if (password == NULL || output == NULL) return 0;
    if (cdkey == NULL) cdkey = "";
    password_length = strlen(password);
    key_length = strlen(cdkey);
    if (password_length > SIZE_MAX - 7 || key_length > SIZE_MAX - 7 - password_length) return 0;
    length = password_length + 7 + key_length;
    if (length > SIZE_MAX - 72) return 0;
    padded = (length + 72) / 64 * 64;
    data = calloc(padded, 1);
    if (data == NULL) return 0;
    memcpy(data, password, password_length);
    memcpy(data + password_length, "_cgmsv_", 7);
    for (i = 0; i < key_length; ++i) {
        data[password_length + 7 + i] = (unsigned char)tolower((unsigned char)cdkey[i]);
    }
    data[length] = 0x80;
    bits = (uint64_t)length * 8;
    for (i = 0; i < 8; ++i) data[padded - 8 + i] = (unsigned char)(bits >> (i * 8));
    for (offset = 0; offset < padded; offset += 64) {
        uint32_t words[16];
        uint32_t a = state[0];
        uint32_t b = state[1];
        uint32_t c = state[2];
        uint32_t d = state[3];

        for (i = 0; i < 16; ++i) {
            const unsigned char *p = data + offset + i * 4;

            words[i] = (uint32_t)p[0] | (uint32_t)p[1] << 8 |
                       (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
        }
        for (i = 0; i < 64; ++i) {
            uint32_t f;
            uint32_t next;
            size_t index;

            if (i < 16) {
                f = (b & c) | (~b & d);
                index = i;
            } else if (i < 32) {
                f = (d & b) | (~d & c);
                index = (5 * i + 1) & 15;
            } else if (i < 48) {
                f = b ^ c ^ d;
                index = (3 * i + 5) & 15;
            } else {
                f = c ^ (b | ~d);
                index = (7 * i) & 15;
            }
            next = a + f + constants[i] + words[index];
            next = b + ((next << shifts[i]) | (next >> (32 - shifts[i])));
            a = d;
            d = c;
            c = b;
            b = next;
        }
        state[0] += a;
        state[1] += b;
        state[2] += c;
        state[3] += d;
    }
    free(data);
    memcpy(output, "md5:", 4);
    for (i = 0; i < 16; ++i) {
        unsigned byte = (state[i / 4] >> ((i & 3) * 8)) & 255;

        output[4 + i * 2] = hex[byte >> 4];
        output[5 + i * 2] = hex[byte & 15];
    }
    output[36] = '\0';
    return 1;
}
