#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/rs256/rs256.h"
#include "lib/io/rs256/tests/fixture.h"
#include "lib/io/rs256/tests/vectors.h"

static uint8_t modulus[RS256_MODULUS_MAX_BYTES + 1];
static const uint8_t exponent_65537[] = {0x01, 0x00, 0x01};
static rs256_key_t key;
static rs256_key_t good;

static void fill_modulus(size_t len) {
    memset(modulus, 0x5B, sizeof modulus);
    modulus[0] = 0xC1;
    modulus[len - 1] = 0x0F;
}

static bool key_is_poisoned(const rs256_key_t *target) {
    const uint8_t *bytes = (const uint8_t *)target;
    size_t index;
    for (index = 0; index < sizeof *target; index++) {
        if (bytes[index] != 0xEE) {
            return false;
        }
    }
    return true;
}

static rs256_rc_t set_on_poisoned(rs256_key_t *target, size_t n_len, const uint8_t *e, size_t e_len) {
    memset(target, 0xEE, sizeof *target);
    return rs256_key_set(target, modulus, n_len, e, e_len);
}

static void expect_refused(ctest_t *t, size_t n_len, const uint8_t *e, size_t e_len) {
    CHECK_EQ_I64(t, set_on_poisoned(&key, n_len, e, e_len), RS256_E_KEY);
    CHECK(t, key_is_poisoned(&key));
}

static void t_null_arguments_are_refused_and_leave_the_key_unchanged(ctest_t *t) {
    fill_modulus(256);
    memset(&key, 0xEE, sizeof key);
    CHECK_EQ_I64(t, rs256_key_set(NULL, modulus, 256, exponent_65537, 3), RS256_E_ARG);
    CHECK_EQ_I64(t, rs256_key_set(&key, NULL, 256, exponent_65537, 3), RS256_E_ARG);
    CHECK_EQ_I64(t, rs256_key_set(&key, modulus, 256, NULL, 3), RS256_E_ARG);
    CHECK_EQ_I64(t, rs256_key_set(&key, NULL, 0, NULL, 0), RS256_E_ARG);
    CHECK(t, key_is_poisoned(&key));
}

static void t_modulus_lengths_outside_256_to_512_are_refused(ctest_t *t) {
    fill_modulus(255);
    expect_refused(t, 255, exponent_65537, 3);
    fill_modulus(513);
    expect_refused(t, 513, exponent_65537, 3);
    fill_modulus(128);
    expect_refused(t, 128, exponent_65537, 3);
    expect_refused(t, 0, exponent_65537, 3);
}

static void t_modulus_lengths_from_256_to_512_are_accepted(ctest_t *t) {
    size_t len;
    for (len = RS256_MODULUS_MIN_BYTES; len <= RS256_MODULUS_MAX_BYTES; len++) {
        fill_modulus(len);
        CHECK_EQ_I64(t, set_on_poisoned(&key, len, exponent_65537, 3), RS256_OK);
        CHECK_EQ_U64(t, key.n_len, len);
        CHECK(t, rs256_key_ok(&key));
    }
}

static void t_a_leading_zero_byte_and_an_even_modulus_are_refused(ctest_t *t) {
    fill_modulus(257);
    modulus[0] = 0;
    expect_refused(t, 257, exponent_65537, 3);
    fill_modulus(256);
    modulus[255] = 0x0E;
    expect_refused(t, 256, exponent_65537, 3);
}

static void t_exponent_encodings_outside_one_to_four_bytes_are_refused(ctest_t *t) {
    static const uint8_t five[] = {0x01, 0x00, 0x00, 0x00, 0x01};
    static const uint8_t leading_zero[] = {0x00, 0x01, 0x00, 0x01};
    fill_modulus(256);
    expect_refused(t, 256, five, 5);
    expect_refused(t, 256, exponent_65537, 0);
    expect_refused(t, 256, leading_zero, 4);
}

static void t_exponents_below_three_or_even_are_refused(ctest_t *t) {
    static const uint8_t refused[][4] = {{0x01}, {0x02}, {0x04}, {0x01, 0x00, 0x00}, {0xFF, 0xFF, 0xFF, 0xFE}};
    static const size_t refused_len[] = {1, 1, 1, 3, 4};
    size_t index;
    fill_modulus(256);
    for (index = 0; index < sizeof refused_len / sizeof refused_len[0]; index++) {
        expect_refused(t, 256, refused[index], refused_len[index]);
    }
}

