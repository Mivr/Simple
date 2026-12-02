#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credfx.h"

enum { TAIL_BYTES = 8 };

static const char g_token[] = "FakeTok3n-not-real-0000-abcdefghijklmnop";
static const char g_digits[] = "tok_123456789012345_zz";
static const char g_hexes[] = "tok_0123456789abcdef_zz";
static const char g_mixed[] = "zz-0123456789abcdef-qq";
static const char g_tail[] = "#9!x@w$%";

static char g_text[CRED_PLAIN_TEXT_MAX + 1];
static char g_secret[CRED_VALUE_MAX + 1];

static bool shares(const char *text, const char *secret) {
    return cred_text_shares(credfx_view(text), credfx_view(secret));
}

static bool shares_sized(size_t text_len, size_t secret_len) {
    return cred_text_shares((core_str_t){g_text, text_len}, (core_str_t){g_secret, secret_len});
}

static void t_text_shares_a_run_at_each_class_minimum(ctest_t *test) {
    CHECK(test, shares("<<-not-rea>>", g_token));
    CHECK(test, shares("x 23456789ab y", g_hexes));
    CHECK(test, shares("n 234567890123 n", g_digits));
}

static void t_text_one_byte_below_each_class_minimum_shares_nothing(ctest_t *test) {
    CHECK(test, !shares("<<-not-re>>", g_token));
    CHECK(test, !shares("x 3456789ab y", g_hexes));
    CHECK(test, !shares("x 3456789ABC y", g_hexes));
    CHECK(test, !shares("n 34567890123 n", g_digits));
}

static void t_a_run_at_the_start_middle_or_end_of_the_text_shares(ctest_t *test) {
    CHECK(test, shares("FakeTok3 and more", g_token));
    CHECK(test, shares("xx FakeTok3 yy", g_token));
    CHECK(test, shares("see FakeTok3", g_token));
    CHECK(test, !shares("see FakeTok", g_token));
    CHECK(test, shares("23456789ab and more", g_hexes));
    CHECK(test, shares("the end 234567890123", g_digits));
    CHECK(test, !shares("the end 34567890123", g_digits));
}

static void t_a_run_at_the_start_middle_or_end_of_the_secret_shares(ctest_t *test) {
    CHECK(test, shares("<FakeTok3>", g_token));
    CHECK(test, shares("<real-000>", g_token));
    CHECK(test, shares("<ijklmnop>", g_token));
    CHECK(test, !shares("<jklmnop>", g_token));
    CHECK(test, shares("<abcdef0123>", "abcdef0123456789"));
    CHECK(test, shares("<f0123456789>", "abcdef0123456789"));
    CHECK(test, !shares("<0123456789>", "abcdef0123456789"));
}

static void t_a_digit_run_at_the_start_middle_or_end_of_the_secret_shares(ctest_t *test) {
    CHECK(test, shares("<123456789012>", "123456789012345678"));
    CHECK(test, shares("<345678901234>", "123456789012345678"));
    CHECK(test, shares("<789012345678>", "123456789012345678"));
    CHECK(test, !shares("<89012345678>", "123456789012345678"));
}

static void t_a_mixed_run_whose_class_changes_in_the_middle(ctest_t *test) {
    CHECK(test, shares("<0123456789a>", g_mixed));
    CHECK(test, shares("<123456789a>", g_mixed));
    CHECK(test, !shares("<23456789a>", g_mixed));
    CHECK(test, !shares("<0123456789>", g_mixed));
    CHECK(test, shares("<-0123456>", g_mixed));
    CHECK(test, !shares("<-012345>", g_mixed));
    CHECK(test, shares("<bcdef-qq>", g_mixed));
    CHECK(test, !shares("<cdef-qq>", g_mixed));
}

static void t_a_decimal_literal_is_compared_as_text(ctest_t *test) {
    CHECK(test, shares("123456789012", "tok-x123456789012-y"));
    CHECK(test, !shares("23456789012", "tok-x123456789012-y"));
    CHECK(test, shares("4711", "4711"));
    CHECK(test, !shares("4711", "04711"));
}

