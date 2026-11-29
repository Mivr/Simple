#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/base/kit/kit.h"

static const uint32_t k_samples[] = {1u, 7u, 0x40u, 0x80u, 0x1234u, 0x40404040u, 0x80808080u, 0xDEADBEEFu, 0xFFFFFFFFu};

enum { N_SAMPLES = sizeof k_samples / sizeof k_samples[0], VERSION_BYTE = 6, VARIANT_BYTE = 8 };

static bool parse(uint8_t id[CLUB_ID_BYTES], const char *text) {
    return club_id_from_uuid_text(id, text, strlen(text));
}

static void t_from_u32_stores_the_number_little_endian_in_bytes_0_to_3(ctest_t *t) {
    uint8_t id[CLUB_ID_BYTES];
    static const uint8_t want[CLUB_ID_BYTES] = {0x04, 0x03, 0x02, 0x01};
    club_id_from_u32(id, 0x01020304u);
    CHECK_EQ_MEM(t, id, sizeof id, want, sizeof want);
}

static void t_from_u32_zeroes_bytes_4_to_15_whatever_they_held(ctest_t *t) {
    uint8_t id[CLUB_ID_BYTES];
    static const uint8_t want[CLUB_ID_BYTES] = {0xFF, 0xFF, 0xFF, 0xFF};
    memset(id, 0xA5, sizeof id);
    club_id_from_u32(id, 0xFFFFFFFFu);
    CHECK_EQ_MEM(t, id, sizeof id, want, sizeof want);
}

static void t_from_u32_of_zero_is_the_all_zero_id(ctest_t *t) {
    uint8_t id[CLUB_ID_BYTES];
    static const uint8_t zero[CLUB_ID_BYTES];
    memset(id, 0x5A, sizeof id);
    club_id_from_u32(id, 0);
    CHECK_EQ_MEM(t, id, sizeof id, zero, sizeof zero);
}

static void t_from_u32_keeps_bytes_6_and_8_zero_so_never_a_v4_or_v8_uuid(ctest_t *t) {
    uint8_t id[CLUB_ID_BYTES];
    size_t i;
    for (i = 0; i < N_SAMPLES; i++) {
        club_id_from_u32(id, k_samples[i]);
        CHECK_EQ_U64(t, id[VERSION_BYTE] >> 4, 0);
        CHECK_EQ_U64(t, id[VARIANT_BYTE] & 0xC0u, 0);
    }
}

static void t_from_u32_with_a_null_id_writes_nothing(ctest_t *t) {
    club_id_from_u32(NULL, 5);
    CHECK(t, true);
}

static void t_to_u32_gives_back_every_number_from_u32_stored(ctest_t *t) {
    uint8_t id[CLUB_ID_BYTES];
    uint32_t n;
    size_t i;
    for (i = 0; i < N_SAMPLES; i++) {
        n = 0;
        club_id_from_u32(id, k_samples[i]);
        CHECK(t, club_id_to_u32(id, &n));
        CHECK_EQ_U64(t, n, k_samples[i]);
    }
}

static void t_to_u32_refuses_the_zero_id(ctest_t *t) {
    uint8_t id[CLUB_ID_BYTES] = {0};
    uint32_t n = 99;
    CHECK(t, !club_id_to_u32(id, &n));
    CHECK_EQ_U64(t, n, 99);
}

static void t_to_u32_refuses_any_nonzero_byte_from_4_to_15(ctest_t *t) {
    uint8_t id[CLUB_ID_BYTES];
    uint32_t n = 99;
    size_t i;
    for (i = 4; i < CLUB_ID_BYTES; i++) {
        club_id_from_u32(id, 42);
        id[i] = 1;
        CHECK(t, !club_id_to_u32(id, &n));
    }
    CHECK_EQ_U64(t, n, 99);
}

static void t_to_u32_refuses_a_v4_and_a_v8_uuid(ctest_t *t) {
    uint8_t id[CLUB_ID_BYTES];
    uint32_t n = 99;
    CHECK(t, parse(id, "6f1c2b8e-3d4a-4e5f-9a0b-1c2d3e4f5a6b"));
    CHECK(t, !club_id_to_u32(id, &n));
    CHECK(t, parse(id, "00000001-0000-8000-8000-000000000000"));
    CHECK(t, !club_id_to_u32(id, &n));
    CHECK_EQ_U64(t, n, 99);
}

static void t_to_u32_refuses_null_arguments(ctest_t *t) {
    uint8_t id[CLUB_ID_BYTES];
    uint32_t n = 0;
    club_id_from_u32(id, 3);
    CHECK(t, !club_id_to_u32(NULL, &n));
    CHECK(t, !club_id_to_u32(id, NULL));
    CHECK_EQ_U64(t, n, 0);
}

CTEST_SUITE("kit_id",
    {"from_u32_stores_the_number_little_endian_in_bytes_0_to_3",
     t_from_u32_stores_the_number_little_endian_in_bytes_0_to_3},
    {"from_u32_zeroes_bytes_4_to_15_whatever_they_held", t_from_u32_zeroes_bytes_4_to_15_whatever_they_held},
    {"from_u32_of_zero_is_the_all_zero_id", t_from_u32_of_zero_is_the_all_zero_id},
    {"from_u32_keeps_bytes_6_and_8_zero_so_never_a_v4_or_v8_uuid",
     t_from_u32_keeps_bytes_6_and_8_zero_so_never_a_v4_or_v8_uuid},
    {"from_u32_with_a_null_id_writes_nothing", t_from_u32_with_a_null_id_writes_nothing},
    {"to_u32_gives_back_every_number_from_u32_stored", t_to_u32_gives_back_every_number_from_u32_stored},
    {"to_u32_refuses_the_zero_id", t_to_u32_refuses_the_zero_id},
    {"to_u32_refuses_any_nonzero_byte_from_4_to_15", t_to_u32_refuses_any_nonzero_byte_from_4_to_15},
    {"to_u32_refuses_a_v4_and_a_v8_uuid", t_to_u32_refuses_a_v4_and_a_v8_uuid},
    {"to_u32_refuses_null_arguments", t_to_u32_refuses_null_arguments})
