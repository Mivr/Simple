#ifndef TOKENCHECK_H
#define TOKENCHECK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/claims/claims.h"
#include "lib/io/rs256/rs256.h"
#include "systems/club/access/keywire/keywire.h"

enum {
    TOKENCHECK_SKEW_S = 60,
    TOKENCHECK_KEYS_MAX_AGE_S = 86400,
    TOKENCHECK_EMAIL_BYTES = 255,
    TOKENCHECK_CLIENT_ID_BYTES = 129,
    TOKENCHECK_AUDIENCE_MAX = 128,
    TOKENCHECK_ISSUER_MAX = 8 + KEYWIRE_HOST_MAX,
    TOKENCHECK_SIGNATURE_MAX = RS256_MODULUS_MAX_BYTES,
    TOKENCHECK_SCRATCH_BYTES = CLAIMS_SCRATCH_BYTES + TOKENCHECK_SIGNATURE_MAX + RS256_WORK_BYTES
};

typedef enum {
    TOKENCHECK_OK = 0,
    TOKENCHECK_E_ARG,
    TOKENCHECK_E_CLOCK,
    TOKENCHECK_E_SHAPE,
    TOKENCHECK_E_ALG,
    TOKENCHECK_E_NO_KEYS,
    TOKENCHECK_E_KID_BAD,
    TOKENCHECK_E_KID_UNKNOWN,
    TOKENCHECK_E_SIGNATURE,
    TOKENCHECK_E_INTERNAL,
    TOKENCHECK_E_ISSUER,
    TOKENCHECK_E_AUDIENCE,
    TOKENCHECK_E_TIMES,
    TOKENCHECK_E_NOT_YET,
    TOKENCHECK_E_EXPIRED,
    TOKENCHECK_E_EMAIL
} tokencheck_verdict_t;

typedef enum {
    TOKENCHECK_PASS = 0,
    TOKENCHECK_FORGED,
    TOKENCHECK_UNCHECKABLE,
    TOKENCHECK_STALE,
    TOKENCHECK_NO_EMAIL
} tokencheck_class_t;

enum { TOKENCHECK_HAS_EXP = 1, TOKENCHECK_HAS_NBF = 2 };

typedef enum {
    TOKENCHECK_IDENTITY_NONE = 0,
    TOKENCHECK_IDENTITY_EMAIL,
    TOKENCHECK_IDENTITY_SERVICE
} tokencheck_identity_t;

typedef struct {
    core_str_t issuer;
    core_str_t audience;
} tokencheck_config_t;

typedef struct {
    int64_t exp_utc;
    int64_t nbf_utc;
    uint16_t email_len;
    uint8_t kid_len;
    uint8_t times;
    char email[TOKENCHECK_EMAIL_BYTES];
    char kid[KEYWIRE_KID_BYTES + 1];
    uint8_t identity;
    uint8_t client_id_len;
    char client_id[TOKENCHECK_CLIENT_ID_BYTES];
} tokencheck_result_t;

_Static_assert(offsetof(tokencheck_result_t, email) == 20, "tokencheck_result_t has no implicit padding");
_Static_assert(TOKENCHECK_EMAIL_BYTES <= 65535, "email_len fits 16 bits");
_Static_assert(TOKENCHECK_CLIENT_ID_BYTES <= 256, "client_id_len fits 8 bits");

bool tokencheck_config_ok(const tokencheck_config_t *config);

tokencheck_verdict_t tokencheck_run(core_str_t token, const keywire_store_t *keys, int64_t now_utc,
                                    const tokencheck_config_t *config, void *scratch, size_t scratch_cap,
                                    tokencheck_result_t *out);

tokencheck_class_t tokencheck_class(tokencheck_verdict_t verdict);

const char *tokencheck_word(tokencheck_verdict_t verdict);
#endif
