#ifndef TOKENCHECK_TESTS_TKFX_TOKENS_H
#define TOKENCHECK_TESTS_TKFX_TOKENS_H

typedef enum {
    TKFX_OK_2048,
    TKFX_OK_4096,
    TKFX_OK_AUD_STRING,
    TKFX_OK_AUD_FIRST,
    TKFX_OK_AUD_LAST,
    TKFX_OK_NO_NBF,
    TKFX_OK_KID_LONG,
    TKFX_OK_EMAIL_254,
    TKFX_OK_EMAIL_UTF8,
    TKFX_OK_FAR_TIMES,
    TKFX_OK_ALG_ESCAPED,
    TKFX_OK_JKU_IGNORED,
    TKFX_OK_8192,
    TKFX_BIG_8193,
    TKFX_HDR_CRIT,
    TKFX_HDR_CRIT_EMPTY,
    TKFX_HDR_CRIT_OBJECT,
    TKFX_HDR_ALG_TWICE,
    TKFX_HDR_ALG_TWICE_ESCAPED,
    TKFX_HDR_NOT_JSON,
    TKFX_HDR_ARRAY,
    TKFX_HDR_TRAILING,
    TKFX_ALG_NONE_EMPTY,
    TKFX_ALG_NONE,
    TKFX_ALG_HS256_PEM,
    TKFX_ALG_HS256_N,
    TKFX_ALG_RS384,
    TKFX_ALG_PS256,
    TKFX_ALG_ES256,
    TKFX_ALG_LOWER,
    TKFX_ALG_SPACE,
    TKFX_ALG_NUL,
    TKFX_ALG_MISSING,
    TKFX_ALG_NUMBER,
    TKFX_ALG_ARRAY,
    TKFX_ALG_NULL,
    TKFX_KID_MISSING,
    TKFX_KID_TWICE,
    TKFX_KID_NUMBER,
    TKFX_KID_EMPTY,
    TKFX_KID_SPACE,
    TKFX_KID_129,
    TKFX_KID_UNKNOWN_BAD_ISS,
    TKFX_FORGED_ATTACKER,
    TKFX_FORGED_EMBEDDED_JWK,
    TKFX_PAYLOAD_NOT_JSON,
    TKFX_PAYLOAD_ARRAY,
    TKFX_PAYLOAD_TRAILING,
    TKFX_PAYLOAD_BAD_B64,
    TKFX_ISS_MISSING,
    TKFX_ISS_TWICE,
    TKFX_ISS_NUMBER,
    TKFX_ISS_SLASH,
    TKFX_ISS_UPPER,
    TKFX_ISS_SUFFIX,
    TKFX_ISS_LONG,
    TKFX_AUD_MISSING,
    TKFX_AUD_TWICE,
    TKFX_AUD_OTHER,
    TKFX_AUD_PREFIX,
    TKFX_AUD_ARRAY_WITHOUT,
    TKFX_AUD_EMPTY_ARRAY,
    TKFX_AUD_ARRAY_NUMBER,
    TKFX_AUD_NESTED,
    TKFX_AUD_NUMBER,
    TKFX_AUD_OBJECT,
    TKFX_EXP_MISSING,
    TKFX_EXP_TWICE,
    TKFX_EXP_STRING,
    TKFX_EXP_FLOAT,
    TKFX_EXP_DECIMAL,
    TKFX_EXP_TOO_BIG,
    TKFX_NBF_TWICE,
    TKFX_NBF_STRING,
    TKFX_NBF_NULL,
    TKFX_EMAIL_MISSING,
    TKFX_EMAIL_TWICE,
    TKFX_EMAIL_NUMBER,
    TKFX_EMAIL_ARRAY,
    TKFX_EMAIL_255,
    TKFX_EMAIL_EMPTY,
    TKFX_EMAIL_SPACE,
    TKFX_EMAIL_NO_AT,
    TKFX_EMAIL_NUL,
    TKFX_EMAIL_DEL,
    TKFX_EMAIL_TAB,
    TKFX_OK_SERVICE,
    TKFX_OK_SERVICE_128,
    TKFX_OK_SERVICE_AUD_STRING,
    TKFX_OK_BOTH,
    TKFX_BOTH_EMAIL_SPACE,
    TKFX_BOTH_EMAIL_NULL,
    TKFX_SERVICE_129,
    TKFX_SERVICE_EMPTY,
    TKFX_SERVICE_SPACE,
    TKFX_SERVICE_TAB,
    TKFX_SERVICE_NUL,
    TKFX_SERVICE_DEL,
    TKFX_SERVICE_UTF8,
    TKFX_SERVICE_TWICE,
    TKFX_SERVICE_NUMBER,
    TKFX_SERVICE_NULL,
    TKFX_SERVICE_ARRAY,
    TKFX_SERVICE_ISS_OTHER,
    TKFX_SERVICE_AUD_OTHER,
    TKFX_SERVICE_EXP_STRING,
    TKFX_SERVICE_FORGED,
    TKFX_TOKEN_COUNT
} tkfx_token_t;

enum { TKFX_POOL_BYTES = 85131 };

