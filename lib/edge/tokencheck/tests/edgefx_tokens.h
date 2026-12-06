#ifndef LIB_EDGE_TOKENCHECK_TESTS_EDGEFX_TOKENS_H
#define LIB_EDGE_TOKENCHECK_TESTS_EDGEFX_TOKENS_H

typedef enum edgefx_token_t {
    EDGEFX_OK_2048,
    EDGEFX_OK_4096,
    EDGEFX_OK_AUD_STRING,
    EDGEFX_OK_AUD_FIRST,
    EDGEFX_OK_AUD_LAST,
    EDGEFX_OK_NO_NBF,
    EDGEFX_OK_KID_LONG,
    EDGEFX_OK_EMAIL_254,
    EDGEFX_OK_EMAIL_UTF8,
    EDGEFX_OK_FAR_TIMES,
    EDGEFX_OK_ALG_ESCAPED,
    EDGEFX_OK_JKU_IGNORED,
    EDGEFX_OK_8192,
    EDGEFX_BIG_8193,
    EDGEFX_HDR_CRIT,
    EDGEFX_HDR_CRIT_EMPTY,
    EDGEFX_HDR_CRIT_OBJECT,
    EDGEFX_HDR_ALG_TWICE,
    EDGEFX_HDR_ALG_TWICE_ESCAPED,
    EDGEFX_HDR_NOT_JSON,
    EDGEFX_HDR_ARRAY,
    EDGEFX_HDR_TRAILING,
    EDGEFX_ALG_NONE_EMPTY,
    EDGEFX_ALG_NONE,
    EDGEFX_ALG_HS256_PEM,
    EDGEFX_ALG_HS256_N,
    EDGEFX_ALG_RS384,
    EDGEFX_ALG_PS256,
    EDGEFX_ALG_ES256,
    EDGEFX_ALG_LOWER,
    EDGEFX_ALG_SPACE,
    EDGEFX_ALG_NUL,
    EDGEFX_ALG_MISSING,
    EDGEFX_ALG_NUMBER,
    EDGEFX_ALG_ARRAY,
    EDGEFX_ALG_NULL,
    EDGEFX_KID_MISSING,
    EDGEFX_KID_TWICE,
    EDGEFX_KID_NUMBER,
    EDGEFX_KID_EMPTY,
    EDGEFX_KID_SPACE,
    EDGEFX_KID_129,
    EDGEFX_KID_UNKNOWN_BAD_ISS,
    EDGEFX_FORGED_ATTACKER,
    EDGEFX_FORGED_EMBEDDED_JWK,
    EDGEFX_PAYLOAD_NOT_JSON,
    EDGEFX_PAYLOAD_ARRAY,
    EDGEFX_PAYLOAD_TRAILING,
    EDGEFX_PAYLOAD_BAD_B64,
    EDGEFX_ISS_MISSING,
    EDGEFX_ISS_TWICE,
    EDGEFX_ISS_NUMBER,
    EDGEFX_ISS_SLASH,
    EDGEFX_ISS_UPPER,
    EDGEFX_ISS_SUFFIX,
    EDGEFX_ISS_LONG,
    EDGEFX_AUD_MISSING,
    EDGEFX_AUD_TWICE,
    EDGEFX_AUD_OTHER,
    EDGEFX_AUD_PREFIX,
    EDGEFX_AUD_ARRAY_WITHOUT,
    EDGEFX_AUD_EMPTY_ARRAY,
    EDGEFX_AUD_ARRAY_NUMBER,
    EDGEFX_AUD_NESTED,
    EDGEFX_AUD_NUMBER,
    EDGEFX_AUD_OBJECT,
    EDGEFX_EXP_MISSING,
    EDGEFX_EXP_TWICE,
    EDGEFX_EXP_STRING,
    EDGEFX_EXP_FLOAT,
    EDGEFX_EXP_DECIMAL,
    EDGEFX_EXP_TOO_BIG,
    EDGEFX_NBF_TWICE,
    EDGEFX_NBF_STRING,
    EDGEFX_NBF_NULL,
    EDGEFX_EMAIL_MISSING,
    EDGEFX_EMAIL_TWICE,
    EDGEFX_EMAIL_NUMBER,
    EDGEFX_EMAIL_ARRAY,
    EDGEFX_EMAIL_255,
    EDGEFX_EMAIL_EMPTY,
    EDGEFX_EMAIL_SPACE,
    EDGEFX_EMAIL_NO_AT,
    EDGEFX_EMAIL_NUL,
    EDGEFX_EMAIL_DEL,
    EDGEFX_EMAIL_TAB,
    EDGEFX_OK_SERVICE,
    EDGEFX_OK_SERVICE_128,
    EDGEFX_OK_SERVICE_AUD_STRING,
    EDGEFX_OK_BOTH,
    EDGEFX_BOTH_EMAIL_SPACE,
    EDGEFX_BOTH_EMAIL_NULL,
    EDGEFX_SERVICE_129,
    EDGEFX_SERVICE_EMPTY,
    EDGEFX_SERVICE_SPACE,
    EDGEFX_SERVICE_TAB,
    EDGEFX_SERVICE_NUL,
    EDGEFX_SERVICE_DEL,
    EDGEFX_SERVICE_UTF8,
    EDGEFX_SERVICE_TWICE,
    EDGEFX_SERVICE_NUMBER,
    EDGEFX_SERVICE_NULL,
    EDGEFX_SERVICE_ARRAY,
    EDGEFX_SERVICE_ISS_OTHER,
    EDGEFX_SERVICE_AUD_OTHER,
    EDGEFX_SERVICE_EXP_STRING,
    EDGEFX_SERVICE_FORGED,
    EDGEFX_TOKEN_COUNT
} edgefx_token_t;

