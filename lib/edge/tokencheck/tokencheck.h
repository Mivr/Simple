#ifndef LIB_EDGE_TOKENCHECK_TOKENCHECK_H
#define LIB_EDGE_TOKENCHECK_TOKENCHECK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/claims/claims.h"
#include "lib/fmt/keyset/keyset.h"
#include "lib/io/rs256/rs256.h"
#include "lib/mod/signin/catalog/signin_catalog.h"

enum {
    EDGETOKEN_SKEW_S = 60,
    EDGETOKEN_KEYS_MAX_AGE_S = 86400,
    EDGETOKEN_EMAIL_BYTES = 255,
    EDGETOKEN_CLIENT_ID_BYTES = 129,
    EDGETOKEN_AUDIENCE_MAX = 128,
    EDGETOKEN_ISSUER_MAX = 8 + KEYSET_HOST_MAX,
    EDGETOKEN_SIGNATURE_MAX = RS256_MODULUS_MAX_BYTES,
    EDGETOKEN_SCRATCH_BYTES = CLAIMS_SCRATCH_BYTES + EDGETOKEN_SIGNATURE_MAX + RS256_WORK_BYTES
};

typedef enum edgetoken_verdict_t {
    EDGETOKEN_OK = 0,
    EDGETOKEN_E_ARG = 1,
    EDGETOKEN_E_CLOCK = 2,
    EDGETOKEN_E_SHAPE = 3,
    EDGETOKEN_E_ALG = 4,
    EDGETOKEN_E_NO_KEYS = 5,
    EDGETOKEN_E_KID_BAD = 6,
    EDGETOKEN_E_KID_UNKNOWN = 7,
    EDGETOKEN_E_SIGNATURE = 8,
    EDGETOKEN_E_INTERNAL = 9,
    EDGETOKEN_E_ISSUER = 10,
    EDGETOKEN_E_AUDIENCE = 11,
    EDGETOKEN_E_TIMES = 12,
    EDGETOKEN_E_NOT_YET = 13,
    EDGETOKEN_E_EXPIRED = 14,
    EDGETOKEN_E_EMAIL = 15
} edgetoken_verdict_t;

typedef enum edgetoken_class_t {
    EDGETOKEN_PASS = 0,
    EDGETOKEN_FORGED = 1,
    EDGETOKEN_UNCHECKABLE = 2,
    EDGETOKEN_STALE = 3,
    EDGETOKEN_NO_EMAIL = 4
} edgetoken_class_t;

enum { EDGETOKEN_HAS_EXP = 1, EDGETOKEN_HAS_NBF = 2 };

typedef enum edgetoken_identity_t {
    EDGETOKEN_IDENTITY_NONE = 0,
    EDGETOKEN_IDENTITY_EMAIL = 1,
    EDGETOKEN_IDENTITY_SERVICE = 2
} edgetoken_identity_t;

typedef struct edgetoken_config_t {
    core_str_t issuer;
    core_str_t audience;
} edgetoken_config_t;

typedef struct edgetoken_result_t {
    int64_t exp_utc;
    int64_t nbf_utc;
    uint16_t email_len;
    uint8_t kid_len;
    uint8_t times;
    char email[EDGETOKEN_EMAIL_BYTES];
    char kid[KEYSET_KID_BYTES + 1];
    uint8_t identity;
    uint8_t client_id_len;
    char client_id[EDGETOKEN_CLIENT_ID_BYTES];
} edgetoken_result_t;

typedef struct edgetoken_input_t {
    core_str_t token;
    const signin_store *keys;
    const edgetoken_config_t *config;
    int64_t now_utc;
} edgetoken_input_t;

_Static_assert(offsetof(edgetoken_result_t, email) == 20, "edgetoken_result_t has no implicit padding");
_Static_assert(EDGETOKEN_EMAIL_BYTES <= 65535, "email_len fits 16 bits");
_Static_assert(EDGETOKEN_CLIENT_ID_BYTES <= 256, "client_id_len fits 8 bits");

bool edgetoken_config_ok(const edgetoken_config_t *config);

edgetoken_verdict_t edgetoken_run(const edgetoken_input_t *input, void *scratch, size_t scratch_cap,
                                  edgetoken_result_t *out);

edgetoken_class_t edgetoken_class(edgetoken_verdict_t verdict);

const char *edgetoken_word(edgetoken_verdict_t verdict);
#endif
