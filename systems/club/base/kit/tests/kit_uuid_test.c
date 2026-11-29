#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/base/kit/kit.h"

static const char k_lower[] = "6f1c2b8e-3d4a-4e5f-9a0b-1c2d3e4f5a6b";
static const char k_upper[] = "6F1C2B8E-3D4A-4E5F-9A0B-1C2D3E4F5A6B";
static const char k_mixed[] = "6f1C2b8E-3d4A-4e5F-9a0B-1c2D3e4F5a6B";
static const uint8_t k_bytes[CLUB_ID_BYTES] = {0x6f, 0x1c, 0x2b, 0x8e, 0x3d, 0x4a, 0x4e, 0x5f,
                                               0x9a, 0x0b, 0x1c, 0x2d, 0x3e, 0x4f, 0x5a, 0x6b};

enum { TEXT_BYTES = 36 };

static bool parse(uint8_t id[CLUB_ID_BYTES], const char *text) {
    return club_id_from_uuid_text(id, text, strlen(text));
}

static bool refused_untouched(const char *text, size_t len) {
    uint8_t id[CLUB_ID_BYTES];
    uint8_t before[CLUB_ID_BYTES];
    memset(id, 0xA5, sizeof id);
    memcpy(before, id, sizeof id);
    if (club_id_from_uuid_text(id, text, len)) return false;
    return memcmp(id, before, sizeof id) == 0;
}

static bool refused_with_char_at(size_t at, char c) {
    char text[sizeof k_lower];
    memcpy(text, k_lower, sizeof text);
    text[at] = c;
    return refused_untouched(text, TEXT_BYTES);
}

static void t_from_text_reads_canonical_lower_case(ctest_t *t) {
    uint8_t id[CLUB_ID_BYTES];
    CHECK(t, parse(id, k_lower));
    CHECK_EQ_MEM(t, id, sizeof id, k_bytes, sizeof k_bytes);
}

static void t_from_text_accepts_upper_and_mixed_case_hex(ctest_t *t) {
    uint8_t id[CLUB_ID_BYTES];
    CHECK(t, parse(id, k_upper));
    CHECK_EQ_MEM(t, id, sizeof id, k_bytes, sizeof k_bytes);
    memset(id, 0, sizeof id);
    CHECK(t, parse(id, k_mixed));
    CHECK_EQ_MEM(t, id, sizeof id, k_bytes, sizeof k_bytes);
}

static void t_from_text_reads_only_len_bytes(ctest_t *t) {
    uint8_t id[CLUB_ID_BYTES];
    char text[64];
    memcpy(text, k_lower, TEXT_BYTES);
    memcpy(text + TEXT_BYTES, "trailing", 9);
    CHECK(t, club_id_from_uuid_text(id, text, TEXT_BYTES));
    CHECK_EQ_MEM(t, id, sizeof id, k_bytes, sizeof k_bytes);
}

static void t_from_text_refuses_every_length_but_36(ctest_t *t) {
    CHECK(t, refused_untouched(k_lower, 35));
    CHECK(t, refused_untouched(k_lower, 37));
    CHECK(t, refused_untouched(k_lower, 0));
    CHECK(t, refused_untouched("6f1c2b8e3d4a4e5f9a0b1c2d3e4f5a6b", 32));
}

static void t_from_text_refuses_a_missing_or_moved_dash(ctest_t *t) {
    CHECK(t, refused_with_char_at(8, 'a'));
    CHECK(t, refused_with_char_at(13, '0'));
    CHECK(t, refused_with_char_at(18, 'f'));
    CHECK(t, refused_with_char_at(23, '9'));
    CHECK(t, refused_untouched("6f1c2b8-e3d4a-4e5f-9a0b-1c2d3e4f5a6b", TEXT_BYTES));
    CHECK(t, refused_with_char_at(0, '-'));
}

static void t_from_text_refuses_any_byte_that_is_not_hex(ctest_t *t) {
    CHECK(t, refused_with_char_at(0, 'g'));
    CHECK(t, refused_with_char_at(35, 'G'));
    CHECK(t, refused_with_char_at(9, ' '));
    CHECK(t, refused_with_char_at(20, '\0'));
    CHECK(t, refused_with_char_at(30, '+'));
    CHECK(t, refused_with_char_at(31, '_'));
    CHECK(t, refused_with_char_at(1, (char)0xC3));
}

static void t_from_text_refuses_braces_and_urn_forms(ctest_t *t) {
    CHECK(t, refused_untouched("{6f1c2b8e-3d4a-4e5f-9a0b-1c2d3e4f5a6b}", 38));
    CHECK(t, refused_untouched("{6f1c2b8e-3d4a-4e5f-9a0b-1c2d3e4f5a}", TEXT_BYTES));
    CHECK(t, refused_untouched("urn:uuid:6f1c2b8e-3d4a-4e5f-9a0b-1c2d3e4f5a6b", 45));
}

