#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/argcode/argcode.h"
#include "systems/money/bank/wallet/wallet.h"

static core_str_t text(const char *value) {
    return core_str_from_cstr(value);
}

static bool iban_ok(const char *value) {
    return argcode_iban_valid(text(value));
}

static void t_valid_invented_ibans_of_several_countries_pass(ctest_t *test) {
    CHECK(test, iban_ok("BG95EXMP12341012345678"));
    CHECK(test, iban_ok("BG73TEST56781098765432"));
    CHECK(test, iban_ok("DE40000011112222333344"));
    CHECK(test, iban_ok("NL71QQQQ0000004321"));
    CHECK(test, iban_ok("GB72ZZZZ00000012345678"));
    CHECK(test, iban_ok("FR94XMPL0000000123456789ABC"));
    CHECK(test, iban_ok("AT070000099999012345"));
    CHECK(test, iban_ok("MT10ZZZZ0000000000000000ABCDEF123"));
}

static void t_the_shortest_and_longest_ibans_pass(ctest_t *test) {
    CHECK(test, iban_ok("NO63XMPL0012345"));
    CHECK(test, iban_ok("LC65QQQQ00000000000000000000000000"));
}

static void t_a_length_outside_15_to_34_fails(ctest_t *test) {
    CHECK(test, !iban_ok("NO63XMPL001234"));
    CHECK(test, !iban_ok("LC65QQQQ000000000000000000000000000"));
    CHECK(test, !iban_ok(""));
}

static void t_a_wrong_check_number_fails(ctest_t *test) {
    CHECK(test, !iban_ok("BG96EXMP12341012345678"));
    CHECK(test, !iban_ok("BG95EXMP12341012345679"));
    CHECK(test, !iban_ok("BG59EXMP12341012345678"));
}

static void t_a_bad_country_check_digits_or_body_fails(ctest_t *test) {
    CHECK(test, !iban_ok("bg95EXMP12341012345678"));
    CHECK(test, !iban_ok("B195EXMP12341012345678"));
    CHECK(test, !iban_ok("BGX5EXMP12341012345678"));
    CHECK(test, !iban_ok("BG95exmp12341012345678"));
    CHECK(test, !iban_ok("BG95 EXMP1234101234567"));
    CHECK(test, !iban_ok("BG95EXMP1234-012345678"));
}

static void t_a_null_text_fails(ctest_t *test) {
    core_str_t missing = {NULL, 22};
    CHECK(test, !argcode_iban_valid(missing));
}

static size_t round_trip(const char *given, char *written, size_t cap) {
    uint8_t account[BANK_ID_BYTES];
    if (!wallet_id_from_text(text(given), account)) return 0;
    return wallet_id_to_text(account, written, cap);
}

static void t_a_uuid_in_either_case_round_trips_to_lower_case(ctest_t *test) {
    char written[WALLET_ID_TEXT_MAX + 1];
    CHECK_EQ_U64(test, round_trip("3b1f0c2e-8a47-4d55-b0c1-2e3f4a5b6c7d", written, sizeof written), 36);
    CHECK_EQ_STR(test, written, "3b1f0c2e-8a47-4d55-b0c1-2e3f4a5b6c7d");
    CHECK_EQ_U64(test, round_trip("9D2E4F60-1A2B-4C3D-8E9F-0A1B2C3D4E5F", written, sizeof written), 36);
    CHECK_EQ_STR(test, written, "9d2e4f60-1a2b-4c3d-8e9f-0a1b2c3d4e5f");
}

static void t_a_uuid_gives_its_sixteen_raw_bytes(ctest_t *test) {
    static const uint8_t expected[BANK_ID_BYTES] = {0x3b, 0x1f, 0x0c, 0x2e, 0x8a, 0x47, 0x4d, 0x55,
                                                    0xb0, 0xc1, 0x2e, 0x3f, 0x4a, 0x5b, 0x6c, 0x7d};
    uint8_t dashed[BANK_ID_BYTES];
    uint8_t plain[BANK_ID_BYTES];
    CHECK(test, wallet_id_from_text(text("3b1f0c2e-8a47-4d55-b0c1-2e3f4a5b6c7d"), dashed));
    CHECK(test, wallet_id_from_text(text("3B1F0C2E8A474D55B0C12E3F4A5B6C7D"), plain));
    CHECK_EQ_MEM(test, dashed, sizeof dashed, expected, sizeof expected);
    CHECK_EQ_MEM(test, plain, sizeof plain, expected, sizeof expected);
}

static void t_thirty_two_hex_digits_round_trip_to_the_dashed_form(ctest_t *test) {
    char written[WALLET_ID_TEXT_MAX + 1];
    CHECK_EQ_U64(test, round_trip("0a1b2c3d4e5f60718293a4b5c6d7e8f9", written, sizeof written), 36);
    CHECK_EQ_STR(test, written, "0a1b2c3d-4e5f-6071-8293-a4b5c6d7e8f9");
}

