#ifndef LIB_EDGE_TOKENCHECK_SRC_EDGETOKEN_INTERNAL_H
#define LIB_EDGE_TOKENCHECK_SRC_EDGETOKEN_INTERNAL_H

#include <stdint.h>

#include "lib/edge/tokencheck/tokencheck.h"

enum {
    EDGETOKEN_VALUE_AT = CLAIMS_SCRATCH_BYTES,
    EDGETOKEN_WORK_AT = EDGETOKEN_VALUE_AT + EDGETOKEN_SIGNATURE_MAX
};

typedef struct edgetoken_job_t {
    core_str_t token;
    claims_parts_t parts;
    const signin_store *keys;
    const rs256_key_t *key;
    int64_t now_utc;
    const edgetoken_config_t *config;
    uint8_t *scratch;
    edgetoken_result_t *out;
} edgetoken_job_t;

_Static_assert(EDGETOKEN_ISSUER_MAX + 1 <= EDGETOKEN_SIGNATURE_MAX, "the issuer fits the value room");
_Static_assert(EDGETOKEN_EMAIL_BYTES <= EDGETOKEN_SIGNATURE_MAX, "the email fits the value room");
_Static_assert(EDGETOKEN_CLIENT_ID_BYTES <= EDGETOKEN_SIGNATURE_MAX, "the client id fits the value room");
_Static_assert(KEYSET_KID_BYTES + 1 <= EDGETOKEN_SIGNATURE_MAX, "the kid fits the value room");
_Static_assert(EDGETOKEN_WORK_AT + RS256_WORK_BYTES == EDGETOKEN_SCRATCH_BYTES, "the scratch is claims, value, work");
_Static_assert(EDGETOKEN_WORK_AT % 16 == 0, "the work memory keeps the scratch alignment");
_Static_assert(sizeof((signin_store){0}.issuer) == SIGNIN_HOST_MAX, "the stored issuer holds at most 253 bytes");

typedef struct edgetoken_member_t {
    claims_segment_t segment;
    const char *name;
    size_t cap;
} edgetoken_member_t;

char *edgetoken_value_room(const edgetoken_job_t *job);

claims_rc_t edgetoken_read_string(const edgetoken_job_t *job, edgetoken_member_t member, core_str_t *value);

edgetoken_verdict_t edgetoken_header_verdict(edgetoken_job_t *job);

edgetoken_verdict_t edgetoken_identity_verdict(const edgetoken_job_t *job);

edgetoken_verdict_t edgetoken_payload_verdict(edgetoken_job_t *job);
#endif
