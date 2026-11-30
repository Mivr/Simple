#include <string.h>

#include "systems/club/access/tokencheck/src/internal.h"

enum { EMAIL_FIRST_BYTE = 0x21, EMAIL_DELETE_BYTE = 0x7F, CLIENT_ID_FIRST_BYTE = 0x21, CLIENT_ID_LAST_BYTE = 0x7E };

static bool email_ok(core_str_t email) {
    bool at_seen = false;
    for (size_t at = 0; at < email.len; at++) {
        unsigned char byte = (unsigned char)email.ptr[at];
        if (byte < EMAIL_FIRST_BYTE || byte == EMAIL_DELETE_BYTE) {
            return false;
        }
        at_seen = at_seen || byte == '@';
    }
    return at_seen;
}

static bool client_id_ok(core_str_t client_id) {
    for (size_t at = 0; at < client_id.len; at++) {
        unsigned char byte = (unsigned char)client_id.ptr[at];
        if (byte < CLIENT_ID_FIRST_BYTE || byte > CLIENT_ID_LAST_BYTE) {
            return false;
        }
    }
    return client_id.len > 0;
}

static void keep_email(tokencheck_result_t *out, core_str_t email) {
    memcpy(out->email, email.ptr, email.len);
    out->email[email.len] = 0;
    out->email_len = (uint16_t)email.len;
    out->identity = TOKENCHECK_IDENTITY_EMAIL;
}

static void keep_client_id(tokencheck_result_t *out, core_str_t client_id) {
    memcpy(out->client_id, client_id.ptr, client_id.len);
    out->client_id[client_id.len] = 0;
    out->client_id_len = (uint8_t)client_id.len;
    out->identity = TOKENCHECK_IDENTITY_SERVICE;
}

static tokencheck_verdict_t service_verdict(const tokencheck_job_t *job) {
    core_str_t client_id = {NULL, 0};
    claims_rc_t outcome =
        tokencheck_read_string(job, CLAIMS_PAYLOAD, "common_name", TOKENCHECK_CLIENT_ID_BYTES, &client_id);
    if (outcome != CLAIMS_OK || !client_id_ok(client_id)) {
        return TOKENCHECK_E_EMAIL;
    }
    keep_client_id(job->out, client_id);
    return TOKENCHECK_OK;
}

tokencheck_verdict_t tokencheck_identity_verdict(const tokencheck_job_t *job) {
    core_str_t email = {NULL, 0};
    claims_rc_t outcome = tokencheck_read_string(job, CLAIMS_PAYLOAD, "email", TOKENCHECK_EMAIL_BYTES, &email);
    if (outcome == CLAIMS_E_MISSING) {
        return service_verdict(job);
    }
    if (outcome != CLAIMS_OK || !email_ok(email)) {
        return TOKENCHECK_E_EMAIL;
    }
    keep_email(job->out, email);
    return TOKENCHECK_OK;
}
