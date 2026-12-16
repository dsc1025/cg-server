#include "login_service.h"

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>

static int send_reply(int slot, int auth, const cg_login_reply *reply,
                        cg_login_emit emit, void *context)
{
    char packet[8192];
    size_t length;
    int result;

    if (emit == NULL) return 0;
    result = auth ? cg_login_protocol_auth_reply(reply, packet, sizeof(packet), &length) :
                    cg_login_protocol_list_reply(reply, packet, sizeof(packet), &length);
    return result && emit(context, slot, packet, length);
}

int cg_login_service_receive(cg_login_session *session, int slot, const char *ip,
                            char *packet, cg_login_queue *queue,
                            cg_login_emit emit, void *context)
{
    return cg_login_service_receive_with_upstream(session, slot, ip, packet, queue, emit, context, NULL);
}

int cg_login_service_receive_with_upstream(cg_login_session *session, int slot, const char *ip,
                            char *packet, cg_login_queue *queue, cg_login_emit emit, void *context,
                            const cg_login_upstream_binding *upstream)
{
    cg_login_reply reply;
    cg_login_packet_result result;
    cg_login_job job = {0};
    size_t length;

    if (session == NULL || ip == NULL || queue == NULL || emit == NULL || slot < 0) return 0;
    int trace_auth = getenv("CG_LOGIN_TRACE") && packet && strncmp(packet, "JFVf", 4) == 0;
    result = cg_login_protocol_receive(session, packet, &reply);
    if (trace_auth) fprintf(stderr, "[login] auth packet slot=%d serial=%d parsed=%d\n",
                            slot, session->serial, (int)result);
    if (result == CG_LOGIN_PACKET_CLIENT_TIMING) {
        struct timeval received;

        if (gettimeofday(&received, NULL) == 0) {
            session->client_timing_seconds = (uint32_t)received.tv_sec;
            session->client_timing_microseconds = (uint32_t)received.tv_usec;
        }
        return 1;
    }
    if (result == CG_LOGIN_PACKET_ECHO_REPLY) {
        char response[65536];
        size_t size;

        return cg_login_protocol_echo_reply(reply.message, response, sizeof(response), &size) &&
                emit(context, slot, response, size);
    }
    if (result == CG_LOGIN_PACKET_DELETE_REPLY) {
        char response[8192];
        size_t size;

        return cg_login_protocol_delete_reply("failed", reply.message, response, sizeof(response), &size) &&
                emit(context, slot, response, size);
    }
    if (result == CG_LOGIN_PACKET_SELECT_REPLY) {
        char response[8192];
        size_t size;

        return cg_login_protocol_select_reply("failed", reply.message, response, sizeof(response), &size) &&
                emit(context, slot, response, size);
    }
    if (result == CG_LOGIN_PACKET_AUTH_REPLY || result == CG_LOGIN_PACKET_LIST_REPLY) {
        return send_reply(slot, result == CG_LOGIN_PACKET_AUTH_REPLY, &reply, emit, context);
    }
    if (result == CG_LOGIN_PACKET_UPGRADE_REJECTED) {
        /* Native result 5 indicates that the product key lookup did not yield a usable record. */
        static const char response[] = "ed 5 \n";

        return emit(context, slot, response, sizeof(response) - 1);
    }
    if (result == CG_LOGIN_PACKET_IGNORED) return 1;
    if (result != CG_LOGIN_PACKET_AUTH_REQUEST && result != CG_LOGIN_PACKET_LIST_REQUEST &&
        result != CG_LOGIN_PACKET_SELECT_REQUEST && result != CG_LOGIN_PACKET_DELETE_REQUEST) return 0;
    if (result == CG_LOGIN_PACKET_DELETE_REQUEST && upstream != NULL && upstream->emit != NULL) {
        char notification[8192];
        size_t size;

        if (cg_login_protocol_delete_notifications(session->cdkey, session->selection.registration,
                                                    session->serial, notification, sizeof(notification), &size)) {
            upstream->emit(upstream->context, upstream->slot, notification, size);
        }
    }
    job.kind = result == CG_LOGIN_PACKET_AUTH_REQUEST ? CG_LOGIN_JOB_AUTH :
                result == CG_LOGIN_PACKET_LIST_REQUEST ? CG_LOGIN_JOB_LIST :
                result == CG_LOGIN_PACKET_SELECT_REQUEST ? CG_LOGIN_JOB_SELECT : CG_LOGIN_JOB_DELETE;
    job.selection = session->selection;
    job.slot = slot;
    job.serial = session->serial;
    memcpy(job.cdkey, session->cdkey, sizeof(job.cdkey));
    memcpy(job.password, session->password, sizeof(session->password));
    memcpy(job.client_info, session->auth_info, sizeof(job.client_info));
    length = strlen(ip);
    if (length >= sizeof(job.ip)) length = sizeof(job.ip) - 1;
    memcpy(job.ip, ip, length);
    if (cg_login_queue_submit(queue, &job)) return 1;
    if (job.kind == CG_LOGIN_JOB_SELECT) {
        memcpy(job.message, "load failed", sizeof("load failed"));
        return cg_login_service_complete(session, slot, &job, emit, context);
    }
    if (job.kind == CG_LOGIN_JOB_AUTH) {
        static const char failed[] = "hPUd failed authorization\\Srequired\\n \n";

        if (trace_auth) fprintf(stderr, "[login] auth queue full slot=%d serial=%d\n", slot, job.serial);
        return emit(context, slot, failed, sizeof(failed) - 1);
    }
    return 1;
}

