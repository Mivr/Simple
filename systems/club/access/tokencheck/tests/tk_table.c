#include <string.h>

#include "systems/club/access/tokencheck/tests/tkfx.h"

static const char *const *const parts[TKFX_TOKEN_COUNT] = {
    tkfx_text_ok_2048,
    tkfx_text_ok_4096,
    tkfx_text_ok_aud_string,
    tkfx_text_ok_aud_first,
    tkfx_text_ok_aud_last,
    tkfx_text_ok_no_nbf,
    tkfx_text_ok_kid_long,
    tkfx_text_ok_email_254,
    tkfx_text_ok_email_utf8,
    tkfx_text_ok_far_times,
    tkfx_text_ok_alg_escaped,
    tkfx_text_ok_jku_ignored,
    tkfx_text_ok_8192,
    tkfx_text_big_8193,
    tkfx_text_hdr_crit,
    tkfx_text_hdr_crit_empty,
    tkfx_text_hdr_crit_object,
    tkfx_text_hdr_alg_twice,
    tkfx_text_hdr_alg_twice_escaped,
    tkfx_text_hdr_not_json,
    tkfx_text_hdr_array,
    tkfx_text_hdr_trailing,
    tkfx_text_alg_none_empty,
    tkfx_text_alg_none,
    tkfx_text_alg_hs256_pem,
    tkfx_text_alg_hs256_n,
    tkfx_text_alg_rs384,
    tkfx_text_alg_ps256,
    tkfx_text_alg_es256,
    tkfx_text_alg_lower,
    tkfx_text_alg_space,
    tkfx_text_alg_nul,
    tkfx_text_alg_missing,
    tkfx_text_alg_number,
    tkfx_text_alg_array,
    tkfx_text_alg_null,
    tkfx_text_kid_missing,
    tkfx_text_kid_twice,
    tkfx_text_kid_number,
    tkfx_text_kid_empty,
    tkfx_text_kid_space,
    tkfx_text_kid_129,
    tkfx_text_kid_unknown_bad_iss,
    tkfx_text_forged_attacker,
    tkfx_text_forged_embedded_jwk,
    tkfx_text_payload_not_json,
    tkfx_text_payload_array,
    tkfx_text_payload_trailing,
    tkfx_text_payload_bad_b64,
    tkfx_text_iss_missing,
    tkfx_text_iss_twice,
    tkfx_text_iss_number,
    tkfx_text_iss_slash,
    tkfx_text_iss_upper,
    tkfx_text_iss_suffix,
    tkfx_text_iss_long,
    tkfx_text_aud_missing,
    tkfx_text_aud_twice,
    tkfx_text_aud_other,
    tkfx_text_aud_prefix,
    tkfx_text_aud_array_without,
    tkfx_text_aud_empty_array,
    tkfx_text_aud_array_number,
    tkfx_text_aud_nested,
    tkfx_text_aud_number,
    tkfx_text_aud_object,
    tkfx_text_exp_missing,
    tkfx_text_exp_twice,
    tkfx_text_exp_string,
    tkfx_text_exp_float,
    tkfx_text_exp_decimal,
    tkfx_text_exp_too_big,
    tkfx_text_nbf_twice,
    tkfx_text_nbf_string,
    tkfx_text_nbf_null,
    tkfx_text_email_missing,
    tkfx_text_email_twice,
    tkfx_text_email_number,
    tkfx_text_email_array,
    tkfx_text_email_255,
    tkfx_text_email_empty,
    tkfx_text_email_space,
    tkfx_text_email_no_at,
    tkfx_text_email_nul,
    tkfx_text_email_del,
    tkfx_text_email_tab,
    tkfx_text_ok_service,
    tkfx_text_ok_service_128,
    tkfx_text_ok_service_aud_string,
    tkfx_text_ok_both,
    tkfx_text_both_email_space,
    tkfx_text_both_email_null,
    tkfx_text_service_129,
    tkfx_text_service_empty,
    tkfx_text_service_space,
    tkfx_text_service_tab,
    tkfx_text_service_nul,
    tkfx_text_service_del,
    tkfx_text_service_utf8,
    tkfx_text_service_twice,
    tkfx_text_service_number,
    tkfx_text_service_null,
    tkfx_text_service_array,
    tkfx_text_service_iss_other,
    tkfx_text_service_aud_other,
    tkfx_text_service_exp_string,
    tkfx_text_service_forged,
};

static char pool[TKFX_POOL_BYTES];
static const char *texts[TKFX_TOKEN_COUNT];
static bool ready;

static size_t assemble_one(tkfx_token_t id, size_t used) {
    texts[id] = pool + used;
    for (const char *const *part = parts[id]; *part != NULL; part++) {
        size_t len = strlen(*part);
        memcpy(pool + used, *part, len);
        used += len;
    }
    pool[used] = 0;
    return used + 1;
}

const char *tkfx_text(tkfx_token_t id) {
    size_t used = 0;
    for (int at = 0; !ready && at < TKFX_TOKEN_COUNT; at++) {
        used = assemble_one((tkfx_token_t)at, used);
    }
    ready = true;
    return id < TKFX_TOKEN_COUNT ? texts[id] : "";
}