static void t_a_decimal_id_is_eight_little_endian_bytes_and_round_trips(ctest_t *test) {
    static const uint8_t expected[BANK_ID_BYTES] = {0x39, 0x30};
    uint8_t account[BANK_ID_BYTES];
    char written[WALLET_ID_TEXT_MAX + 1];
    CHECK(test, wallet_id_from_text(text("12345"), account));
    CHECK_EQ_MEM(test, account, sizeof account, expected, sizeof expected);
    CHECK_EQ_U64(test, round_trip("12345", written, sizeof written), 5);
    CHECK_EQ_STR(test, written, "12345");
    CHECK_EQ_U64(test, round_trip("9999999999999999999", written, sizeof written), 19);
    CHECK_EQ_STR(test, written, "9999999999999999999");
    CHECK_EQ_U64(test, round_trip("7", written, sizeof written), 1);
    CHECK_EQ_STR(test, written, "7");
}

static void t_twenty_digits_a_leading_zero_and_other_shapes_are_refused(ctest_t *test) {
    uint8_t account[BANK_ID_BYTES];
    memset(account, 0x5a, sizeof account);
    CHECK(test, !wallet_id_from_text(text("12345678901234567890"), account));
    CHECK(test, !wallet_id_from_text(text("0123"), account));
    CHECK(test, !wallet_id_from_text(text("0"), account));
    CHECK(test, !wallet_id_from_text(text("12a45"), account));
    CHECK(test, !wallet_id_from_text(text("-12"), account));
    CHECK(test, !wallet_id_from_text(text(""), account));
    CHECK_EQ_U64(test, account[0], 0x5a);
}

static void t_uuid_and_hex_texts_of_a_wrong_shape_are_refused(ctest_t *test) {
    uint8_t account[BANK_ID_BYTES];
    memset(account, 0x5a, sizeof account);
    CHECK(test, !wallet_id_from_text(text("3b1f0c2e-8a47-4d55-b0c1-2e3f4a5b6c7"), account));
    CHECK(test, !wallet_id_from_text(text("3b1f0c2e8a47-4d55-b0c1-2e3f4a5b6c7d0"), account));
    CHECK(test, !wallet_id_from_text(text("3b1f0c2e-8a47-4d55-b0c1-2e3f4a5b6c7g"), account));
    CHECK(test, !wallet_id_from_text(text("3b1f0c2e8a474d55b0c12e3f4a5b6c7g"), account));
    CHECK_EQ_U64(test, account[0], 0x5a);
}

static void t_writing_needs_room_for_the_text_and_adds_a_nul_when_it_fits(ctest_t *test) {
    uint8_t account[BANK_ID_BYTES];
    char exact[WALLET_ID_TEXT_MAX];
    char small[WALLET_ID_TEXT_MAX - 1];
    char digits[5];
    CHECK(test, wallet_id_from_text(text("3b1f0c2e-8a47-4d55-b0c1-2e3f4a5b6c7d"), account));
    CHECK_EQ_U64(test, wallet_id_to_text(account, exact, sizeof exact), 36);
    CHECK_EQ_MEM(test, exact, sizeof exact, "3b1f0c2e-8a47-4d55-b0c1-2e3f4a5b6c7d", 36);
    CHECK_EQ_U64(test, wallet_id_to_text(account, small, sizeof small), 0);
    CHECK(test, wallet_id_from_text(text("123456"), account));
    CHECK_EQ_U64(test, wallet_id_to_text(account, digits, sizeof digits), 0);
}

static void t_null_arguments_give_false_and_zero(ctest_t *test) {
    uint8_t account[BANK_ID_BYTES] = {1};
    char written[WALLET_ID_TEXT_MAX];
    core_str_t missing = {NULL, 5};
    CHECK(test, !wallet_id_from_text(text("12345"), NULL));
    CHECK(test, !wallet_id_from_text(missing, account));
    CHECK_EQ_U64(test, wallet_id_to_text(NULL, written, sizeof written), 0);
    CHECK_EQ_U64(test, wallet_id_to_text(account, NULL, sizeof written), 0);
}

CTEST_SUITE("wallet_id",
    {"valid_invented_ibans_of_several_countries_pass", t_valid_invented_ibans_of_several_countries_pass},
    {"the_shortest_and_longest_ibans_pass", t_the_shortest_and_longest_ibans_pass},
    {"a_length_outside_15_to_34_fails", t_a_length_outside_15_to_34_fails},
    {"a_wrong_check_number_fails", t_a_wrong_check_number_fails},
    {"a_bad_country_check_digits_or_body_fails", t_a_bad_country_check_digits_or_body_fails},
    {"a_null_text_fails", t_a_null_text_fails},
    {"a_uuid_in_either_case_round_trips_to_lower_case", t_a_uuid_in_either_case_round_trips_to_lower_case},
    {"a_uuid_gives_its_sixteen_raw_bytes", t_a_uuid_gives_its_sixteen_raw_bytes},
    {"thirty_two_hex_digits_round_trip_to_the_dashed_form", t_thirty_two_hex_digits_round_trip_to_the_dashed_form},
    {"a_decimal_id_is_eight_little_endian_bytes_and_round_trips",
     t_a_decimal_id_is_eight_little_endian_bytes_and_round_trips},
    {"twenty_digits_a_leading_zero_and_other_shapes_are_refused",
     t_twenty_digits_a_leading_zero_and_other_shapes_are_refused},
    {"uuid_and_hex_texts_of_a_wrong_shape_are_refused", t_uuid_and_hex_texts_of_a_wrong_shape_are_refused},
    {"writing_needs_room_for_the_text_and_adds_a_nul_when_it_fits",
     t_writing_needs_room_for_the_text_and_adds_a_nul_when_it_fits},
    {"null_arguments_give_false_and_zero", t_null_arguments_give_false_and_zero})
