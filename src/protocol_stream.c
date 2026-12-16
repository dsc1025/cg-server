#include "protocol_stream.h"
#include "protocol_fields.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

int cg_protocol_stream_init(cg_protocol_stream *stream, size_t capacity)
{
    unsigned char *data;

    if (stream == NULL || capacity == 0) return 0;
    data = malloc(capacity);
    if (data == NULL) return 0;
    stream->data = data;
    stream->capacity = capacity;
    stream->used = 0;
    stream->scanned_size = 0;
    return 1;
}

void cg_protocol_stream_free(cg_protocol_stream *stream)
{
    if (stream == NULL) return;
    free(stream->data);
    memset(stream, 0, sizeof(*stream));
}

int cg_protocol_stream_append(cg_protocol_stream *stream, const void *data, size_t length)
{
    if (stream == NULL || stream->data == NULL ||
        (data == NULL && length != 0) || stream->used > stream->capacity ||
        length > stream->capacity - stream->used) return 0;
    if (length != 0) memcpy(stream->data + stream->used, data, length);
    stream->used += length;
    return 1;
}

int cg_protocol_stream_next(cg_protocol_stream *stream, char *output,
                            size_t capacity, size_t *length)
{
    size_t limit;
    size_t i;

    if (stream == NULL || stream->data == NULL || output == NULL || length == NULL ||
        stream->used > stream->capacity) return -1;
    if (stream->used == 0 || stream->used == stream->scanned_size) return 0;
    limit = stream->used < 65535 ? stream->used : 65535;
    for (i = 0; i < limit; ++i) {
        if (stream->data[i] == '\n') {
            size_t consumed = i + 1;

            if (capacity <= consumed) return -1;
            memcpy(output, stream->data, consumed);
            output[consumed] = '\0';
            memmove(stream->data, stream->data + consumed, stream->used - consumed);
            stream->used -= consumed;
            stream->scanned_size = 0;
            *length = consumed;
            return 1;
        }
    }
    stream->scanned_size = stream->used;
    return 0;
}

