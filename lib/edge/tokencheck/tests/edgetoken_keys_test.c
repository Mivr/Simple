#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/tokencheck/tests/edgefx.h"

enum { STORED_ISSUER_ROOM = SIGNIN_HOST_MAX, KID_LEN_PAST_ROOM = 200 };

static keyset_key_t *record_of(size_t index) { return &edgefx_keys()->store.key[index]; }

static void store_issuer(const char *host) {
    signin_store *keys = edgefx_keys();
    size_t len = strlen(host);
    memset(keys->issuer, 0, sizeof keys->issuer);
    memcpy(keys->issuer, host, len);
    keys->issuer_bytes = (uint16_t)len;
}

static void t_keys_of_the_configured_issuer_host_are_used(ctest_t *test) {
    CHECK_EQ_U64(test, edgefx_keys()->issuer_bytes, strlen("club-team.example.net"));
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_OK);
}

static void t_keys_of_another_issuer_are_no_keys(ctest_t *test) {
    store_issuer("club-team.example.org");
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
    store_issuer("club-team.example.ne");
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
    store_issuer("club-team.example.net.");
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
    store_issuer("");
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
}

static void t_the_stored_issuer_is_compared_byte_for_byte_without_case_folding(ctest_t *test) {
    store_issuer("Club-team.example.net");
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
    store_issuer("https://club-team.example.net");
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
    store_issuer("club-team.example.net");
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_OK);
}

static void t_an_issuer_length_above_253_is_no_keys_and_never_read(ctest_t *test) {
    signin_store *keys = edgefx_keys();
    memset(keys->issuer_pad, 'x', sizeof keys->issuer_pad);
    keys->issuer_bytes = STORED_ISSUER_ROOM + 1;
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
    keys->issuer_bytes = UINT16_MAX;
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
    memset(keys->issuer, 'a', sizeof keys->issuer);
    keys->issuer_bytes = STORED_ISSUER_ROOM;
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
}

static void t_a_store_of_zero_keys_or_more_than_four_is_no_keys(ctest_t *test) {
    keyset_store_t *store = &edgefx_keys()->store;
    store->n_keys = 0;
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
    store->n_keys = KEYSET_KEYS_CAP + 1;
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
    store->n_keys = UINT32_MAX;
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
}

static void t_the_largest_store_of_four_keys_finds_the_last(ctest_t *test) {
    keyset_store_t *store = &edgefx_keys()->store;
    CHECK(test, edgefx_put_key(EDGEFX_KEY_2048, "a0a0a0a0", edgefx_n_attacker, sizeof edgefx_n_attacker));
    CHECK(test, edgefx_put_key(KEYSET_KEYS_CAP - 1, edgefx_kid_2048, edgefx_n_k2048, sizeof edgefx_n_k2048));
    store->n_keys = KEYSET_KEYS_CAP;
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_OK);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_4096), EDGETOKEN_OK);
    store->n_keys = KEYSET_KEYS_CAP - 1;
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_KID_UNKNOWN);
}

static void t_a_key_rotated_out_is_kid_unknown(ctest_t *test) {
    keyset_store_t *store = &edgefx_keys()->store;
    store->key[EDGEFX_KEY_2048] = store->key[EDGEFX_KEY_4096];
    store->n_keys = 1;
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_4096), EDGETOKEN_OK);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_KID_UNKNOWN);
    CHECK_EQ_STR(test, edgefx_result()->kid, edgefx_kid_2048);
}

static void t_a_record_with_a_modulus_length_above_512_is_kid_unknown(ctest_t *test) {
    record_of(EDGEFX_KEY_2048)->key.n_len = RS256_MODULUS_MAX_BYTES + 1;
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_KID_UNKNOWN);
    record_of(EDGEFX_KEY_2048)->key.n_len = UINT16_MAX;
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_KID_UNKNOWN);
    CHECK_EQ_I64(test, edgetoken_class(EDGETOKEN_E_KID_UNKNOWN), EDGETOKEN_UNCHECKABLE);
}

static void t_a_record_with_a_damaged_modulus_is_signature(ctest_t *test) {
    keyset_key_t *record = record_of(EDGEFX_KEY_2048);
    record->key.n_len = RS256_MODULUS_MIN_BYTES - 1;
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_SIGNATURE);
    record->key.n_len = 0;
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_SIGNATURE);
    record->key.n_len = RS256_MODULUS_MAX_BYTES;
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_SIGNATURE);
    CHECK(test, edgefx_put_key(EDGEFX_KEY_2048, edgefx_kid_2048, edgefx_n_k2048, sizeof edgefx_n_k2048));
    record->key.n[sizeof edgefx_n_k2048 - 1] ^= 1;
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_SIGNATURE);
    record->key.n[sizeof edgefx_n_k2048 - 1] ^= 1;
    record->key.n[0] = 0;
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_SIGNATURE);
}

static void t_a_record_with_a_damaged_exponent_or_reserved_byte_is_signature(ctest_t *test) {
    const uint32_t exponents[] = {0, 1, 2, 65536, UINT32_MAX - 1};
    keyset_key_t *record = record_of(EDGEFX_KEY_2048);
    for (size_t index = 0; index < sizeof exponents / sizeof exponents[0]; index++) {
        record->key.e = exponents[index];
        CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_SIGNATURE);
    }
    record->key.e = 3;
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_SIGNATURE);
    record->key.e = 65537;
    record->key.reserved[1] = 1;
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_SIGNATURE);
}

static void t_a_record_with_a_kid_length_past_its_room_never_matches(ctest_t *test) {
    record_of(EDGEFX_KEY_LONG)->kid_len = KID_LEN_PAST_ROOM;
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_KID_LONG), EDGETOKEN_E_KID_UNKNOWN);
    record_of(EDGEFX_KEY_LONG)->kid_len = UINT8_MAX;
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_KID_LONG), EDGETOKEN_E_KID_UNKNOWN);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_OK);
}

CTEST_SUITE("edgetoken_keys", {"keys_of_the_configured_issuer_host_are_used", t_keys_of_the_configured_issuer_host_are_used},
            {"keys_of_another_issuer_are_no_keys", t_keys_of_another_issuer_are_no_keys},
            {"the_stored_issuer_is_compared_byte_for_byte_without_case_folding",
             t_the_stored_issuer_is_compared_byte_for_byte_without_case_folding},
            {"an_issuer_length_above_253_is_no_keys_and_never_read", t_an_issuer_length_above_253_is_no_keys_and_never_read},
            {"a_store_of_zero_keys_or_more_than_four_is_no_keys", t_a_store_of_zero_keys_or_more_than_four_is_no_keys},
            {"the_largest_store_of_four_keys_finds_the_last", t_the_largest_store_of_four_keys_finds_the_last},
            {"a_key_rotated_out_is_kid_unknown", t_a_key_rotated_out_is_kid_unknown},
            {"a_record_with_a_modulus_length_above_512_is_kid_unknown",
             t_a_record_with_a_modulus_length_above_512_is_kid_unknown},
            {"a_record_with_a_damaged_modulus_is_signature", t_a_record_with_a_damaged_modulus_is_signature},
            {"a_record_with_a_damaged_exponent_or_reserved_byte_is_signature",
             t_a_record_with_a_damaged_exponent_or_reserved_byte_is_signature},
            {"a_record_with_a_kid_length_past_its_room_never_matches",
             t_a_record_with_a_kid_length_past_its_room_never_matches})
