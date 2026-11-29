#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/access/tokencheck/tests/tkfx.h"

enum { BITS_PER_BYTE = 8, SIG_2048 = 256 };

static uint8_t g_sig[TOKENCHECK_SIGNATURE_MAX + 2];

static tokencheck_verdict_t with_signature_bytes(tkfx_token_t id, size_t len, uint8_t fill) {
    memset(g_sig, fill, sizeof g_sig);
    tkfx_begin(id);
    tkfx_replace_raw(TKFX_SIGNATURE, g_sig, len);
    return tkfx_check_edit();
}

static void t_a_token_signed_by_a_key_outside_the_store_is_signature(ctest_t *t) {
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_FORGED_ATTACKER), TOKENCHECK_E_SIGNATURE);
}

static void t_a_key_embedded_in_the_header_is_never_used(ctest_t *t) {
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_FORGED_EMBEDDED_JWK), TOKENCHECK_E_SIGNATURE);
}

static void t_a_stored_kid_holding_another_key_is_signature(ctest_t *t) {
    CHECK(t, tkfx_put_key(TKFX_KEY_2048, tkfx_kid_2048, tkfx_n_attacker, sizeof tkfx_n_attacker));
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_OK_2048), TOKENCHECK_E_SIGNATURE);
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_FORGED_ATTACKER), TOKENCHECK_OK);
    CHECK(t, tkfx_put_key(TKFX_KEY_2048, tkfx_kid_2048, tkfx_n_k4096, sizeof tkfx_n_k4096));
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_OK_2048), TOKENCHECK_E_SIGNATURE);
}

static void t_a_stored_key_that_rs256_refuses_is_signature(ctest_t *t) {
    tkfx_keys()->key[TKFX_KEY_2048].key.n_len = RS256_MODULUS_MIN_BYTES - 1;
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_OK_2048), TOKENCHECK_E_SIGNATURE);
}

static void t_a_signature_moved_from_another_token_is_signature(ctest_t *t) {
    tkfx_begin(TKFX_OK_AUD_STRING);
    tkfx_replace(TKFX_SIGNATURE, tkfx_segment(TKFX_OK_2048, TKFX_SIGNATURE));
    CHECK_EQ_I64(t, tkfx_check_edit(), TOKENCHECK_E_SIGNATURE);
    tkfx_begin(TKFX_OK_2048);
    tkfx_replace(TKFX_SIGNATURE, tkfx_segment(TKFX_OK_2048, TKFX_SIGNATURE));
    CHECK_EQ_I64(t, tkfx_check_edit(), TOKENCHECK_OK);
}

static void t_a_signature_of_255_or_257_bytes_is_signature(ctest_t *t) {
    CHECK_EQ_I64(t, with_signature_bytes(TKFX_OK_2048, SIG_2048 - 1, 0x11), TOKENCHECK_E_SIGNATURE);
    CHECK_EQ_I64(t, with_signature_bytes(TKFX_OK_2048, SIG_2048 + 1, 0x11), TOKENCHECK_E_SIGNATURE);
    CHECK_EQ_I64(t, with_signature_bytes(TKFX_OK_2048, 1, 0x11), TOKENCHECK_E_SIGNATURE);
}

static void t_a_signature_above_512_bytes_is_signature_before_any_key_use(ctest_t *t) {
    CHECK_EQ_I64(t, with_signature_bytes(TKFX_OK_4096, TOKENCHECK_SIGNATURE_MAX, 0x11), TOKENCHECK_E_SIGNATURE);
    CHECK_EQ_I64(t, with_signature_bytes(TKFX_OK_4096, TOKENCHECK_SIGNATURE_MAX + 1, 0x11), TOKENCHECK_E_SIGNATURE);
}

static void t_a_signature_of_zeros_or_of_the_modulus_is_signature(ctest_t *t) {
    CHECK_EQ_I64(t, with_signature_bytes(TKFX_OK_2048, SIG_2048, 0x00), TOKENCHECK_E_SIGNATURE);
    CHECK_EQ_I64(t, with_signature_bytes(TKFX_OK_2048, SIG_2048, 0xFF), TOKENCHECK_E_SIGNATURE);
    tkfx_begin(TKFX_OK_2048);
    tkfx_replace_raw(TKFX_SIGNATURE, tkfx_n_k2048, sizeof tkfx_n_k2048);
    CHECK_EQ_I64(t, tkfx_check_edit(), TOKENCHECK_E_SIGNATURE);
}