static void t_odd_exponents_from_three_to_the_largest_are_accepted(ctest_t *t) {
    static const uint8_t three[] = {0x03};
    static const uint8_t largest[] = {0xFF, 0xFF, 0xFF, 0xFF};
    fill_modulus(256);
    CHECK_EQ_I64(t, set_on_poisoned(&key, 256, three, 1), RS256_OK);
    CHECK_EQ_U64(t, key.e, 3);
    CHECK_EQ_I64(t, set_on_poisoned(&key, 256, largest, 4), RS256_OK);
    CHECK_EQ_U64(t, key.e, 0xFFFFFFFFU);
    CHECK_EQ_I64(t, set_on_poisoned(&key, 256, exponent_65537, 3), RS256_OK);
    CHECK_EQ_U64(t, key.e, 65537);
}

static void t_the_copy_zeroes_reserved_and_every_byte_after_the_modulus(ctest_t *t) {
    static const uint8_t zeros[RS256_MODULUS_MAX_BYTES] = {0};
    vec_key_t vec = vec_key(VEC_KEY_3072);
    memset(&key, 0xEE, sizeof key);
    CHECK_EQ_I64(t, rs256_key_set(&key, vec.modulus.bytes, vec.modulus.len, vec.exponent.bytes, vec.exponent.len),
                 RS256_OK);
    CHECK_EQ_U64(t, key.n_len, 384);
    CHECK_EQ_U64(t, key.e, 65537);
    CHECK_EQ_U64(t, key.reserved[0], 0);
    CHECK_EQ_U64(t, key.reserved[1], 0);
    CHECK_EQ_MEM(t, key.n, 384, vec.modulus.bytes, vec.modulus.len);
    CHECK_EQ_MEM(t, key.n + 384, RS256_MODULUS_MAX_BYTES - 384, zeros, RS256_MODULUS_MAX_BYTES - 384);
}

static void t_key_ok_accepts_every_fixture_key(ctest_t *t) {
    vec_key_id_t id;
    for (id = VEC_KEY_2048; id < VEC_KEY_COUNT; id++) {
        key = *fixture_key(id);
        CHECK(t, rs256_key_ok(&key));
    }
}

static void t_key_ok_refuses_null_and_every_broken_field(ctest_t *t) {
    good = *fixture_key(VEC_KEY_2048);
    key = good;
    CHECK(t, !rs256_key_ok(NULL));
    key.n[256] = 1;
    CHECK(t, !rs256_key_ok(&key));
    key = good;
    key.n[RS256_MODULUS_MAX_BYTES - 1] = 1;
    CHECK(t, !rs256_key_ok(&key));
    key = good;
    key.reserved[1] = 1;
    CHECK(t, !rs256_key_ok(&key));
    key = good;
    key.n_len = 255;
    CHECK(t, !rs256_key_ok(&key));
    key = good;
    key.n_len = 513;
    CHECK(t, !rs256_key_ok(&key));
}

static void t_key_ok_refuses_a_bad_modulus_or_exponent(ctest_t *t) {
    good = *fixture_key(VEC_KEY_2048);
    key = good;
    key.n[0] = 0;
    CHECK(t, !rs256_key_ok(&key));
    key = good;
    key.n[255] ^= 1;
    CHECK(t, !rs256_key_ok(&key));
    key = good;
    key.e = 1;
    CHECK(t, !rs256_key_ok(&key));
    key.e = 65536;
    CHECK(t, !rs256_key_ok(&key));
    key.e = 0;
    CHECK(t, !rs256_key_ok(&key));
}

CTEST_SUITE("rs256_key", {"null_arguments_are_refused_and_leave_the_key_unchanged",
                          t_null_arguments_are_refused_and_leave_the_key_unchanged},
            {"modulus_lengths_outside_256_to_512_are_refused", t_modulus_lengths_outside_256_to_512_are_refused},
            {"modulus_lengths_from_256_to_512_are_accepted", t_modulus_lengths_from_256_to_512_are_accepted},
            {"a_leading_zero_byte_and_an_even_modulus_are_refused",
             t_a_leading_zero_byte_and_an_even_modulus_are_refused},
            {"exponent_encodings_outside_one_to_four_bytes_are_refused",
             t_exponent_encodings_outside_one_to_four_bytes_are_refused},
            {"exponents_below_three_or_even_are_refused", t_exponents_below_three_or_even_are_refused},
            {"odd_exponents_from_three_to_the_largest_are_accepted",
             t_odd_exponents_from_three_to_the_largest_are_accepted},
            {"the_copy_zeroes_reserved_and_every_byte_after_the_modulus",
             t_the_copy_zeroes_reserved_and_every_byte_after_the_modulus},
            {"key_ok_accepts_every_fixture_key", t_key_ok_accepts_every_fixture_key},
            {"key_ok_refuses_null_and_every_broken_field", t_key_ok_refuses_null_and_every_broken_field},
            {"key_ok_refuses_a_bad_modulus_or_exponent", t_key_ok_refuses_a_bad_modulus_or_exponent})