static void t_from_text_refuses_null_arguments(ctest_t *t) {
    uint8_t id[CLUB_ID_BYTES];
    CHECK(t, !club_id_from_uuid_text(NULL, k_lower, TEXT_BYTES));
    CHECK(t, !club_id_from_uuid_text(id, NULL, TEXT_BYTES));
}

static void t_to_text_writes_canonical_lower_case_and_a_nul(ctest_t *t) {
    char text[64];
    memset(text, 'x', sizeof text);
    CHECK_EQ_U64(t, club_id_to_uuid_text(k_bytes, text, sizeof text), TEXT_BYTES);
    CHECK_EQ_STR(t, text, k_lower);
    CHECK_EQ_U64(t, (unsigned char)text[TEXT_BYTES + 1], 'x');
}

static void t_to_text_needs_room_for_36_bytes_and_the_nul(ctest_t *t) {
    char text[TEXT_BYTES + 1];
    char before[TEXT_BYTES + 1];
    memset(text, 'x', sizeof text);
    memcpy(before, text, sizeof text);
    CHECK_EQ_U64(t, club_id_to_uuid_text(k_bytes, text, TEXT_BYTES), 0);
    CHECK_EQ_MEM(t, text, sizeof text, before, sizeof before);
    CHECK_EQ_U64(t, club_id_to_uuid_text(k_bytes, text, TEXT_BYTES + 1), TEXT_BYTES);
    CHECK_EQ_STR(t, text, k_lower);
}

static void t_to_text_refuses_null_arguments(ctest_t *t) {
    char text[TEXT_BYTES + 1];
    CHECK_EQ_U64(t, club_id_to_uuid_text(NULL, text, sizeof text), 0);
    CHECK_EQ_U64(t, club_id_to_uuid_text(k_bytes, NULL, sizeof text), 0);
}

static void t_every_id_round_trips_through_text(ctest_t *t) {
    uint8_t id[CLUB_ID_BYTES];
    uint8_t back[CLUB_ID_BYTES];
    char text[TEXT_BYTES + 1];
    unsigned fill;
    for (fill = 0; fill < 256; fill += 17) {
        memset(id, (int)fill, sizeof id);
        id[15] = (uint8_t)(255u - fill);
        CHECK_EQ_U64(t, club_id_to_uuid_text(id, text, sizeof text), TEXT_BYTES);
        CHECK(t, club_id_from_uuid_text(back, text, TEXT_BYTES));
        CHECK_EQ_MEM(t, back, sizeof back, id, sizeof id);
    }
}

static void t_an_id_from_u32_prints_with_the_number_first_and_zeros_after(ctest_t *t) {
    uint8_t id[CLUB_ID_BYTES];
    char text[TEXT_BYTES + 1];
    club_id_from_u32(id, 0x01020304u);
    CHECK_EQ_U64(t, club_id_to_uuid_text(id, text, sizeof text), TEXT_BYTES);
    CHECK_EQ_STR(t, text, "04030201-0000-0000-0000-000000000000");
}

CTEST_SUITE("kit_uuid",
    {"from_text_reads_canonical_lower_case", t_from_text_reads_canonical_lower_case},
    {"from_text_accepts_upper_and_mixed_case_hex", t_from_text_accepts_upper_and_mixed_case_hex},
    {"from_text_reads_only_len_bytes", t_from_text_reads_only_len_bytes},
    {"from_text_refuses_every_length_but_36", t_from_text_refuses_every_length_but_36},
    {"from_text_refuses_a_missing_or_moved_dash", t_from_text_refuses_a_missing_or_moved_dash},
    {"from_text_refuses_any_byte_that_is_not_hex", t_from_text_refuses_any_byte_that_is_not_hex},
    {"from_text_refuses_braces_and_urn_forms", t_from_text_refuses_braces_and_urn_forms},
    {"from_text_refuses_null_arguments", t_from_text_refuses_null_arguments},
    {"to_text_writes_canonical_lower_case_and_a_nul", t_to_text_writes_canonical_lower_case_and_a_nul},
    {"to_text_needs_room_for_36_bytes_and_the_nul", t_to_text_needs_room_for_36_bytes_and_the_nul},
    {"to_text_refuses_null_arguments", t_to_text_refuses_null_arguments},
    {"every_id_round_trips_through_text", t_every_id_round_trips_through_text},
    {"an_id_from_u32_prints_with_the_number_first_and_zeros_after",
     t_an_id_from_u32_prints_with_the_number_first_and_zeros_after})
