#ifndef CG_LOGIN_PROTOCOL_H
#define CG_LOGIN_PROTOCOL_H

#include "login_session.h"
#include "guild_runtime.h"
#include "character_creation.h"

#include <stddef.h>

typedef enum {
    CG_LOGIN_PACKET_INVALID = -2,
    CG_LOGIN_PACKET_UNKNOWN = -1,
    CG_LOGIN_PACKET_IGNORED = 0,
    CG_LOGIN_PACKET_AUTH_REQUEST = 1,
    CG_LOGIN_PACKET_LIST_REQUEST = 2,
    CG_LOGIN_PACKET_AUTH_REPLY = 3,
    CG_LOGIN_PACKET_LIST_REPLY = 4,
    CG_LOGIN_PACKET_SELECT_REQUEST = 5,
    CG_LOGIN_PACKET_SELECT_REPLY = 6,
    CG_LOGIN_PACKET_DELETE_REQUEST = 7,
    CG_LOGIN_PACKET_DELETE_REPLY = 8,
    CG_LOGIN_PACKET_CLIENT_TIMING = 9,
    CG_LOGIN_PACKET_ECHO_REPLY = 10,
    CG_LOGIN_PACKET_UPGRADE_REJECTED = 11
} cg_login_packet_result;

cg_login_packet_result cg_login_protocol_receive(cg_login_session *session,
                                                char *packet, cg_login_reply *reply);
/* Returns 1 for WA, -1 for another header, 0 for invalid input; does not modify packet. */
int cg_login_protocol_logout_decode(const char *packet);
/* Returns 1 for valid arguments, 0 for rejected options, -1 for another header, -2 for decoding failure. */
int cg_login_protocol_creation_decode(char *packet, cg_character_creation *out,
                                        const char **message);

int cg_login_protocol_auth_reply(const cg_login_reply *reply, char *output,
                                    size_t capacity, size_t *length);
int cg_login_protocol_list_reply(const cg_login_reply *reply, char *output,
                                    size_t capacity, size_t *length);
int cg_login_protocol_trial(int trial, char *output, size_t capacity, size_t *length);
int cg_login_protocol_echo_reply(const char *text, char *output, size_t capacity, size_t *length);
int cg_login_protocol_lock_check(const char *server, const char *cdkey,
                                char *output, size_t capacity, size_t *length);
int cg_login_protocol_server_login(const char *name, const char *password, int number,
                                    char *output, size_t capacity, size_t *length);
int cg_login_protocol_message_flush(const char *cdkey, int32_t registration,
                                    char *output, size_t capacity, size_t *length);
int cg_login_protocol_broadcast_query(const char *cdkey, int32_t registration, int guild,
                                        char *output, size_t capacity, size_t *length);
int cg_login_protocol_guild_title(const cg_guild *guild, int title, int32_t server_number,
                                char *output, size_t capacity, size_t *length);
int cg_login_protocol_guild_global_id(int32_t server_number, int32_t guild_id, int32_t *result);
int cg_login_protocol_guild_event(const cg_guild *guild, int event, int32_t sequence, int32_t server_number,
                                char *output, size_t capacity, size_t *length);
int cg_login_protocol_guild_info(const cg_guild *guild, int32_t server_number,
                                char *output, size_t capacity, size_t *length);
int cg_login_protocol_guild_organization(const cg_guild *guild, int32_t server_number,
                                        char *output, size_t capacity, size_t *length);
int cg_login_protocol_guild_member_event(const cg_guild *guild, const cg_guild_member *member,
                                        int added, uint32_t mask, int32_t sequence, int32_t server_number,
                                        char *output, size_t capacity, size_t *length);
int cg_login_protocol_guild_member_parameters(const cg_guild *guild, const cg_guild_member *member,
                                            uint32_t mask, int32_t server_number,
                                            char *output, size_t capacity, size_t *length);
int cg_login_protocol_guild_member_addressbook(const cg_guild_member *member,
                                                char *output, size_t capacity, size_t *length);
int cg_login_protocol_guild_member_presence(const cg_guild *guild, const cg_guild_member *member,
                                            int32_t server_number, char *output, size_t capacity, size_t *length);
int cg_login_protocol_addressbook_update(const char *cdkey, int32_t registration,
                                            int32_t server_number, int32_t level, const char *own_title,
                                            int32_t face_image, int32_t guild_id, int32_t serial,
                                            char *output, size_t capacity, size_t *length);
int cg_login_protocol_gold_update(const char *cdkey, int32_t registration, int32_t gold,
                                    int32_t level, const char *job, const char *name,
                                    int32_t serial, int32_t object,
                                    char *output, size_t capacity, size_t *length);
int cg_login_protocol_duel_update(const char *cdkey, int32_t registration, int32_t score,
                                    int32_t level, const char *name, int32_t serial, int32_t object,
                                    char *output, size_t capacity, size_t *length);
int cg_login_protocol_delete_notifications(const char *cdkey, int32_t registration, int32_t serial,
                                            char *output, size_t capacity, size_t *length);
int cg_login_protocol_move_notifications(const char *cdkey, int32_t registration, int32_t serial,
                                            char *output, size_t capacity, size_t *length);
int cg_login_protocol_message(const char *sender, int32_t sender_registration,
                                const char *destination, int32_t destination_registration,
                                const char *payload, int32_t flags, int32_t sender_server, int32_t destination_server,
                                char *output, size_t capacity, size_t *length);
int cg_login_protocol_message_ack(const char *destination, int32_t registration, int32_t sequence,
                                    char *output, size_t capacity, size_t *length);
int cg_login_protocol_select_reply(const char *status, const char *message,
                                    char *output, size_t capacity, size_t *length);
int cg_login_protocol_logout_reply(const char *status, const char *message,
                                    char *output, size_t capacity, size_t *length);
int cg_login_protocol_delete_reply(const char *status, const char *message,
                                    char *output, size_t capacity, size_t *length);
int cg_login_protocol_create_reply(const char *status, int32_t registration, const char *message,
                                    char *output, size_t capacity, size_t *length);

#endif
