#include "login_protocol.h"
#include "protocol_fields.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int cg_login_protocol_logout_decode(const char *packet)
{
    unsigned char next;

    if (packet == NULL) return 0;
    if (strncmp(packet, "WA", 2) != 0) return -1;
    next = (unsigned char)packet[2];
    return next == '\0' || next == ' ' || next == '\r' || next == '\n' ? 1 : -1;
}

cg_login_packet_result cg_login_protocol_receive(cg_login_session *session,
                                                char *packet, cg_login_reply *reply)
{
    char **fields;
    size_t packet_length;
    size_t count;
    cg_login_packet_result result = CG_LOGIN_PACKET_UNKNOWN;

    if (session == NULL || packet == NULL || reply == NULL) return CG_LOGIN_PACKET_INVALID;
    packet_length = strlen(packet);
    if (packet_length > SIZE_MAX / sizeof(*fields) - 2) return CG_LOGIN_PACKET_INVALID;
    fields = malloc((packet_length + 2) * sizeof(*fields));
    if (fields == NULL) return CG_LOGIN_PACKET_INVALID;
    if (!cg_protocol_fields_split(packet, fields, packet_length + 2, &count)) {
        free(fields);
        return CG_LOGIN_PACKET_INVALID;
    }
    reply->code = 0;
    reply->message = NULL;
    if (count == 0 || fields[0][0] == '\0') {
        result = CG_LOGIN_PACKET_IGNORED;
    } else if (strcmp(fields[0], "yp") == 0 || strcmp(fields[0], "rvb") == 0 ||
                strcmp(fields[0], "IcE") == 0 || strcmp(fields[0], "SWITMM") == 0 ||
                strcmp(fields[0], "cZt") == 0 || strcmp(fields[0], "sz") == 0 ||
                strcmp(fields[0], "cEj") == 0 || strcmp(fields[0], "nB") == 0 ||
                strcmp(fields[0], "FVm") == 0 || strcmp(fields[0], "RXr") == 0 ||
                strcmp(fields[0], "Flvp") == 0) {
        result = CG_LOGIN_PACKET_IGNORED;
    } else if (strcmp(fields[0], "IPy") == 0) {
        int32_t value = cg_protocol_integer_decode(count > 1 ? fields[1] : NULL);

        session->client_timing_value = value < 0 ? 0 : value;
        result = CG_LOGIN_PACKET_CLIENT_TIMING;
    } else if (strcmp(fields[0], "Or") == 0) {
        char *text = count > 1 ? fields[1] : NULL;

        if (text != NULL && !cg_protocol_string_decode(text, text, strlen(text) + 1)) {
            result = CG_LOGIN_PACKET_INVALID;
        } else {
            reply->message = text == NULL ? "" : text;
            result = CG_LOGIN_PACKET_ECHO_REPLY;
        }
    } else if (strcmp(fields[0], "JFVf") == 0) {
        char *decoded[4] = {NULL, NULL, NULL, NULL};
        size_t i;

        for (i = 0; i < 4; ++i) {
            const char *text = i + 1 < count ? fields[i + 1] : "";
            size_t capacity = strlen(text) + 1;

            decoded[i] = malloc(capacity);
            if (decoded[i] == NULL ||
                !cg_protocol_string_decode(text, decoded[i], capacity)) break;
        }
        if (i != 4) {
            result = CG_LOGIN_PACKET_INVALID;
        } else if (cg_login_session_auth_begin(session, decoded[0], decoded[1],
                                                decoded[2], decoded[3], reply)) {
            result = CG_LOGIN_PACKET_AUTH_REQUEST;
        } else {
            result = reply->message == NULL ? CG_LOGIN_PACKET_IGNORED : CG_LOGIN_PACKET_AUTH_REPLY;
        }
        for (i = 0; i < 4; ++i) free(decoded[i]);
    } else if (strcmp(fields[0], "emRV") == 0) {
        if (cg_login_session_select_begin(session, reply)) {
            session->selection.registration = cg_protocol_integer_decode(count > 1 ? fields[1] : NULL);
            session->selection.options[0] = cg_protocol_integer_decode(count > 2 ? fields[2] : NULL);
            session->selection.options[1] = cg_protocol_integer_decode(count > 3 ? fields[3] : NULL);
            result = CG_LOGIN_PACKET_SELECT_REQUEST;
        } else {
            result = reply->message == NULL ? CG_LOGIN_PACKET_IGNORED : CG_LOGIN_PACKET_SELECT_REPLY;
        }
    } else if (strcmp(fields[0], "Godf") == 0) {
        if (cg_login_session_delete_begin(session, reply)) {
            session->selection.registration = cg_protocol_integer_decode(count > 1 ? fields[1] : NULL);
            result = CG_LOGIN_PACKET_DELETE_REQUEST;
        } else {
            result = reply->message == NULL ? CG_LOGIN_PACKET_IGNORED : CG_LOGIN_PACKET_DELETE_REPLY;
        }
    } else if (strcmp(fields[0], "Xoee") == 0) {
        result = session->authorized && session->connection_type == 2 && session->phase == 0 ?
                 CG_LOGIN_PACKET_UPGRADE_REJECTED : CG_LOGIN_PACKET_IGNORED;
    } else if (strcmp(fields[0], "Gp") == 0) {
        if (cg_login_session_list_begin(session, reply)) result = CG_LOGIN_PACKET_LIST_REQUEST;
        else result = reply->message == NULL ? CG_LOGIN_PACKET_IGNORED : CG_LOGIN_PACKET_LIST_REPLY;
    }
    free(fields);
    return result;
}