int cg_login_service_complete(cg_login_session *session, int slot, const cg_login_job *job,
                                cg_login_emit emit, void *context)
{
    cg_login_reply reply;

    if (session == NULL || job == NULL || emit == NULL || slot != job->slot) return 0;
    if (job->kind == CG_LOGIN_JOB_REGISTER_INFO || job->kind == CG_LOGIN_JOB_REGISTER) {
        if (!session->active || session->closing || session->authorized || session->serial != job->serial) return 0;
        return emit(context, slot, job->message, strlen(job->message));
    }
    if (job->kind == CG_LOGIN_JOB_CREATE) {
        char packet[8192];
        size_t length;
        int result;

        if (!session->active || session->closing || job->serial < 0 ||
            session->serial != job->serial) return 0;
        result = cg_login_protocol_create_reply(job->result > 0 ? "successful" : "failed",
                    job->result > 0 ? job->selection.registration : -1,
                    job->message, packet, sizeof(packet), &length) && emit(context, slot, packet, length);
        session->phase = 0;
        return result;
    }
    if (job->kind == CG_LOGIN_JOB_DELETE) {
        char packet[8192];
        size_t length;

        if (!session->active || session->closing || job->serial < 0 ||
            session->serial != job->serial) return 0;
        session->phase = 0;
        return cg_login_protocol_delete_reply(job->result > 0 ? "successful" : "failed",
                    job->message, packet, sizeof(packet), &length) && emit(context, slot, packet, length);
    }
    if (job->kind == CG_LOGIN_JOB_SAVE) {
        char packet[8192];
        size_t length;

        if (!session->active || session->closing || job->serial < 0 ||
            session->serial != job->serial) return 0;
        session->phase = 0;
        return cg_login_protocol_logout_reply(job->result > 0 ? "successful" : "failed",
                    job->message, packet, sizeof(packet), &length) && emit(context, slot, packet, length);
    }
    if (job->kind == CG_LOGIN_JOB_SELECT) {
        char packet[8192];
        const char *message;
        size_t length;

        if (!session->active || session->closing || job->serial < 0 ||
            session->serial != job->serial || job->result > 0) return 0;
        message = strncmp(job->message, "locked", 6) == 0 ? "locked" : job->message;
        session->phase = 0;
        return cg_login_protocol_select_reply("failed", message, packet, sizeof(packet), &length) &&
                emit(context, slot, packet, length);
    }
    if (job->kind == CG_LOGIN_JOB_AUTH) {
        if (!cg_login_session_auth_complete(session, job->serial, job->result, -1, &reply)) return 0;
        int emitted = send_reply(slot, 1, &reply, emit, context);
        if (getenv("CG_LOGIN_TRACE")) fprintf(stderr, "[login] auth reply slot=%d serial=%d code=%d queued=%d\n",
                                              slot, job->serial, reply.code, emitted);
        return emitted;
    }
    if (job->kind == CG_LOGIN_JOB_LIST) {
        if (!cg_login_session_list_complete(session, slot, job->slot, job->serial,
                                            job->result > 0, job->message, &reply)) return 0;
        if (job->result > 0 && (unsigned char)job->trial != 0) {
            char packet[16];
            size_t length;
            int trial = (unsigned char)job->trial;

            if (trial >= 128) trial -= 256;
            if (!cg_login_protocol_trial(trial, packet, sizeof(packet), &length) ||
                !emit(context, slot, packet, length)) return 0;
        }
        return send_reply(slot, 0, &reply, emit, context);
    }
    return 0;
}
