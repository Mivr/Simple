#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credfx.h"

typedef struct vector {
    const char *input;
    const char *output;
} vector;

static credfx_template g_built;
static credfx_filled g_filled;
static const credfx_store g_empty = {NULL, 0, "none.example"};

static core_str_t view(const char *text) {
    return credfx_view(text);
}

static cred_rc unary_over(uint8_t kind, uint16_t bytes, core_str_t input) {
    credfx_clear(&g_built);
    credfx_op(&g_built, kind, 1, bytes);
    credfx_raw(&g_built, CRED_LITERAL, input);
    return credfx_fill(&g_filled, credfx_str(&g_built), &g_empty);
}

static bool unary_gives(uint8_t kind, core_str_t input, const char *expected) {
    return unary_over(kind, 0, input) == CRED_OK && credfx_output_is(&g_filled, expected);
}

static const vector rfc4648[] = {{"", ""},
                                 {"f", "Zg=="},
                                 {"fo", "Zm8="},
                                 {"foo", "Zm9v"},
                                 {"foob", "Zm9vYg=="},
                                 {"fooba", "Zm9vYmE="},
                                 {"foobar", "Zm9vYmFy"}};

static const vector rfc4648_url[] = {{"", ""},         {"f", "Zg"},         {"fo", "Zm8"},       {"foo", "Zm9v"},
                                     {"foob", "Zm9vYg"}, {"fooba", "Zm9vYmE"}, {"foobar", "Zm9vYmFy"}};

static const vector rfc4648_base16[] = {{"", ""},           {"f", "66"},           {"fo", "666F"},
                                        {"foo", "666F6F"},   {"foob", "666F6F62"},  {"fooba", "666F6F6261"},
                                        {"foobar", "666F6F626172"}};

static void t_base64_matches_rfc4648_vectors(ctest_t *test) {
    for (size_t index = 0; index < sizeof rfc4648 / sizeof rfc4648[0]; index++) {
        CHECK(test, unary_gives(CRED_BASE64, view(rfc4648[index].input), rfc4648[index].output));
    }
}

static void t_base64url_matches_rfc4648_vectors_without_padding(ctest_t *test) {
    for (size_t index = 0; index < sizeof rfc4648_url / sizeof rfc4648_url[0]; index++) {
        CHECK(test, unary_gives(CRED_BASE64URL, view(rfc4648_url[index].input), rfc4648_url[index].output));
    }
}

static void t_the_two_alphabets_differ_only_in_62_and_63(ctest_t *test) {
    static const char bytes[] = {(char)0xFB, (char)0xFF, (char)0xBF, (char)0x00, (char)0x10, (char)0x83};
    core_str_t input = {bytes, sizeof bytes};
    CHECK(test, unary_gives(CRED_BASE64, input, "+/+/ABCD"));
    CHECK(test, unary_gives(CRED_BASE64URL, input, "-_-_ABCD"));
}

static void t_hex_upper_matches_rfc4648_base16_vectors(ctest_t *test) {
    static const char bytes[] = {(char)0x00, (char)0x0A, (char)0xF0, (char)0xFF};
    core_str_t input = {bytes, sizeof bytes};
    for (size_t index = 0; index < sizeof rfc4648_base16 / sizeof rfc4648_base16[0]; index++) {
        CHECK(test, unary_gives(CRED_HEX_UPPER, view(rfc4648_base16[index].input), rfc4648_base16[index].output));
    }
    CHECK(test, unary_gives(CRED_HEX_UPPER, input, "000AF0FF"));
}

static void t_hex_decode_reads_either_case(ctest_t *test) {
    CHECK(test, unary_gives(CRED_HEX_DECODE, view("666F6f626172"), "foobar"));
    CHECK(test, unary_gives(CRED_HEX_DECODE, view(""), ""));
    CHECK(test, unary_over(CRED_HEX_DECODE, 0, view("00ff7F")) == CRED_OK);
    CHECK_EQ_MEM(test, credfx_output(&g_filled).ptr, credfx_output(&g_filled).len, "\x00\xff\x7f", 3);
}

static void t_hex_decode_of_odd_length_or_a_non_digit_is_malformed(ctest_t *test) {
    static const char *const bad[] = {"0", "abc", "0g", "g0", " 00", "00 ", "0x00", "-1"};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, unary_over(CRED_HEX_DECODE, 0, view(bad[index])) == CRED_MALFORMED);
        CHECK_EQ_U64(test, core_buf_len(&g_filled.buf), 0);
    }
}