int cg_login_protocol_creation_decode(char *packet, cg_character_creation *out,
                                        const char **message)
{
    char **fields;
    char *name;
    int32_t values[12];
    size_t packet_length;
    size_t count;
    size_t i;
    int result = -2;

    if (packet == NULL || out == NULL || message == NULL) return -2;
    *message = NULL;
    if (strncmp(packet, "aSEl", 4) != 0 ||
        (packet[4] != '\0' && packet[4] != ' ' && packet[4] != '\r' && packet[4] != '\n')) return -1;
    packet_length = strlen(packet);
    if (packet_length > SIZE_MAX / sizeof(*fields) - 2) return -2;
    fields = malloc((packet_length + 2) * sizeof(*fields));
    name = malloc(packet_length + 1);
    if (fields == NULL || name == NULL) goto done;
    if (!cg_protocol_fields_split(packet, fields, packet_length + 2, &count) ||
        !cg_protocol_string_decode(count > 2 ? fields[2] : "", name, packet_length + 1)) goto done;
    values[0] = cg_protocol_integer_decode(count > 1 ? fields[1] : NULL);
    for (i = 1; i < 12; ++i) {
        values[i] = cg_protocol_integer_decode(count > i + 2 ? fields[i + 2] : NULL);
    }
    result = cg_character_creation_read(name, values, out, message);

done:
    free(fields);
    free(name);
    return result;
}

static int encode_reply(const char *header, const cg_login_reply *reply,
                        char *output, size_t capacity, size_t *length)
{
    char number[8];
    char *message;
    size_t input_length;
    size_t message_capacity;
    size_t number_length;
    size_t message_length;
    size_t needed;

    if (reply == NULL || reply->message == NULL || output == NULL || length == NULL) return 0;
    if (!cg_protocol_integer_encode(reply->code, number, sizeof(number))) return 0;
    input_length = strlen(reply->message);
    if (input_length > (SIZE_MAX - 1) / 2) return 0;
    message_capacity = input_length * 2 + 1;
    message = malloc(message_capacity);
    if (message == NULL) return 0;
    if (!cg_protocol_string_encode(reply->message, message, message_capacity)) {
        free(message);
        return 0;
    }
    number_length = strlen(number);
    message_length = strlen(message);
    if (message_length > SIZE_MAX - number_length - 8) {
        free(message);
        return 0;
    }
    needed = 3 + 1 + number_length + 1 + message_length + 1 + 1;
    if (capacity <= needed) {
        free(message);
        return 0;
    }
    memcpy(output, header, 3);
    output[3] = ' ';
    memcpy(output + 4, number, number_length);
    output[4 + number_length] = ' ';
    memcpy(output + 5 + number_length, message, message_length);
    output[5 + number_length + message_length] = ' ';
    output[6 + number_length + message_length] = '\n';
    output[7 + number_length + message_length] = '\0';
    *length = needed;
    free(message);
    return 1;
}

int cg_login_protocol_auth_reply(const cg_login_reply *reply, char *output,
                                    size_t capacity, size_t *length)
{
    return encode_reply("whV", reply, output, capacity, length);
}

int cg_login_protocol_list_reply(const cg_login_reply *reply, char *output,
                                    size_t capacity, size_t *length)
{
    return encode_reply("Daj", reply, output, capacity, length);
}

int cg_login_protocol_trial(int trial, char *output, size_t capacity, size_t *length)
{
    char number[8];
    char packet[16];
    int size;

    if (output == NULL || length == NULL ||
        !cg_protocol_integer_encode(trial, number, sizeof(number))) return 0;
    size = snprintf(packet, sizeof(packet), "PfM %s \n", number);
    if (size < 0 || (size_t)size >= sizeof(packet) || (size_t)size >= capacity) return 0;
    memcpy(output, packet, (size_t)size + 1);
    *length = (size_t)size;
    return 1;
}

int cg_login_protocol_echo_reply(const char *text, char *output, size_t capacity, size_t *length)
{
    size_t encoded_length;

    if (text == NULL || output == NULL || length == NULL || capacity < 7) return 0;
    if (!cg_protocol_string_encode(text, output + 4, capacity - 6)) return 0;
    encoded_length = strlen(output + 4);
    memcpy(output, "LOh ", 4);
    output[4 + encoded_length] = ' ';
    output[5 + encoded_length] = '\n';
    output[6 + encoded_length] = '\0';
    *length = encoded_length + 6;
    return 1;
}