static void t_an_empty_text_shares_nothing(ctest_t *test) {
    CHECK(test, !shares("", g_token));
    CHECK(test, !cred_text_shares((core_str_t){NULL, 0}, credfx_view(g_token)));
    CHECK(test, !shares("", "4711"));
}

static void t_an_empty_secret_shares_nothing(ctest_t *test) {
    CHECK(test, !shares(g_token, ""));
    CHECK(test, !cred_text_shares(credfx_view(g_token), (core_str_t){NULL, 0}));
    CHECK(test, !shares("", ""));
    CHECK(test, !cred_text_shares((core_str_t){NULL, 0}, (core_str_t){NULL, 0}));
}

static void t_a_secret_shorter_than_the_minimum_is_not_searched(ctest_t *test) {
    CHECK(test, !shares("the Sh0rt7x value", "Sh0rt7x"));
    CHECK(test, !shares("id 12345678901 ok", "12345678901"));
    CHECK(test, !shares("x abcdef012 x", "abcdef012"));
    CHECK(test, !shares("4711 4711", "4711"));
}

static void t_text_equal_to_a_short_secret_is_refused(ctest_t *test) {
    CHECK(test, shares("Sh0rt7x", "Sh0rt7x"));
    CHECK(test, shares("4711", "4711"));
    CHECK(test, shares("12345678901", "12345678901"));
    CHECK(test, shares("abcdef012", "abcdef012"));
    CHECK(test, shares("x", "x"));
    CHECK(test, !shares("4711 ", "4711"));
    CHECK(test, !shares("471", "4711"));
}

static void t_text_equal_to_the_secret_shares(ctest_t *test) {
    CHECK(test, shares(g_token, g_token));
    CHECK(test, shares(g_digits, g_digits));
    memset(g_text, 'k', CRED_PLAIN_TEXT_MAX);
    memset(g_secret, 'k', CRED_PLAIN_TEXT_MAX);
    CHECK(test, shares_sized(CRED_PLAIN_TEXT_MAX, CRED_PLAIN_TEXT_MAX));
}

static void t_an_escaped_text_is_decoded_before_comparing(ctest_t *test) {
    CHECK(test, shares("Fake\\u0054ok3n", g_token));
    CHECK(test, shares("Fak\\u0065\\u0054ok3", g_token));
    CHECK(test, shares("Fak\\u0065\\u0054Ok3n-not", "x-Fak\\u0065\\u0054Ok3n-not"));
    CHECK(test, !shares("Fake\\u0054ok", g_token));
    CHECK(test, shares("\\u0034711", "4711"));
    CHECK(test, shares("\\u0034\\u0037\\u0031\\u0031", "4711"));
    CHECK(test, shares("a\\/b\\/c\\/d\\/", "a/b/c/d/e/f"));
    CHECK(test, shares("say \\\"quoted\\\"!", "x\"quoted\"!"));
    CHECK(test, !shares("Fake\\u0054ok3n", "Fake\\u0054ok3n"));
}

static void t_fails_closed_past_its_caps(ctest_t *test) {
    memset(g_text, 'Q', sizeof g_text);
    memset(g_secret, 'r', sizeof g_secret);
    CHECK(test, !cred_text_shares((core_str_t){g_text, CRED_PLAIN_TEXT_MAX}, credfx_view("abc")));
    CHECK(test, cred_text_shares((core_str_t){g_text, CRED_PLAIN_TEXT_MAX + 1}, credfx_view("abc")));
    CHECK(test, cred_text_shares((core_str_t){g_text, CRED_PLAIN_TEXT_MAX + 1}, credfx_view("")));
    CHECK(test, !cred_text_shares(credfx_view("x"), (core_str_t){g_secret, CRED_VALUE_MAX}));
    CHECK(test, cred_text_shares(credfx_view("x"), (core_str_t){g_secret, CRED_VALUE_MAX + 1}));
    CHECK(test, cred_text_shares((core_str_t){NULL, 5}, credfx_view(g_token)));
    CHECK(test, cred_text_shares(credfx_view("x"), (core_str_t){NULL, 5}));
    CHECK(test, cred_text_shares((core_str_t){NULL, 0}, (core_str_t){NULL, 5}));
}

