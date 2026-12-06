#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/words/tests/kit.h"

static const uint8_t counting[WORDS_IDENTITY_BYTES] = {0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef,
                                                      0xf0, 0xe1, 0xd2, 0xc3, 0xb4, 0xa5, 0x96, 0x87};

static void t_a_uuid_is_lower_case_hex_in_five_dashed_groups(ctest_t *test) {
    words_put_uuid(kit_begin(), KIT_KEY, counting);
    CHECK_EQ_STR(test, kit_end(), "01234567-89ab-cdef-f0e1-d2c3b4a59687");
}

static void t_a_uuid_of_extreme_bytes_keeps_both_nibbles(ctest_t *test) {
    uint8_t identity[WORDS_IDENTITY_BYTES];
    memset(identity, 0xff, sizeof identity);
    words_put_uuid(kit_begin(), KIT_KEY, identity);
    CHECK_EQ_STR(test, kit_end(), "ffffffff-ffff-ffff-ffff-ffffffffffff");
    memset(identity, 0, sizeof identity);
    words_put_uuid(kit_begin(), KIT_KEY, identity);
    CHECK_EQ_STR(test, kit_end(), "00000000-0000-0000-0000-000000000000");
}

static void t_the_uuid_text_needs_its_bytes(ctest_t *test) {
    char shown[WORDS_UUID_BYTES];
    CHECK_EQ_U64(test, words_uuid_text(counting, shown, WORDS_UUID_BYTES - 1), 0);
    CHECK_EQ_U64(test, words_uuid_text(counting, NULL, sizeof shown), 0);
    CHECK_EQ_U64(test, words_uuid_text(NULL, shown, sizeof shown), 0);
    CHECK_EQ_U64(test, words_uuid_text(counting, shown, sizeof shown), WORDS_UUID_BYTES);
    CHECK_EQ_MEM(test, shown, WORDS_UUID_BYTES, "01234567-89ab-cdef-f0e1-d2c3b4a59687", WORDS_UUID_BYTES);
}

static void t_a_uuid_cell_carries_the_key(ctest_t *test) {
    words_put_uuid(kit_begin(), KIT_KEY, counting);
    kit_end();
    CHECK_EQ_U64(test, kit_cells_bytes(), 7u + WORDS_UUID_BYTES);
    CHECK_EQ_U64(test, kit_cells()[3], ROWS_TAG_TEXT);
    CHECK_EQ_U64(test, kit_cells()[4], KIT_KEY);
    CHECK_EQ_U64(test, kit_cells()[5], WORDS_UUID_BYTES);
}

CTEST_SUITE("words_uuid",
    {"a_uuid_is_lower_case_hex_in_five_dashed_groups", t_a_uuid_is_lower_case_hex_in_five_dashed_groups},
    {"a_uuid_of_extreme_bytes_keeps_both_nibbles", t_a_uuid_of_extreme_bytes_keeps_both_nibbles},
    {"the_uuid_text_needs_its_bytes", t_the_uuid_text_needs_its_bytes},
    {"a_uuid_cell_carries_the_key", t_a_uuid_cell_carries_the_key})