int cg_login_protocol_lock_check(const char *server, const char *cdkey,
                                char *output, size_t capacity, size_t *length)
{
    char encoded_server[513];
    char encoded_cdkey[65];
    char packet[640];
    int size;

    if (server == NULL || cdkey == NULL || output == NULL || length == NULL) return 0;
    if (!cg_protocol_string_encode(server, encoded_server, sizeof(encoded_server)) ||
        !cg_protocol_string_encode(cdkey, encoded_cdkey, sizeof(encoded_cdkey))) return 0;
    size = snprintf(packet, sizeof(packet), "ACUCheckReq %s %s \n", encoded_server, encoded_cdkey);
    if (size < 0 || (size_t)size >= sizeof(packet) || (size_t)size >= capacity) return 0;
    memcpy(output, packet, (size_t)size + 1);
    *length = (size_t)size;
    return 1;
}

int cg_login_protocol_server_login(const char *name, const char *password, int number,
                                    char *output, size_t capacity, size_t *length)
{
    char encoded_name[513];
    char encoded_password[513];
    char encoded_number[8];
    char packet[1088];
    int size;

    if (name == NULL || password == NULL || output == NULL || length == NULL) return 0;
    if (!cg_protocol_string_encode(name, encoded_name, sizeof(encoded_name)) ||
        !cg_protocol_string_encode(password, encoded_password, sizeof(encoded_password)) ||
        !cg_protocol_integer_encode(number, encoded_number, sizeof(encoded_number))) return 0;
    size = snprintf(packet, sizeof(packet), "ACServerLogin %s %s %s \n",
                        encoded_name, encoded_password, encoded_number);
    if (size < 0 || (size_t)size >= sizeof(packet) || (size_t)size >= capacity) return 0;
    memcpy(output, packet, (size_t)size + 1);
    *length = (size_t)size;
    return 1;
}

static int encode_database_record(const char *key, char *encoded, size_t capacity)
{
    char record[1024];
    size_t input = 0;
    size_t used = 0;
    size_t key_length;
    key_length = strlen(key);
    if (key_length >= sizeof(record) / 2) return 0;
    while (input < key_length) {
        unsigned char value = (unsigned char)key[input++];

        if (value >= 0x80) {
            if (input == key_length) return 0;
            record[used++] = (char)value;
            record[used++] = key[input++];
        } else if (value == '\n' || value == ',' || value == '|' || value == '\\') {
            record[used++] = '\\';
            record[used++] = value == '\n' ? 'n' : value == ',' ? 'c' : value == '|' ? 'z' : 'y';
        } else record[used++] = (char)value;
    }
    record[used] = '\0';
    return cg_protocol_string_encode(record, encoded, capacity);
}

static int encode_database_key(const char *cdkey, int32_t registration,
                                char *encoded, size_t capacity)
{
    char key[512];
    int written;

    if (cdkey == NULL) return 0;
    written = snprintf(key, sizeof(key), "%s#%d", cdkey, (int)registration);
    return written >= 0 && (size_t)written < sizeof(key) && encode_database_record(key, encoded, capacity);
}

