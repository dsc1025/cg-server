#ifndef CG_LOGIN_SESSION_H
#define CG_LOGIN_SESSION_H

#include <stdint.h>

typedef struct {
    int32_t registration;
    int32_t options[2];
} cg_login_selection;

typedef struct {
    int active;
    int closing;
    int connection_type;
    int phase;
    int authorized;
    int block_code;
    int trial;
    int32_t client_timing_value;
    uint32_t client_timing_seconds;
    uint32_t client_timing_microseconds;
    uint32_t gather_seconds;
    uint32_t gather_microseconds;
    int32_t serial;
    int busy;
    int client_kind;
    int delete_enabled;
    /* Borrowed configuration text. */
    const char *delete_message;
    char cdkey[32];
    char account[42];
    char password[16];
    char client_info[42];
    char auth_info[128];
    cg_login_selection selection;
} cg_login_session;

typedef struct {
    int code;
    const char *message;
} cg_login_reply;

enum { CG_LOGIN_AUTH_VERSION_ERROR = -2 };

void cg_login_session_init(cg_login_session *session, int32_t serial);
int cg_login_session_auth_begin(cg_login_session *session, const char *account,
                                const char *password, const char *cdkey,
                                const char *client_info, cg_login_reply *reply);
int cg_login_session_auth_complete(cg_login_session *session, int32_t serial,
                                    int result, int block_code, cg_login_reply *reply);
int cg_login_session_list_begin(cg_login_session *session, cg_login_reply *reply);
int cg_login_session_list_complete(cg_login_session *session, int current_slot,
                                    int request_slot, int32_t serial, int success,
                                    const char *message, cg_login_reply *reply);
int cg_login_session_select_begin(cg_login_session *session, cg_login_reply *reply);
int cg_login_session_delete_begin(cg_login_session *session, cg_login_reply *reply);

#endif