enum { EDGEFX_POOL_BYTES = 85131 };

extern const char *const edgefx_text_ok_2048[];
extern const char *const edgefx_text_ok_4096[];
extern const char *const edgefx_text_ok_aud_string[];
extern const char *const edgefx_text_ok_aud_first[];
extern const char *const edgefx_text_ok_aud_last[];
extern const char *const edgefx_text_ok_no_nbf[];
extern const char *const edgefx_text_ok_kid_long[];
extern const char *const edgefx_text_ok_email_254[];
extern const char *const edgefx_text_ok_email_utf8[];
extern const char *const edgefx_text_ok_far_times[];
extern const char *const edgefx_text_ok_alg_escaped[];
extern const char *const edgefx_text_ok_jku_ignored[];
extern const char *const edgefx_text_ok_8192[];
extern const char *const edgefx_text_big_8193[];
extern const char *const edgefx_text_hdr_crit[];
extern const char *const edgefx_text_hdr_crit_empty[];
extern const char *const edgefx_text_hdr_crit_object[];
extern const char *const edgefx_text_hdr_alg_twice[];
extern const char *const edgefx_text_hdr_alg_twice_escaped[];
extern const char *const edgefx_text_hdr_not_json[];
extern const char *const edgefx_text_hdr_array[];
extern const char *const edgefx_text_hdr_trailing[];
extern const char *const edgefx_text_alg_none_empty[];
extern const char *const edgefx_text_alg_none[];
extern const char *const edgefx_text_alg_hs256_pem[];
extern const char *const edgefx_text_alg_hs256_n[];
extern const char *const edgefx_text_alg_rs384[];
extern const char *const edgefx_text_alg_ps256[];
extern const char *const edgefx_text_alg_es256[];
extern const char *const edgefx_text_alg_lower[];
extern const char *const edgefx_text_alg_space[];
extern const char *const edgefx_text_alg_nul[];
extern const char *const edgefx_text_alg_missing[];
extern const char *const edgefx_text_alg_number[];
extern const char *const edgefx_text_alg_array[];
extern const char *const edgefx_text_alg_null[];
extern const char *const edgefx_text_kid_missing[];
extern const char *const edgefx_text_kid_twice[];
extern const char *const edgefx_text_kid_number[];
extern const char *const edgefx_text_kid_empty[];
extern const char *const edgefx_text_kid_space[];
extern const char *const edgefx_text_kid_129[];
extern const char *const edgefx_text_kid_unknown_bad_iss[];
extern const char *const edgefx_text_forged_attacker[];
extern const char *const edgefx_text_forged_embedded_jwk[];
extern const char *const edgefx_text_payload_not_json[];
extern const char *const edgefx_text_payload_array[];
extern const char *const edgefx_text_payload_trailing[];
extern const char *const edgefx_text_payload_bad_b64[];
extern const char *const edgefx_text_iss_missing[];
extern const char *const edgefx_text_iss_twice[];
extern const char *const edgefx_text_iss_number[];
extern const char *const edgefx_text_iss_slash[];
extern const char *const edgefx_text_iss_upper[];
extern const char *const edgefx_text_iss_suffix[];
extern const char *const edgefx_text_iss_long[];
extern const char *const edgefx_text_aud_missing[];
extern const char *const edgefx_text_aud_twice[];
extern const char *const edgefx_text_aud_other[];
extern const char *const edgefx_text_aud_prefix[];
extern const char *const edgefx_text_aud_array_without[];
extern const char *const edgefx_text_aud_empty_array[];
extern const char *const edgefx_text_aud_array_number[];
extern const char *const edgefx_text_aud_nested[];
extern const char *const edgefx_text_aud_number[];
extern const char *const edgefx_text_aud_object[];
extern const char *const edgefx_text_exp_missing[];
extern const char *const edgefx_text_exp_twice[];
extern const char *const edgefx_text_exp_string[];
extern const char *const edgefx_text_exp_float[];
extern const char *const edgefx_text_exp_decimal[];
extern const char *const edgefx_text_exp_too_big[];
extern const char *const edgefx_text_nbf_twice[];
extern const char *const edgefx_text_nbf_string[];
extern const char *const edgefx_text_nbf_null[];
extern const char *const edgefx_text_email_missing[];
extern const char *const edgefx_text_email_twice[];
extern const char *const edgefx_text_email_number[];
extern const char *const edgefx_text_email_array[];
extern const char *const edgefx_text_email_255[];
extern const char *const edgefx_text_email_empty[];
extern const char *const edgefx_text_email_space[];
extern const char *const edgefx_text_email_no_at[];
extern const char *const edgefx_text_email_nul[];
extern const char *const edgefx_text_email_del[];
extern const char *const edgefx_text_email_tab[];
extern const char *const edgefx_text_ok_service[];
extern const char *const edgefx_text_ok_service_128[];
extern const char *const edgefx_text_ok_service_aud_string[];
extern const char *const edgefx_text_ok_both[];
extern const char *const edgefx_text_both_email_space[];
extern const char *const edgefx_text_both_email_null[];
extern const char *const edgefx_text_service_129[];
extern const char *const edgefx_text_service_empty[];
extern const char *const edgefx_text_service_space[];
extern const char *const edgefx_text_service_tab[];
extern const char *const edgefx_text_service_nul[];
extern const char *const edgefx_text_service_del[];
extern const char *const edgefx_text_service_utf8[];
extern const char *const edgefx_text_service_twice[];
extern const char *const edgefx_text_service_number[];
extern const char *const edgefx_text_service_null[];
extern const char *const edgefx_text_service_array[];
extern const char *const edgefx_text_service_iss_other[];
extern const char *const edgefx_text_service_aud_other[];
extern const char *const edgefx_text_service_exp_string[];
extern const char *const edgefx_text_service_forged[];
#endif
