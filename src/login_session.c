#include "login_session.h"
#include "utf8.h"

#include <stddef.h>
#include <string.h>

void cg_login_session_init(cg_login_session *session, int32_t serial)
{
    if (session == NULL) return;
    memset(session, 0, sizeof(*session));
    session->active = 1;
    session->serial = serial;
    session->delete_enabled = 1;
}

static void copy_text(char *output, size_t capacity, const char *text, size_t length)
{
    size_t position = 0;

    while (position < length && position < capacity - 1) {
        size_t width = cg_utf8_width(text[position]);

        if (width == 0 || width > length - position || width > capacity - 1 - position) break;
        position += width;
    }
    memcpy(output, text, position);
    output[position] = '\0';
}

static void copy_token(char *output, size_t capacity, const char *text)
{
    while (*text == ' ') ++text;
    copy_text(output, capacity, text, strcspn(text, " "));
}

int cg_login_session_auth_begin(cg_login_session *session, const char *account,
                                const char *password, const char *cdkey,
                                const char *client_info, cg_login_reply *reply)
{
    if (session == NULL || account == NULL || password == NULL || cdkey == NULL ||
        client_info == NULL || reply == NULL) return 0;
    session->client_kind = 0;
    if (strcmp(client_info, "1.0-3.7") == 0) {
        session->client_kind = 1;
    } else {
        if (strcmp(account, "9a5df018ea7decf81da8956efabf6893") == 0) {
            session->client_kind = 2;
        }
        copy_text(session->client_info, sizeof(session->client_info), client_info, strlen(client_info));
    }
    if (session->busy) {
        reply->code = 9;
        reply->message = "busy";
        return 0;
    }
    if (session->cdkey[0] != '\0') return 0;
    copy_token(session->cdkey, sizeof(session->cdkey), cdkey);
    copy_token(session->password, sizeof(session->password), password);
    copy_token(session->account, sizeof(session->account), account);
    session->connection_type = 2;
    copy_text(session->auth_info, sizeof(session->auth_info), client_info, strlen(client_info));
    reply->code = 0;
    reply->message = "";
    return 1;
}

int cg_login_session_auth_complete(cg_login_session *session, int32_t serial,
                                    int result, int block_code, cg_login_reply *reply)
{
    if (session == NULL || reply == NULL || serial < 0 || !session->active ||
        session->closing || session->serial != serial) return 0;
    if (result == 0) {
        session->authorized = 1;
        reply->message = "";
    } else {
        reply->message = "faild";
    }
    if (block_code < 0) {
        session->block_code = 0;
    } else {
        session->block_code = block_code;
        reply->message = "block";
    }
    if (result == CG_LOGIN_AUTH_VERSION_ERROR) reply->code = 1;
    else if (result >= 1 && result <= 3) reply->code = 3;
    else if (result == 0 || result == 4 || result == 6) reply->code = result;
    else reply->code = 9;
    return 1;
}

int cg_login_session_list_begin(cg_login_session *session, cg_login_reply *reply)
{
    if (session == NULL || reply == NULL || session->connection_type != 2) return 0;
    if (session->phase != 0) {
        reply->code = 1;
        reply->message = "Already Logged in\n";
        return 0;
    }
    if (!session->authorized) {
        reply->code = 2;
        reply->message = "authorization required\n";
        return 0;
    }
    session->phase = 7;
    reply->code = 0;
    reply->message = "";
    return 1;
}

int cg_login_session_list_complete(cg_login_session *session, int current_slot,
                                    int request_slot, int32_t serial, int success,
                                    const char *message, cg_login_reply *reply)
{
    if (session == NULL || message == NULL || reply == NULL || serial < 0 ||
        !session->active || session->closing || session->serial != serial ||
        current_slot != request_slot) return 0;
    if (success) {
        reply->code = 0;
        reply->message = message;
        session->phase = 0;
        return 1;
    }
    if (strncmp(message, "locked", 6) == 0) {
        reply->code = 1;
        reply->message = "locked";
        return 1;
    }
    return 0;
}

int cg_login_session_select_begin(cg_login_session *session, cg_login_reply *reply)
{
    if (session == NULL || reply == NULL || session->connection_type != 2) return 0;
    if (!session->authorized) {
        reply->message = "authorization required\n";
        return 0;
    }
    if (session->phase != 0) {
        reply->message = "Already Logged in\n";
        return 0;
    }
    session->phase = 2;
    reply->message = NULL;
    return 1;
}

int cg_login_session_delete_begin(cg_login_session *session, cg_login_reply *reply)
{
    if (session == NULL || reply == NULL) return 0;
    if (!session->delete_enabled) {
        reply->message = session->delete_message == NULL ? "" : session->delete_message;
        return 0;
    }
    if (session->connection_type != 2) return 0;
    if (session->phase != 0) {
        reply->message = "Already Logged in\n";
        return 0;
    }
    if (!session->authorized) {
        reply->message = "authorization required\n";
        return 0;
    }
    session->phase = 6;
    reply->message = NULL;
    return 1;
}