static void t_one_flipped_bit_anywhere_never_passes(ctest_t *t) {
    core_str_t token = tkfx_token(TKFX_OK_2048);
    size_t failures = 0;
    for (size_t at = 0; at < token.len; at++) {
        tkfx_begin(TKFX_OK_2048);
        tkfx_set_byte(at, (char)(token.ptr[at] ^ (1 << (at % BITS_PER_BYTE))));
        failures += tkfx_check_edit() != TOKENCHECK_OK;
    }
    CHECK_EQ_U64(t, failures, token.len);
}

static void t_one_changed_character_of_the_signature_is_signature(ctest_t *t) {
    core_str_t sig = tkfx_segment(TKFX_OK_2048, TKFX_SIGNATURE);
    size_t start = tkfx_token(TKFX_OK_2048).len - sig.len;
    size_t signature_verdicts = 0;
    for (size_t at = 0; at + 1 < sig.len; at++) {
        tkfx_begin(TKFX_OK_2048);
        tkfx_set_byte(start + at, sig.ptr[at] == 'A' ? 'B' : 'A');
        signature_verdicts += tkfx_check_edit() == TOKENCHECK_E_SIGNATURE;
    }
    CHECK_EQ_U64(t, signature_verdicts, sig.len - 1);
}

static void t_unused_bits_set_in_the_last_signature_character_is_signature(ctest_t *t) {
    core_str_t token = tkfx_token(TKFX_OK_2048);
    char last = token.ptr[token.len - 1];
    tkfx_begin(TKFX_OK_2048);
    tkfx_set_byte(token.len - 1, (char)(last == 'z' ? 'y' : last + 1));
    CHECK_EQ_I64(t, tkfx_check_edit(), TOKENCHECK_E_SIGNATURE);
}

static void t_the_signed_part_is_header_dot_payload_exactly(ctest_t *t) {
    tkfx_begin(TKFX_OK_2048);
    tkfx_replace(TKFX_PAYLOAD, tkfx_segment(TKFX_OK_AUD_STRING, TKFX_PAYLOAD));
    CHECK_EQ_I64(t, tkfx_check_edit(), TOKENCHECK_E_SIGNATURE);
    tkfx_begin(TKFX_OK_2048);
    tkfx_replace(TKFX_HEADER, tkfx_segment(TKFX_OK_JKU_IGNORED, TKFX_HEADER));
    CHECK_EQ_I64(t, tkfx_check_edit(), TOKENCHECK_E_SIGNATURE);
}

CTEST_SUITE("tokencheck_signature",
            {"a_token_signed_by_a_key_outside_the_store_is_signature",
             t_a_token_signed_by_a_key_outside_the_store_is_signature},
            {"a_key_embedded_in_the_header_is_never_used", t_a_key_embedded_in_the_header_is_never_used},
            {"a_stored_kid_holding_another_key_is_signature", t_a_stored_kid_holding_another_key_is_signature},
            {"a_stored_key_that_rs256_refuses_is_signature", t_a_stored_key_that_rs256_refuses_is_signature},
            {"a_signature_moved_from_another_token_is_signature", t_a_signature_moved_from_another_token_is_signature},
            {"a_signature_of_255_or_257_bytes_is_signature", t_a_signature_of_255_or_257_bytes_is_signature},
            {"a_signature_above_512_bytes_is_signature_before_any_key_use",
             t_a_signature_above_512_bytes_is_signature_before_any_key_use},
            {"a_signature_of_zeros_or_of_the_modulus_is_signature", t_a_signature_of_zeros_or_of_the_modulus_is_signature},
            {"one_flipped_bit_anywhere_never_passes", t_one_flipped_bit_anywhere_never_passes},
            {"one_changed_character_of_the_signature_is_signature",
             t_one_changed_character_of_the_signature_is_signature},
            {"unused_bits_set_in_the_last_signature_character_is_signature",
             t_unused_bits_set_in_the_last_signature_character_is_signature},
            {"the_signed_part_is_header_dot_payload_exactly", t_the_signed_part_is_header_dot_payload_exactly})