extern const char *const tkfx_text_ok_2048[];
extern const char *const tkfx_text_ok_4096[];
extern const char *const tkfx_text_ok_aud_string[];
extern const char *const tkfx_text_ok_aud_first[];
extern const char *const tkfx_text_ok_aud_last[];
extern const char *const tkfx_text_ok_no_nbf[];
extern const char *const tkfx_text_ok_kid_long[];
extern const char *const tkfx_text_ok_email_254[];
extern const char *const tkfx_text_ok_email_utf8[];
extern const char *const tkfx_text_ok_far_times[];
extern const char *const tkfx_text_ok_alg_escaped[];
extern const char *const tkfx_text_ok_jku_ignored[];
extern const char *const tkfx_text_ok_8192[];
extern const char *const tkfx_text_big_8193[];
extern const char *const tkfx_text_hdr_crit[];
extern const char *const tkfx_text_hdr_crit_empty[];
extern const char *const tkfx_text_hdr_crit_object[];
extern const char *const tkfx_text_hdr_alg_twice[];
extern const char *const tkfx_text_hdr_alg_twice_escaped[];
extern const char *const tkfx_text_hdr_not_json[];
extern const char *const tkfx_text_hdr_array[];
extern const char *const tkfx_text_hdr_trailing[];
extern const char *const tkfx_text_alg_none_empty[];
extern const char *const tkfx_text_alg_none[];
extern const char *const tkfx_text_alg_hs256_pem[];
extern const char *const tkfx_text_alg_hs256_n[];
extern const char *const tkfx_text_alg_rs384[];
extern const char *const tkfx_text_alg_ps256[];
extern const char *const tkfx_text_alg_es256[];
extern const char *const tkfx_text_alg_lower[];
extern const char *const tkfx_text_alg_space[];
extern const char *const tkfx_text_alg_nul[];
extern const char *const tkfx_text_alg_missing[];
extern const char *const tkfx_text_alg_number[];
extern const char *const tkfx_text_alg_array[];
extern const char *const tkfx_text_alg_null[];
extern const char *const tkfx_text_kid_missing[];
extern const char *const tkfx_text_kid_twice[];
extern const char *const tkfx_text_kid_number[];
extern const char *const tkfx_text_kid_empty[];
extern const char *const tkfx_text_kid_space[];
extern const char *const tkfx_text_kid_129[];
extern const char *const tkfx_text_kid_unknown_bad_iss[];
extern const char *const tkfx_text_forged_attacker[];
extern const char *const tkfx_text_forged_embedded_jwk[];
extern const char *const tkfx_text_payload_not_json[];
extern const char *const tkfx_text_payload_array[];
extern const char *const tkfx_text_payload_trailing[];
extern const char *const tkfx_text_payload_bad_b64[];
extern const char *const tkfx_text_iss_missing[];
extern const char *const tkfx_text_iss_twice[];
extern const char *const tkfx_text_iss_number[];
extern const char *const tkfx_text_iss_slash[];
extern const char *const tkfx_text_iss_upper[];
extern const char *const tkfx_text_iss_suffix[];
extern const char *const tkfx_text_iss_long[];
extern const char *const tkfx_text_aud_missing[];
extern const char *const tkfx_text_aud_twice[];
extern const char *const tkfx_text_aud_other[];
extern const char *const tkfx_text_aud_prefix[];
extern const char *const tkfx_text_aud_array_without[];
extern const char *const tkfx_text_aud_empty_array[];
extern const char *const tkfx_text_aud_array_number[];
extern const char *const tkfx_text_aud_nested[];
extern const char *const tkfx_text_aud_number[];
extern const char *const tkfx_text_aud_object[];
extern const char *const tkfx_text_exp_missing[];
extern const char *const tkfx_text_exp_twice[];
extern const char *const tkfx_text_exp_string[];
extern const char *const tkfx_text_exp_float[];
extern const char *const tkfx_text_exp_decimal[];
extern const char *const tkfx_text_exp_too_big[];
extern const char *const tkfx_text_nbf_twice[];
extern const char *const tkfx_text_nbf_string[];
extern const char *const tkfx_text_nbf_null[];
extern const char *const tkfx_text_email_missing[];
extern const char *const tkfx_text_email_twice[];
extern const char *const tkfx_text_email_number[];
extern const char *const tkfx_text_email_array[];
extern const char *const tkfx_text_email_255[];
extern const char *const tkfx_text_email_empty[];
extern const char *const tkfx_text_email_space[];
extern const char *const tkfx_text_email_no_at[];
extern const char *const tkfx_text_email_nul[];
extern const char *const tkfx_text_email_del[];
extern const char *const tkfx_text_email_tab[];
extern const char *const tkfx_text_ok_service[];
extern const char *const tkfx_text_ok_service_128[];
extern const char *const tkfx_text_ok_service_aud_string[];
extern const char *const tkfx_text_ok_both[];
extern const char *const tkfx_text_both_email_space[];
extern const char *const tkfx_text_both_email_null[];
extern const char *const tkfx_text_service_129[];
extern const char *const tkfx_text_service_empty[];
extern const char *const tkfx_text_service_space[];
extern const char *const tkfx_text_service_tab[];
extern const char *const tkfx_text_service_nul[];
extern const char *const tkfx_text_service_del[];
extern const char *const tkfx_text_service_utf8[];
extern const char *const tkfx_text_service_twice[];
extern const char *const tkfx_text_service_number[];
extern const char *const tkfx_text_service_null[];
extern const char *const tkfx_text_service_array[];
extern const char *const tkfx_text_service_iss_other[];
extern const char *const tkfx_text_service_aud_other[];
extern const char *const tkfx_text_service_exp_string[];
extern const char *const tkfx_text_service_forged[];
#endif