static void t_percent_keeps_unreserved_bytes_and_encodes_the_rest_upper_case(ctest_t *test) {
    static const char bytes[] = {'a', ' ', '/', '+', (char)0x00, (char)0xC3, (char)0xA9, '~', '-', '.', '_'};
    core_str_t input = {bytes, sizeof bytes};
    CHECK(test, unary_gives(CRED_PERCENT, input, "a%20%2F%2B%00%C3%A9~-._"));
    CHECK(test, unary_gives(CRED_PERCENT, view("AZaz09"), "AZaz09"));
}

static void t_truncate_cuts_to_at_most_its_bytes(ctest_t *test) {
    CHECK(test, unary_over(CRED_TRUNCATE, 3, view("abcdef")) == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "abc"));
    CHECK(test, unary_over(CRED_TRUNCATE, 6, view("abcdef")) == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "abcdef"));
    CHECK(test, unary_over(CRED_TRUNCATE, 9, view("abcdef")) == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "abcdef"));
    CHECK(test, credfx_zero_after(g_filled.storage, 7, sizeof g_filled.storage));
}

static cred_rc hmac_over(const char *key, const char *message) {
    credfx_clear(&g_built);
    credfx_op(&g_built, CRED_HEX_UPPER, 1, 0);
    credfx_op(&g_built, CRED_HMAC_SHA256, 2, 0);
    credfx_text(&g_built, CRED_LITERAL, key);
    credfx_text(&g_built, CRED_LITERAL, message);
    return credfx_fill(&g_filled, credfx_str(&g_built), &g_empty);
}

static void t_hmac_sha256_matches_rfc4231(ctest_t *test) {
    CHECK(test, hmac_over("Jefe", "what do ya want for nothing?") == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "5BDCC146BF60754E6A042426089575C75A003F089D2739839DEC58B964EC3843"));
    CHECK(test, hmac_over("", "") == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "B613679A0814D9EC772F95D778C35FC5FF1697C493715653C6C712144292C5AD"));
}

static void t_hmac_takes_a_key_longer_than_a_block(ctest_t *test) {
    static char key[132];
    memset(key, 0xAA, 131);
    key[131] = '\0';
    CHECK(test, hmac_over(key, "Test Using Larger Than Block-Size Key - Hash Key First") == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "60E431591EE0B67F0D8A26AACBF5B77F8E0BC6213728C5140546040F0EE37F54"));
}

static void t_a_group_concatenates_its_operands(ctest_t *test) {
    credfx_clear(&g_built);
    credfx_op(&g_built, CRED_GROUP, 3, 0);
    credfx_text(&g_built, CRED_LITERAL, "ab");
    credfx_text(&g_built, CRED_LITERAL, "");
    credfx_op(&g_built, CRED_BASE64, 1, 0);
    credfx_text(&g_built, CRED_LITERAL, "foo");
    credfx_text(&g_built, CRED_LITERAL, "!");
    CHECK(test, credfx_fill(&g_filled, credfx_str(&g_built), &g_empty) == CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "abZm9v!"));
}

CTEST_SUITE("cred_encode", {"base64_matches_rfc4648_vectors", t_base64_matches_rfc4648_vectors},
            {"base64url_matches_rfc4648_vectors_without_padding", t_base64url_matches_rfc4648_vectors_without_padding},
            {"the_two_alphabets_differ_only_in_62_and_63", t_the_two_alphabets_differ_only_in_62_and_63},
            {"hex_upper_matches_rfc4648_base16_vectors", t_hex_upper_matches_rfc4648_base16_vectors},
            {"hex_decode_reads_either_case", t_hex_decode_reads_either_case},
            {"hex_decode_of_odd_length_or_a_non_digit_is_malformed",
             t_hex_decode_of_odd_length_or_a_non_digit_is_malformed},
            {"percent_keeps_unreserved_bytes_and_encodes_the_rest_upper_case",
             t_percent_keeps_unreserved_bytes_and_encodes_the_rest_upper_case},
            {"truncate_cuts_to_at_most_its_bytes", t_truncate_cuts_to_at_most_its_bytes},
            {"hmac_sha256_matches_rfc4231", t_hmac_sha256_matches_rfc4231},
            {"hmac_takes_a_key_longer_than_a_block", t_hmac_takes_a_key_longer_than_a_block},
            {"a_group_concatenates_its_operands", t_a_group_concatenates_its_operands})