int cg_login_protocol_gold_update(const char *cdkey, int32_t registration, int32_t gold,
                                    int32_t level, const char *job, const char *name,
                                    int32_t serial, int32_t object,
                                    char *output, size_t capacity, size_t *length)
{
    char key[2049];
    char record[512];
    char escaped[1024];
    char encoded[2049];
    char gold_text[8];
    char serial_text[8];
    char object_text[8];
    char packet[4096];
    size_t position = 0;
    size_t used = 0;
    int written;

    if (cdkey == NULL || job == NULL || name == NULL || output == NULL || length == NULL ||
        strlen(cdkey) >= 32 || strlen(job) >= 64 || strlen(name) >= 32 ||
        !encode_database_key(cdkey, registration, key, sizeof(key)) ||
        !cg_protocol_integer_encode(gold < 0 ? 0 : gold, gold_text, sizeof(gold_text)) ||
        !cg_protocol_integer_encode(serial, serial_text, sizeof(serial_text)) ||
        !cg_protocol_integer_encode(object, object_text, sizeof(object_text))) return 0;
    written = snprintf(record, sizeof(record), "%d|%s|%s", (int)level, job, name);
    if (written < 0) return 0;
    while (record[position] != '\0') {
        unsigned char value = (unsigned char)record[position++];

        if (value >= 0x80) {
            if (record[position] == '\0') return 0;
            escaped[used++] = (char)value;
            escaped[used++] = record[position++];
        } else if (value == '\n' || value == ',' || value == '|' || value == '\\') {
            escaped[used++] = '\\';
            escaped[used++] = value == '\n' ? 'n' : value == ',' ? 'c' : value == '|' ? 'z' : 'y';
        } else escaped[used++] = (char)value;
    }
    escaped[used] = '\0';
    if (!cg_protocol_string_encode(escaped, encoded, sizeof(encoded))) return 0;
    written = snprintf(packet, sizeof(packet), "DBUpdateEntryInt db_gold %s %s %s %s %s \n",
                        key, gold_text, encoded, serial_text, object_text);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_login_protocol_duel_update(const char *cdkey, int32_t registration, int32_t score,
                                    int32_t level, const char *name, int32_t serial, int32_t object,
                                    char *output, size_t capacity, size_t *length)
{
    char key[128];
    char record[48];
    char encoded[192];
    char score_text[8];
    char serial_text[8];
    char object_text[8];
    char packet[384];
    int written;

    if (cdkey == NULL || name == NULL || output == NULL || length == NULL ||
        strlen(cdkey) >= 32 || strlen(name) >= 32 ||
        !encode_database_key(cdkey, registration, key, sizeof(key)) ||
        !cg_protocol_integer_encode(score < 0 ? 0 : score, score_text, sizeof(score_text)) ||
        !cg_protocol_integer_encode(serial, serial_text, sizeof(serial_text)) ||
        !cg_protocol_integer_encode(object, object_text, sizeof(object_text))) return 0;
    written = snprintf(record, sizeof(record), "%d|%s", (int)level, name);
    if (written < 0 || (size_t)written >= sizeof(record) ||
        !encode_database_record(record, encoded, sizeof(encoded))) return 0;
    written = snprintf(packet, sizeof(packet), "DBUpdateEntryInt db_duel %s %s %s %s %s \n",
                        key, score_text, encoded, serial_text, object_text);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_login_protocol_broadcast_query(const char *cdkey, int32_t registration, int guild,
                                        char *output, size_t capacity, size_t *length)
{
    char encoded[2049];
    char packet[2112];
    int written;

    if (output == NULL || length == NULL ||
        !encode_database_key(cdkey, registration, encoded, sizeof(encoded))) return 0;
    written = snprintf(packet, sizeof(packet), "DBGetEntryString %s %s 0 0 \n",
                        guild ? "db_guild" : "db_addressbook", encoded);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_login_protocol_guild_global_id(int32_t server_number, int32_t guild_id, int32_t *result)
{
    if (result == NULL || server_number < 0 || guild_id < 0 || guild_id >= 1000000) return 0;
    int64_t value = (int64_t)server_number * 1000000 + guild_id;
    if (value > INT32_MAX) return 0;
    *result = (int32_t)value;
    return 1;
}

int cg_login_protocol_guild_title(const cg_guild *guild, int title, int32_t server_number,
                                char *output, size_t capacity, size_t *length)
{
    char command[64];
    char key[2049];
    char record[128];
    char escaped[256];
    char encoded[513];
    char number[8];
    char packet[4096];
    int32_t global_id;
    size_t input = 0;
    size_t used = 0;
    int written;

    if (guild == NULL || title < 0 || title >= 32 || output == NULL || length == NULL ||
        memchr(guild->titles[title], '\0', sizeof(guild->titles[title])) == NULL) return 0;
    if (!cg_login_protocol_guild_global_id(server_number, guild->id, &global_id)) return 0;
    written = snprintf(command, sizeof(command), "GuildTitleName_%d", title);
    if (written < 0 || (size_t)written >= sizeof(command) ||
        !encode_database_key(command, global_id, key, sizeof(key)) ||
        !cg_protocol_integer_encode(global_id, number, sizeof(number))) return 0;
    written = snprintf(record, sizeof(record), "%d|%d|%s|%d", (int)guild->last_access,
                        title, guild->titles[title], (int)guild->permissions[title]);
    if (written < 0 || (size_t)written >= sizeof(record)) return 0;
    while (record[input] != '\0') {
        unsigned char value = (unsigned char)record[input++];

        if (value >= 0x80) {
            if (record[input] == '\0') return 0;
            escaped[used++] = (char)value;
            escaped[used++] = record[input++];
        } else if (value == '\n' || value == ',' || value == '|' || value == '\\') {
            escaped[used++] = '\\';
            escaped[used++] = value == '\n' ? 'n' : value == ',' ? 'c' : value == '|' ? 'z' : 'y';
        } else escaped[used++] = (char)value;
    }
    escaped[used] = '\0';
    if (!cg_protocol_string_encode(escaped, encoded, sizeof(encoded))) return 0;
    written = snprintf(packet, sizeof(packet),
        "DBUpdateEntryString db_guild %s %s 0 0 \nBroadcast %s %s guild 1 \n", key, encoded, command, number);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_login_protocol_guild_event(const cg_guild *guild, int event, int32_t sequence, int32_t server_number,
                                char *output, size_t capacity, size_t *length)
{
    const char *name;
    char command[64];
    char key[2049];
    char record[64];
    char encoded[129];
    char number[8];
    char packet[2304];
    int32_t global_id;
    int written;

    if (guild == NULL || output == NULL || length == NULL) return 0;
    if (event == 1) name = "GuildDessolution";
    else if (event == 9) name = "GuildGetOutMember";
    else if (event == 10) name = "GuildDeleteMember";
    else return 0;
    if (!cg_login_protocol_guild_global_id(server_number, guild->id, &global_id)) return 0;
    written = snprintf(command, sizeof(command), "%s_%d", name, (int)sequence);
    if (written < 0 || (size_t)written >= sizeof(command) ||
        !encode_database_key(command, global_id, key, sizeof(key)) ||
        !cg_protocol_integer_encode(global_id, number, sizeof(number))) return 0;
    written = event == 1 ? snprintf(record, sizeof(record), "%d", (int)guild->last_access) :
                snprintf(record, sizeof(record), "%d\\z%d", (int)guild->last_access, (int)sequence);
    if (written < 0 || (size_t)written >= sizeof(record) ||
        !cg_protocol_string_encode(record, encoded, sizeof(encoded))) return 0;
    written = snprintf(packet, sizeof(packet),
        "DBUpdateEntryString db_guild %s %s 0 0 \nBroadcast %s %s guild 1 \n", key, encoded, command, number);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

static int guild_info_record(const cg_guild *guild, int32_t server_number, int organization,
                                char *output, size_t capacity, size_t *length)
{
    char key[2049];
    char record[128];
    char escaped[256];
    char encoded[513];
    char number[8];
    char packet[4096];
    int32_t global_id;
    size_t input = 0;
    size_t used = 0;
    int written;

    if (guild == NULL || output == NULL || length == NULL ||
        memchr(guild->name, '\0', sizeof(guild->name)) == NULL ||
        memchr(guild->room_name, '\0', sizeof(guild->room_name)) == NULL) return 0;
    if (!cg_login_protocol_guild_global_id(server_number, guild->id, &global_id)) return 0;
    const char *command = organization ? "GuildOrganization_0" : "GuildInfo_0";
    if (!encode_database_key(command, global_id, key, sizeof(key)) ||
        !cg_protocol_integer_encode(global_id, number, sizeof(number))) return 0;
    if (organization)
        written = snprintf(record, sizeof(record), "%d|%.32s|%d|%d|%d|%d", (int)guild->last_access,
                           guild->cdkey, (int)guild->registration, (int)guild->server_number,
                           (int)guild->create_time, (int)guild->floor);
    else written = snprintf(record, sizeof(record), "%d|%s|%s|%d", (int)guild->last_access,
                        guild->name, guild->room_name, (int)guild->floor);
    if (written < 0 || (size_t)written >= sizeof(record)) return 0;
    while (record[input] != '\0') {
        unsigned char value = (unsigned char)record[input++];

        if (value >= 0x80) {
            if (record[input] == '\0') return 0;
            escaped[used++] = (char)value;
            escaped[used++] = record[input++];
        } else if (value == '\n' || value == ',' || value == '|' || value == '\\') {
            escaped[used++] = '\\';
            escaped[used++] = value == '\n' ? 'n' : value == ',' ? 'c' : value == '|' ? 'z' : 'y';
        } else escaped[used++] = (char)value;
    }
    escaped[used] = '\0';
    if (!cg_protocol_string_encode(escaped, encoded, sizeof(encoded))) return 0;
    written = snprintf(packet, sizeof(packet),
        "DBUpdateEntryString db_guild %s %s 0 0 \nBroadcast %s %s guild 1 \n", key, encoded, command, number);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_login_protocol_guild_info(const cg_guild *guild, int32_t server_number,
                                char *output, size_t capacity, size_t *length)
{
    return guild_info_record(guild, server_number, 0, output, capacity, length);
}

int cg_login_protocol_guild_organization(const cg_guild *guild, int32_t server_number,
                                        char *output, size_t capacity, size_t *length)
{
    return guild_info_record(guild, server_number, 1, output, capacity, length);
}

int cg_login_protocol_guild_member_addressbook(const cg_guild_member *member,
                                                char *output, size_t capacity, size_t *length)
{
    char key[2049];
    char record[128];
    char encoded[257];
    char packet[2400];
    int written;

    if (member == NULL || output == NULL || length == NULL ||
        memchr(member->cdkey, '\0', sizeof(member->cdkey)) == NULL ||
        memchr(member->own_title, '\0', sizeof(member->own_title)) == NULL ||
        !encode_database_key(member->cdkey, member->registration, key, sizeof(key))) return 0;
    written = snprintf(record, sizeof(record), "%d|%d|%s|%d|%d|", (int)member->online_server,
                        (int)member->level, member->own_title, (int)member->image, (int)member->guild_id);
    if (written < 0 || (size_t)written >= sizeof(record) ||
        !cg_protocol_string_encode(record, encoded, sizeof(encoded))) return 0;
    written = snprintf(packet, sizeof(packet), "DBUpdateEntryString db_addressbook %s %s 0 0 \n", key, encoded);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_login_protocol_guild_member_presence(const cg_guild *guild, const cg_guild_member *member,
                                            int32_t server_number, char *output, size_t capacity, size_t *length)
{
    return cg_login_protocol_guild_member_parameters(guild, member, 0x60, server_number, output, capacity, length);
}

static int guild_member_event(const cg_guild *guild, const cg_guild_member *member,
                                int added, int addressbook_update, uint32_t mask, int32_t sequence, int32_t server_number,
                                char *output, size_t capacity, size_t *length)
{
    char command[64];
    char guild_key[2049];
    char member_key[2049];
    char record[1024];
    char escaped[2048];
    char encoded[4097];
    char addressbook[257];
    char changes[512];
    char number[8];
    char packet[8192];
    int32_t global_id;
    size_t position = 0;
    size_t used = 0;
    int written;

    if (guild == NULL || member == NULL || output == NULL || length == NULL ||
        memchr(member->cdkey, '\0', sizeof(member->cdkey)) == NULL ||
        memchr(member->own_title, '\0', sizeof(member->own_title)) == NULL) return 0;
    if (!cg_login_protocol_guild_global_id(server_number, guild->id, &global_id)) return 0;
    written = snprintf(command, sizeof(command), "%s_%d", added ? "GuildAddMember" : "GuildUpdateMember", (int)sequence);
    if (written < 0 || (size_t)written >= sizeof(command) ||
        !encode_database_key(command, global_id, guild_key, sizeof(guild_key)) ||
        !encode_database_key(member->cdkey, member->registration, member_key, sizeof(member_key)) ||
        !cg_protocol_integer_encode(global_id, number, sizeof(number))) return 0;
    written = snprintf(record, sizeof(record), "%d|%d|%s|%d|%d|", (int)member->online_server,
                        (int)member->level, member->own_title, (int)member->image, (int)member->guild_id);
    if (written < 0 || (size_t)written >= sizeof(record) ||
        !cg_protocol_string_encode(record, addressbook, sizeof(addressbook))) return 0;
    {
        const char *texts[2] = {member->name, member->own_title};
        int32_t integers[5] = {member->sequence, member->title_id, member->level, member->online_server, member->image};
        size_t offset;
        size_t field;

        written = snprintf(changes, sizeof(changes), "%u", (unsigned)mask);
        if (written < 0 || (size_t)written >= sizeof(changes)) return 0;
        offset = (size_t)written;
        for (field = 0; field < 7; ++field) {
            if ((mask & (1u << field)) == 0) continue;
            if (field < 2) {
                size_t input = 0;

                if (memchr(texts[field], '\0', 32) == NULL) return 0;
                changes[offset++] = '|';
                while (texts[field][input] != '\0') {
                    unsigned char value = (unsigned char)texts[field][input++];

                    if (value >= 0x80) {
                        if (texts[field][input] == '\0') return 0;
                        changes[offset++] = (char)value;
                        changes[offset++] = texts[field][input++];
                    } else if (value == '\n' || value == ',' || value == '|' || value == '\\') {
                        changes[offset++] = '\\';
                        changes[offset++] = value == '\n' ? 'n' : value == ',' ? 'c' : value == '|' ? 'z' : 'y';
                    } else changes[offset++] = (char)value;
                }
                changes[offset] = '\0';
            } else {
                written = snprintf(changes + offset, sizeof(changes) - offset, "|%d", (int)integers[field - 2]);
                if (written < 0 || (size_t)written >= sizeof(changes) - offset) return 0;
                offset += (size_t)written;
            }
        }
    }
    written = snprintf(record, sizeof(record), "%d|%s|%d|%s", (int)guild->last_access,
                        member->cdkey, (int)member->registration, changes);
    if (written < 0 || (size_t)written >= sizeof(record)) return 0;
    while (record[position] != '\0') {
        unsigned char value = (unsigned char)record[position++];

        if (value >= 0x80) {
            if (record[position] == '\0') return 0;
            escaped[used++] = (char)value;
            escaped[used++] = record[position++];
        } else if (value == '\n' || value == ',' || value == '|' || value == '\\') {
            escaped[used++] = '\\';
            escaped[used++] = value == '\n' ? 'n' : value == ',' ? 'c' : value == '|' ? 'z' : 'y';
        } else escaped[used++] = (char)value;
    }
    escaped[used] = '\0';
    if (!cg_protocol_string_encode(escaped, encoded, sizeof(encoded))) return 0;
    if (addressbook_update) {
        written = snprintf(packet, sizeof(packet),
            "DBUpdateEntryString db_guild %s %s 0 0 \n"
            "Broadcast %s %s guild 1 \n"
            "DBUpdateEntryString db_addressbook %s %s 0 0 \n",
            guild_key, encoded, command, number, member_key, addressbook);
    } else {
        written = snprintf(packet, sizeof(packet),
            "DBUpdateEntryString db_guild %s %s 0 0 \nBroadcast %s %s guild 1 \n",
            guild_key, encoded, command, number);
    }
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_login_protocol_guild_member_parameters(const cg_guild *guild, const cg_guild_member *member,
                                            uint32_t mask, int32_t server_number,
                                            char *output, size_t capacity, size_t *length)
{
    return guild_member_event(guild, member, 0, 1, mask, member == NULL ? 0 : member->sequence,
                                server_number, output, capacity, length);
}

int cg_login_protocol_guild_member_event(const cg_guild *guild, const cg_guild_member *member,
                                        int added, uint32_t mask, int32_t sequence, int32_t server_number,
                                        char *output, size_t capacity, size_t *length)
{
    return guild_member_event(guild, member, added, 0, mask, sequence, server_number, output, capacity, length);
}

int cg_login_protocol_addressbook_update(const char *cdkey, int32_t registration,
                                            int32_t server_number, int32_t level, const char *own_title,
                                            int32_t face_image, int32_t guild_id, int32_t serial,
                                            char *output, size_t capacity, size_t *length)
{
    char key[2049];
    char account[65];
    char registration_text[8];
    char serial_text[8];
    char record[128];
    char encoded[257];
    char packet[4096];
    int written;

    if (cdkey == NULL || own_title == NULL || output == NULL || length == NULL ||
        strlen(cdkey) >= 32 || strlen(own_title) >= 32 ||
        !encode_database_key(cdkey, registration, key, sizeof(key)) ||
        !cg_protocol_string_encode(cdkey, account, sizeof(account)) ||
        !cg_protocol_integer_encode(registration, registration_text, sizeof(registration_text)) ||
        !cg_protocol_integer_encode(serial, serial_text, sizeof(serial_text))) return 0;
    written = snprintf(record, sizeof(record), "%d|%d|%s|%d|%d|", (int)server_number,
                        (int)level, own_title, (int)face_image, (int)guild_id);
    if (written < 0 || (size_t)written >= sizeof(record) ||
        !cg_protocol_string_encode(record, encoded, sizeof(encoded))) return 0;
    written = snprintf(packet, sizeof(packet),
        "DBUpdateEntryString db_addressbook %s %s %s 0 \n"
        "Broadcast %s %s param 0 \n",
        key, encoded, serial_text, account, registration_text);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

static int character_cleanup_notifications(const char *cdkey, int32_t registration, int32_t serial, int deleted,
                                            char *output, size_t capacity, size_t *length)
{
    char key[2049];
    char account[65];
    char registration_text[8];
    char serial_text[8];
    char packet[8192];
    int written;

    if (output == NULL || length == NULL ||
        !encode_database_key(cdkey, registration, key, sizeof(key)) ||
        !cg_protocol_string_encode(cdkey, account, sizeof(account)) ||
        !cg_protocol_integer_encode(registration, registration_text, sizeof(registration_text)) ||
        !cg_protocol_integer_encode(serial, serial_text, sizeof(serial_text))) return 0;
    written = snprintf(packet, sizeof(packet),
        "DBDeleteEntryString db_addressbook %s %s 0 \n"
        "DBDeleteEntryInt db_duel %s %s 0 \n"
        "DBDeleteEntryInt db_gold %s %s 0 \n",
        key, serial_text, key, serial_text, key, serial_text);
    if (deleted && written >= 0 && (size_t)written < sizeof(packet)) {
        int extra = snprintf(packet + written, sizeof(packet) - (size_t)written,
                             "Broadcast %s %s chardelete 1 \n", account, registration_text);
        if (extra < 0) return 0;
        written += extra;
    }
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_login_protocol_delete_notifications(const char *cdkey, int32_t registration, int32_t serial,
                                            char *output, size_t capacity, size_t *length)
{
    return character_cleanup_notifications(cdkey, registration, serial, 1, output, capacity, length);
}

int cg_login_protocol_move_notifications(const char *cdkey, int32_t registration, int32_t serial,
                                            char *output, size_t capacity, size_t *length)
{
    return character_cleanup_notifications(cdkey, registration, serial, 0, output, capacity, length);
}

int cg_login_protocol_message(const char *sender, int32_t sender_registration,
                                const char *destination, int32_t destination_registration,
                                const char *payload, int32_t flags, int32_t sender_server, int32_t destination_server,
                                char *output, size_t capacity, size_t *length)
{
    const int32_t values[5] = {sender_registration, destination_registration, flags, sender_server, destination_server};
    char numbers[5][8];
    char sender_text[513];
    char destination_text[65];
    char encoded[4097];
    char packet[4800];
    size_t i;
    int written;

    if (sender == NULL || destination == NULL || payload == NULL || output == NULL || length == NULL ||
        strlen(sender) >= 256 || strlen(destination) >= 32 || strlen(payload) >= 2048 ||
        !cg_protocol_string_encode(sender, sender_text, sizeof(sender_text)) ||
        !cg_protocol_string_encode(destination, destination_text, sizeof(destination_text)) ||
        !cg_protocol_string_encode(payload, encoded, sizeof(encoded))) return 0;
    for (i = 0; i < 5; ++i) {
        if (!cg_protocol_integer_encode(values[i], numbers[i], sizeof(numbers[i]))) return 0;
    }
    written = snprintf(packet, sizeof(packet), "Message %s %s %s %s %s %s %s %s \n",
                        sender_text, numbers[0], destination_text, numbers[1], encoded, numbers[2], numbers[3], numbers[4]);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}

int cg_login_protocol_message_ack(const char *destination, int32_t registration, int32_t sequence,
                                    char *output, size_t capacity, size_t *length)
{
    char registration_text[8];
    char sequence_text[8];
    char *encoded;
    char *packet;
    size_t input_length;
    size_t packet_capacity;
    int written;
    int result = 0;

    if (destination == NULL || output == NULL || length == NULL) return 0;
    input_length = strlen(destination);
    if (input_length > (SIZE_MAX - 64) / 2 ||
        !cg_protocol_integer_encode(registration, registration_text, sizeof(registration_text)) ||
        !cg_protocol_integer_encode(sequence, sequence_text, sizeof(sequence_text))) return 0;
    packet_capacity = input_length * 2 + 64;
    encoded = malloc(input_length * 2 + 1);
    packet = malloc(packet_capacity);
    if (encoded == NULL || packet == NULL) goto done;
    if (!cg_protocol_string_encode(destination, encoded, input_length * 2 + 1)) goto done;
    written = snprintf(packet, packet_capacity, "MessageAck %s %s successful %s \n",
                        encoded, registration_text, sequence_text);
    if (written < 0 || (size_t)written >= packet_capacity || (size_t)written >= capacity) goto done;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    result = 1;

done:
    free(encoded);
    free(packet);
    return result;
}

static int encode_status_reply(const char *header, const char *status, const char *number,
                                const char *message,
                                char *output, size_t capacity, size_t *length)
{
    char encoded_status[129];
    char *encoded_message;
    size_t header_length = strlen(header);
    size_t input_length;
    size_t status_length;
    size_t number_length = number == NULL ? 0 : strlen(number);
    size_t number_width = number == NULL ? 0 : number_length + 1;
    size_t message_length;
    size_t needed;
    size_t position;

    if (status == NULL || message == NULL || output == NULL || length == NULL) return 0;
    if (!cg_protocol_string_encode(status, encoded_status, sizeof(encoded_status))) return 0;
    input_length = strlen(message);
    if (input_length > (SIZE_MAX - 1) / 2) return 0;
    encoded_message = malloc(input_length * 2 + 1);
    if (encoded_message == NULL) return 0;
    if (!cg_protocol_string_encode(message, encoded_message, input_length * 2 + 1)) {
        free(encoded_message);
        return 0;
    }
    status_length = strlen(encoded_status);
    message_length = strlen(encoded_message);
    if (message_length > SIZE_MAX - status_length - header_length - 4 - number_width) {
        free(encoded_message);
        return 0;
    }
    needed = header_length + 4 + status_length + number_width + message_length;
    if (needed >= capacity) {
        free(encoded_message);
        return 0;
    }
    memcpy(output, header, header_length);
    output[header_length] = ' ';
    memcpy(output + header_length + 1, encoded_status, status_length);
    output[header_length + 1 + status_length] = ' ';
    position = header_length + 2 + status_length;
    if (number != NULL) {
        memcpy(output + position, number, number_length);
        position += number_length;
        output[position++] = ' ';
    }
    memcpy(output + position, encoded_message, message_length);
    output[position + message_length] = ' ';
    output[position + message_length + 1] = '\n';
    output[needed] = '\0';
    *length = needed;
    free(encoded_message);
    return 1;
}

int cg_login_protocol_select_reply(const char *status, const char *message,
                                    char *output, size_t capacity, size_t *length)
{
    return encode_status_reply("hPUd", status, NULL, message, output, capacity, length);
}

int cg_login_protocol_logout_reply(const char *status, const char *message,
                                    char *output, size_t capacity, size_t *length)
{
    return encode_status_reply("HMNy", status, NULL, message, output, capacity, length);
}

int cg_login_protocol_delete_reply(const char *status, const char *message,
                                    char *output, size_t capacity, size_t *length)
{
    return encode_status_reply("oy", status, NULL, message, output, capacity, length);
}

int cg_login_protocol_create_reply(const char *status, int32_t registration, const char *message,
                                    char *output, size_t capacity, size_t *length)
{
    char number[8];

    if (!cg_protocol_integer_encode(registration, number, sizeof(number))) return 0;
    return encode_status_reply("DZ", status, number, message, output, capacity, length);
}

int cg_login_protocol_message_flush(const char *cdkey, int32_t registration,
                                    char *output, size_t capacity, size_t *length)
{
    char account[65];
    char number[8];
    char packet[96];
    int written;

    if (cdkey == NULL || strlen(cdkey) >= 32 || output == NULL || length == NULL ||
        !cg_protocol_string_encode(cdkey, account, sizeof(account)) ||
        !cg_protocol_integer_encode(registration, number, sizeof(number))) return 0;
    written = snprintf(packet, sizeof(packet), "MessageFlush %s %s \n", account, number);
    if (written < 0 || (size_t)written >= sizeof(packet) || (size_t)written >= capacity) return 0;
    memcpy(output, packet, (size_t)written + 1);
    *length = (size_t)written;
    return 1;
}
