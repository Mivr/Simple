#ifndef TOKENCHECK_SRC_INTERNAL_H
#define TOKENCHECK_SRC_INTERNAL_H

#include <stdint.h>

#include "systems/club/access/tokencheck/tokencheck.h"

enum {
    TOKENCHECK_VALUE_AT = CLAIMS_SCRATCH_BYTES,
    TOKENCHECK_WORK_AT = TOKENCHECK_VALUE_AT + TOKENCHECK_SIGNATURE_MAX
};

typedef struct {
    core_str_t token;
    claims_parts_t parts;
    const keywire_store_t *keys;
    const rs256_key_t *key;
    int64_t now_utc;
    const tokencheck_config_t *config;
    uint8_t *scratch;
    tokencheck_result_t *out;
} tokencheck_job_t;

_Static_assert(TOKENCHECK_ISSUER_MAX + 1 <= TOKENCHECK_SIGNATURE_MAX, "the issuer fits the value room");
_Static_assert(TOKENCHECK_EMAIL_BYTES <= TOKENCHECK_SIGNATURE_MAX, "the email fits the value room");
_Static_assert(TOKENCHECK_CLIENT_ID_BYTES <= TOKENCHECK_SIGNATURE_MAX, "the client id fits the value room");
_Static_assert(KEYWIRE_KID_BYTES + 1 <= TOKENCHECK_SIGNATURE_MAX, "the kid fits the value room");
_Static_assert(TOKENCHECK_WORK_AT + RS256_WORK_BYTES == TOKENCHECK_SCRATCH_BYTES, "the scratch is claims, value, work");
_Static_assert(TOKENCHECK_WORK_AT % 16 == 0, "the work memory keeps the scratch alignment");

char *tokencheck_value_room(const tokencheck_job_t *job);

claims_rc_t tokencheck_read_string(const tokencheck_job_t *job, claims_segment_t segment, const char *name,
                                   size_t cap, core_str_t *value);

tokencheck_verdict_t tokencheck_header_verdict(tokencheck_job_t *job);

tokencheck_verdict_t tokencheck_identity_verdict(const tokencheck_job_t *job);

tokencheck_verdict_t tokencheck_payload_verdict(tokencheck_job_t *job);
#endif