static void fill_largest(size_t tail_in_text) {
    static const char lower[] = "ghijklmnopqrstuvwxyz";
    static const char upper[] = "GHIJKLMNOPQRSTUVWXYZ";
    for (size_t index = 0; index < CRED_VALUE_MAX; index++) {
        g_secret[index] = lower[index % (sizeof lower - 1)];
    }
    for (size_t index = 0; index < CRED_PLAIN_TEXT_MAX; index++) {
        g_text[index] = upper[index % (sizeof upper - 1)];
    }
    memcpy(g_secret + CRED_VALUE_MAX - TAIL_BYTES, g_tail, TAIL_BYTES);
    memcpy(g_text + CRED_PLAIN_TEXT_MAX - tail_in_text, g_tail + TAIL_BYTES - tail_in_text, tail_in_text);
}

static void t_the_largest_text_against_the_largest_secret_is_searched_whole(ctest_t *test) {
    fill_largest(0);
    CHECK(test, !shares_sized(CRED_PLAIN_TEXT_MAX, CRED_VALUE_MAX));
    fill_largest(TAIL_BYTES - 1);
    CHECK(test, !shares_sized(CRED_PLAIN_TEXT_MAX, CRED_VALUE_MAX));
    fill_largest(TAIL_BYTES);
    CHECK(test, shares_sized(CRED_PLAIN_TEXT_MAX, CRED_VALUE_MAX));
    fill_largest(0);
    memcpy(g_text, g_tail, TAIL_BYTES);
    CHECK(test, shares_sized(CRED_PLAIN_TEXT_MAX, CRED_VALUE_MAX));
}

CTEST_SUITE("cred_shares", {"text_shares_a_run_at_each_class_minimum", t_text_shares_a_run_at_each_class_minimum},
            {"text_one_byte_below_each_class_minimum_shares_nothing", t_text_one_byte_below_each_class_minimum_shares_nothing},
            {"a_run_at_the_start_middle_or_end_of_the_text_shares", t_a_run_at_the_start_middle_or_end_of_the_text_shares},
            {"a_run_at_the_start_middle_or_end_of_the_secret_shares", t_a_run_at_the_start_middle_or_end_of_the_secret_shares},
            {"a_digit_run_at_the_start_middle_or_end_of_the_secret_shares",
             t_a_digit_run_at_the_start_middle_or_end_of_the_secret_shares},
            {"a_mixed_run_whose_class_changes_in_the_middle", t_a_mixed_run_whose_class_changes_in_the_middle},
            {"a_decimal_literal_is_compared_as_text", t_a_decimal_literal_is_compared_as_text},
            {"an_empty_text_shares_nothing", t_an_empty_text_shares_nothing},
            {"an_empty_secret_shares_nothing", t_an_empty_secret_shares_nothing},
            {"a_secret_shorter_than_the_minimum_is_not_searched", t_a_secret_shorter_than_the_minimum_is_not_searched},
            {"text_equal_to_a_short_secret_is_refused", t_text_equal_to_a_short_secret_is_refused},
            {"text_equal_to_the_secret_shares", t_text_equal_to_the_secret_shares},
            {"an_escaped_text_is_decoded_before_comparing", t_an_escaped_text_is_decoded_before_comparing},
            {"fails_closed_past_its_caps", t_fails_closed_past_its_caps},
            {"the_largest_text_against_the_largest_secret_is_searched_whole",
             t_the_largest_text_against_the_largest_secret_is_searched_whole})