static uint32_t wire_word(const unsigned char *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void wire_put_word(unsigned char *p, uint32_t value)
{
    unsigned i;

    for (i = 0; i < 4; ++i) p[i] = (unsigned char)(value >> (8 * i));
}

static uint32_t wire_mix(uint32_t value, uint32_t left, uint32_t right, uint32_t sum)
{
    return ((value << 4) + left) ^ ((value >> 5) + right) ^ (sum + value);
}

static void wire_crypt(unsigned char *data, size_t size, const unsigned char *key, int decrypt)
{
    const uint32_t delta = UINT32_C(0x9e3779b9);
    uint32_t k0 = wire_word(key);
    uint32_t k1 = wire_word(key + 4);
    uint32_t k2 = wire_word(key + 8);
    uint32_t k3 = wire_word(key + 12);
    size_t offset;

    for (offset = 0; offset < size; offset += 8) {
        uint32_t left = wire_word(data + offset);
        uint32_t right = wire_word(data + offset + 4);
        uint32_t previous = left;
        unsigned round;

        if (decrypt) {
            uint32_t sum = delta * 32u;

            for (round = 0; round < 32; ++round) {
                right -= wire_mix(left, k2, k3, sum);
                left -= wire_mix(right, k0, k1, sum);
                sum -= delta;
            }
            k1 = previous;
        } else {
            uint32_t sum = 0;

            for (round = 0; round < 32; ++round) {
                sum += delta;
                left += wire_mix(right, k0, k1, sum);
                right += wire_mix(left, k2, k3, sum);
            }
            k1 = left;
        }
        wire_put_word(data + offset, left);
        wire_put_word(data + offset + 4, right);
    }
}

static void wire_opcode(char *text, const char *first, const char *second, int decode)
{
    size_t first_length = strlen(first);
    size_t second_length = strlen(second);
    size_t i;

    if (first_length == 0 || second_length == 0) first_length = second_length = 1;
    for (i = 0; text[i] != ' ' && text[i] != '\n' && text[i] != '\0'; ++i) {
        unsigned a = ((unsigned)(signed char)first[(56 + i) % first_length] & 0xbbccu) + (unsigned)i;
        unsigned b = ((unsigned)(signed char)second[(84 + i) % second_length] & 0xcabu) + (unsigned)i;
        unsigned shift;
        int value = (unsigned char)text[i];
        int add = ((a & 2u) == 0) != decode;

        switch ((a + b) & 3u) {
        case 0: shift = a & b & (unsigned)i; break;
        case 1: shift = (a ^ b) | (unsigned)i; break;
        case 2: shift = a * b + (unsigned)i; break;
        default: shift = (a | b) ^ (unsigned)i; break;
        }
        shift &= 7u;
        if (shift == 7) shift = 6;
        if (add) {
            value += (int)shift;
            if (value >= 123 || (value > 90 && value < 97)) value -= 26;
        } else {
            value -= (int)shift;
            if (value < 65 || (value > 90 && value < 97)) value += 26;
        }
        text[i] = (char)value;
    }
}

static int wire_auth_fields(cg_protocol_client_wire *client, char *packet)
{
    char *password = strchr(packet + 5, ' ');
    char *account;
    char *end;
    int ok;

    if (password == NULL) return 0;
    ++password;
    account = strchr(password, ' ');
    if (account == NULL) return 0;
    end = strchr(account + 1, ' ');
    if (end == NULL) return 0;
    *account = '\0';
    *end = '\0';
    ok = cg_protocol_string_decode(password, client->password, sizeof(client->password)) &&
         cg_protocol_string_decode(account + 1, client->account, sizeof(client->account)) &&
         client->account[0] != '\0' && client->password[0] != '\0';
    *account = ' ';
    *end = ' ';
    return ok;
}

int cg_protocol_client_wire_next(cg_protocol_client_wire *client, cg_protocol_stream *input,
                                    char *packet, size_t capacity, size_t *length)
{
    static const unsigned char receive_key[16] = {
        0xba, 0x42, 0x5d, 0x13, 0x98, 0xbf, 0x47, 0x39, 0x85, 0x04, 0x1a, 0x0f, 0x5e, 0x4c, 0x9f, 0x25
    };
    static const unsigned char send_key[16] = {
        0xa7, 0x8b, 0x76, 0x1b, 0xf9, 0x7e, 0x95, 0x25, 0xb8, 0xbf, 0xb1, 0x0f, 0x46, 0xea, 0x39, 0x30
    };
    unsigned char *frame;
    const unsigned char *end;
    size_t size;
    size_t used;
    size_t line;

    if (input->used < 2) return 0;
    if (client->active == CG_WIRE_REGISTRATION) return -1;
    size = input->data[0] | (size_t)input->data[1] << 8;
    if (size < 8 || size > 0x4000 || (size & 7u) != 0 || size + 2 > input->capacity) return -1;
    if (input->used < size + 2) return 0;
    if (client->active == 1) {
        memcpy(client->receive_key, receive_key, sizeof(receive_key));
        memcpy(client->send_key, send_key, sizeof(send_key));
    }
    frame = input->data + 2;
    wire_crypt(frame, size, client->receive_key, 1);
    used = frame[size - 2] | (size_t)frame[size - 1] << 8;
    if (used < 2 || used > size - 2 || size - used > 9) return -1;
    end = memchr(frame + 1, '\n', used - 1);
    if (end == NULL) return -1;
    line = (size_t)(end - frame);
    if (line >= capacity || memchr(frame + 1, '\0', line) != NULL) return -1;
    memcpy(packet, frame + 1, line);
    packet[line] = '\0';
    if (client->auth_reply_queued && client->preauth_bytes == 0) {
        wire_opcode(packet, client->account, client->password, 1);
    }
    else wire_opcode(packet, "uCYPWdjs", "MsItMVhgbWP", 1);
    if (client->active == 1) {
        if (strncmp(packet, "RegisterInfo ", 13) == 0 || strncmp(packet, "RegisterAccount ", 16) == 0) {
            client->active = CG_WIRE_REGISTRATION;
        } else {
            if (strncmp(packet, "JFVf ", 5) != 0 || !wire_auth_fields(client, packet)) return -1;
            client->active = 2;
        }
    }
    memcpy(client->receive_key, frame, used < sizeof(client->receive_key) ? used : sizeof(client->receive_key));
    memmove(input->data, frame + size, input->used - size - 2);
    input->used -= size + 2;
    client->preauth_bytes -= client->preauth_bytes < size + 2 ? client->preauth_bytes : size + 2;
    *length = line;
    return 1;
}

int cg_protocol_client_wire_queue(cg_protocol_client_wire *client, cg_protocol_stream *wire,
                                     const unsigned char *data, size_t length)
{
    while (length != 0) {
        const unsigned char *end = memchr(data, '\n', length);
        size_t line;
        size_t size;
        unsigned char *frame;
        unsigned char *pending;

        if (end == NULL) return 0;
        line = (size_t)(end - data) + 1;
        if (line > 0x3ffe) return 0;
        size = (line + 9) & ~(size_t)7;
        if (size > 0x4000 || size + 2 > SIZE_MAX - wire->used) return 0;
        if (wire->used + size + 2 > wire->capacity) {
            pending = realloc(wire->data, wire->used + size + 2);
            if (pending == NULL) return 0;
            wire->data = pending;
            wire->capacity = wire->used + size + 2;
        }
        frame = wire->data + wire->used;
        frame[0] = (unsigned char)size;
        frame[1] = (unsigned char)(size >> 8);
        memset(frame + 2, 0, size);
        memcpy(frame + 2, data, line);
        if (client->active == CG_WIRE_REGISTRATION)
            wire_opcode((char *)frame + 2, "uCYPWdjs", "MsItMVhgbWP", 0);
        else wire_opcode((char *)frame + 2, client->account, client->password, 0);
        frame[size] = (unsigned char)line;
        frame[size + 1] = (unsigned char)(line >> 8);
        {
            unsigned char next_key[16];
            size_t key_bytes = line < sizeof(next_key) ? line : sizeof(next_key);

            /* Short messages leave the remaining key bytes unchanged. */
            memcpy(next_key, frame + 2, key_bytes);
            wire_crypt(frame + 2, size, client->send_key, 0);
            memcpy(client->send_key, next_key, key_bytes);
        }
        wire->used += size + 2;
        data += line;
        length -= line;
    }
    return 1;
}
