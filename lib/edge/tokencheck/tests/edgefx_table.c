#include <string.h>

#include "lib/edge/tokencheck/tests/edgefx.h"

static const char *const *const parts[EDGEFX_TOKEN_COUNT] = {
    edgefx_text_ok_2048,
    edgefx_text_ok_4096,
    edgefx_text_ok_aud_string,
    edgefx_text_ok_aud_first,
    edgefx_text_ok_aud_last,
    edgefx_text_ok_no_nbf,
    edgefx_text_ok_kid_long,
    edgefx_text_ok_email_254,
    edgefx_text_ok_email_utf8,
    edgefx_text_ok_far_times,
    edgefx_text_ok_alg_escaped,
    edgefx_text_ok_jku_ignored,
    edgefx_text_ok_8192,
    edgefx_text_big_8193,
    edgefx_text_hdr_crit,
    edgefx_text_hdr_crit_empty,
    edgefx_text_hdr_crit_object,
    edgefx_text_hdr_alg_twice,
    edgefx_text_hdr_alg_twice_escaped,
    edgefx_text_hdr_not_json,
    edgefx_text_hdr_array,
    edgefx_text_hdr_trailing,
    edgefx_text_alg_none_empty,
    edgefx_text_alg_none,
    edgefx_text_alg_hs256_pem,
    edgefx_text_alg_hs256_n,
    edgefx_text_alg_rs384,
    edgefx_text_alg_ps256,
    edgefx_text_alg_es256,
    edgefx_text_alg_lower,
    edgefx_text_alg_space,
    edgefx_text_alg_nul,
    edgefx_text_alg_missing,
    edgefx_text_alg_number,
    edgefx_text_alg_array,
    edgefx_text_alg_null,
    edgefx_text_kid_missing,
    edgefx_text_kid_twice,
    edgefx_text_kid_number,
    edgefx_text_kid_empty,
    edgefx_text_kid_space,
    edgefx_text_kid_129,
    edgefx_text_kid_unknown_bad_iss,
    edgefx_text_forged_attacker,
    edgefx_text_forged_embedded_jwk,
    edgefx_text_payload_not_json,
    edgefx_text_payload_array,
    edgefx_text_payload_trailing,
    edgefx_text_payload_bad_b64,
    edgefx_text_iss_missing,
    edgefx_text_iss_twice,
    edgefx_text_iss_number,
    edgefx_text_iss_slash,
    edgefx_text_iss_upper,
    edgefx_text_iss_suffix,
    edgefx_text_iss_long,
    edgefx_text_aud_missing,
    edgefx_text_aud_twice,
    edgefx_text_aud_other,
    edgefx_text_aud_prefix,
    edgefx_text_aud_array_without,
    edgefx_text_aud_empty_array,
    edgefx_text_aud_array_number,
    edgefx_text_aud_nested,
    edgefx_text_aud_number,
    edgefx_text_aud_object,
    edgefx_text_exp_missing,
    edgefx_text_exp_twice,
    edgefx_text_exp_string,
    edgefx_text_exp_float,
    edgefx_text_exp_decimal,
    edgefx_text_exp_too_big,
    edgefx_text_nbf_twice,
    edgefx_text_nbf_string,
    edgefx_text_nbf_null,
    edgefx_text_email_missing,
    edgefx_text_email_twice,
    edgefx_text_email_number,
    edgefx_text_email_array,
    edgefx_text_email_255,
    edgefx_text_email_empty,
    edgefx_text_email_space,
    edgefx_text_email_no_at,
    edgefx_text_email_nul,
    edgefx_text_email_del,
    edgefx_text_email_tab,
    edgefx_text_ok_service,
    edgefx_text_ok_service_128,
    edgefx_text_ok_service_aud_string,
    edgefx_text_ok_both,
    edgefx_text_both_email_space,
    edgefx_text_both_email_null,
    edgefx_text_service_129,
    edgefx_text_service_empty,
    edgefx_text_service_space,
    edgefx_text_service_tab,
    edgefx_text_service_nul,
    edgefx_text_service_del,
    edgefx_text_service_utf8,
    edgefx_text_service_twice,
    edgefx_text_service_number,
    edgefx_text_service_null,
    edgefx_text_service_array,
    edgefx_text_service_iss_other,
    edgefx_text_service_aud_other,
    edgefx_text_service_exp_string,
    edgefx_text_service_forged,
};

static char pool[EDGEFX_POOL_BYTES];
static const char *texts[EDGEFX_TOKEN_COUNT];
static bool ready;

static size_t assemble_one(int token, size_t used) {
    texts[token] = pool + used;
    for (const char *const *part = parts[token]; *part != NULL; part++) {
        size_t len = strlen(*part);
        memcpy(pool + used, *part, len);
        used += len;
    }
    pool[used] = 0;
    return used + 1;
}

const char *edgefx_text(edgefx_token_t token) {
    size_t used = 0;
    for (int index = 0; !ready && index < EDGEFX_TOKEN_COUNT; index++) {
        used = assemble_one(index, used);
    }
    ready = true;
    return (unsigned int)token < EDGEFX_TOKEN_COUNT ? texts[token] : "";
}
