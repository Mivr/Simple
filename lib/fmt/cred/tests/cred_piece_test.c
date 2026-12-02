#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credfx.h"

enum { BODY_ROOM = 1024, PAYLOAD_ROOM = 80, TEXT_MOST = 256, PROBE_BYTES = 400 };

static const char g_token[] = "FakeTok3n-not-real-0000-abcdefghijklmnop";
static const char g_probed_body[] = "{\"field\":\"-not-real-\",\"tok\":\"FakeTok3n-not-real-0000-abcdefghijklmnop\"}";

static const char g_shared_body[] =
    "{\"field\":\"bad token FakeTok3n-not-real-0000-abcdef\",\"tok\":\"FakeTok3n-not-real-0000-abcdefghijklmnop\"}";

static credfx_template g_rules;
static char g_body[BODY_ROOM];
static cred_captured g_captured;

static core_str_t view(const char *text) {
    return credfx_view(text);
}

static void add_plain(uint8_t kind, uint32_t most, const char *name) {
    unsigned char payload[PAYLOAD_ROOM];
    size_t length = strlen(name);
    payload[0] = (unsigned char)(most & 0xFF);
    payload[1] = (unsigned char)(most >> 8 & 0xFF);
    payload[2] = (unsigned char)(most >> 16 & 0xFF);
    payload[3] = (unsigned char)(most >> 24);
    memcpy(payload + 4, name, length);
    credfx_raw(&g_rules, kind, (core_str_t){(const char *)payload, 4 + length});
}

static core_str_t written(int length) {
    return (core_str_t){g_body, length > 0 && (size_t)length < sizeof g_body ? (size_t)length : 0};
}

static cred_rc capture_body(core_str_t body) {
    return cred_capture(credfx_str(&g_rules), body, &g_captured);
}

static int write_text(const char *secret, const char *text, bool plain_first) {
    if (plain_first) {
        return snprintf(g_body, sizeof g_body, "{\"field\":\"%s\",\"tok\":\"%s\"}", text, secret);
    }
    return snprintf(g_body, sizeof g_body, "{\"tok\":\"%s\",\"field\":\"%s\"}", secret, text);
}

static cred_rc read_text(const char *secret, const char *text, bool plain_first) {
    credfx_clear(&g_rules);
    credfx_text(&g_rules, CRED_TAKEN, "tok");
    add_plain(CRED_PLAIN_TEXT, TEXT_MOST, "field");
    return capture_body(written(write_text(secret, text, plain_first)));
}

static bool given(const char *text) {
    return g_captured.plain_count == 1 && g_captured.plain_state[0] == CRED_PLAIN_GIVEN &&
           core_str_eq(g_captured.plain_text[0], view(text));
}

static bool refused(void) {
    return g_captured.plain_count == 1 && g_captured.plain_state[0] == CRED_PLAIN_REFUSED &&
           g_captured.plain_text[0].ptr == NULL && g_captured.plain_text[0].len == 0 && g_captured.plain_number[0] == 0;
}

static bool text_refused(const char *secret, const char *text) {
    return read_text(secret, text, false) == CRED_OK && refused() && g_captured.count == 1;
}

static bool text_given(const char *secret, const char *text) {
    return read_text(secret, text, false) == CRED_OK && given(text) && g_captured.count == 1;
}

static void t_a_piece_at_the_start_middle_or_end_of_the_secret_is_refused(ctest_t *test) {
    CHECK(test, text_refused(g_token, "FakeTok3n-"));
    CHECK(test, text_refused(g_token, "real-0000-abc"));
    CHECK(test, text_refused(g_token, "ghijklmnop"));
    CHECK(test, text_refused(g_token, "FakeTok3n-not-real-0000-abcdefghijklmno"));
    CHECK(test, text_refused(g_token, "akeTok3n-not-real-0000-abcdefghijklmnop"));
}

static void t_a_piece_of_the_echo_minimum_is_refused_one_shorter_given(ctest_t *test) {
    CHECK(test, text_refused(g_token, "-not-rea"));
    CHECK(test, text_given(g_token, "-not-re"));
    CHECK(test, text_refused("tok-0123abcdef-tok", "0123abcdef"));
    CHECK(test, text_given("tok-0123abcdef-tok", "123abcdef"));
    CHECK(test, text_refused("tok-123456789012-tok", "123456789012"));
    CHECK(test, text_given("tok-123456789012-tok", "23456789012"));
}

static void t_a_text_equal_to_the_whole_secret_is_still_refused(ctest_t *test) {
    CHECK(test, text_refused(g_token, g_token));
    CHECK(test, text_refused("Sh0rt7x", "Sh0rt7x"));
}

static void t_a_text_running_past_the_secret_end_is_refused(ctest_t *test) {
    CHECK(test, text_refused(g_token, "ghijklmnop-more"));
    CHECK(test, text_refused(g_token, "bad FakeTok3n-not-real"));
    CHECK(test, text_given(g_token, "jklmnop-more"));
}

static bool refused_with(cred_rc verdict, uint8_t captured) {
    return verdict == CRED_OK && refused() && g_captured.count == captured;
}

static bool given_with(cred_rc verdict, const char *text) {
    return verdict == CRED_OK && given(text);
}

static void t_the_order_of_the_secret_and_plain_fields_does_not_matter(ctest_t *test) {
    CHECK(test, refused_with(read_text(g_token, "-not-real-", true), 1));
    CHECK(test, refused_with(read_text(g_token, "-not-real-", false), 1));
    CHECK(test, given_with(read_text(g_token, "not-rea", true), "not-rea"));
    CHECK(test, given_with(read_text(g_token, "not-rea", false), "not-rea"));
}

static int write_two(const char *text, bool plain_first) {
    if (plain_first) {
        return snprintf(g_body, sizeof g_body, "{\"field\":\"%s\",\"one\":\"Inv3nted-first-value\",\"two\":\"%s\"}",
                        text, g_token);
    }
    return snprintf(g_body, sizeof g_body, "{\"one\":\"Inv3nted-first-value\",\"two\":\"%s\",\"field\":\"%s\"}",
                    g_token, text);
}

static cred_rc read_two(const char *text, bool plain_first) {
    credfx_clear(&g_rules);
    credfx_text(&g_rules, CRED_TAKEN, "one");
    credfx_text(&g_rules, CRED_TAKEN, "two");
    add_plain(CRED_PLAIN_TEXT, TEXT_MOST, "field");
    return capture_body(written(write_two(text, plain_first)));
}

static void t_a_piece_of_the_second_secret_is_refused(ctest_t *test) {
    CHECK(test, refused_with(read_two("-0000-abcde", false), 2));
    CHECK(test, refused_with(read_two("-0000-abcde", true), 2));
    CHECK(test, refused_with(read_two("first-va", false), 2));
    CHECK(test, refused_with(read_two("-0000-ab", false), 2));
    CHECK(test, given_with(read_two("-0000-a", false), "-0000-a"));
}

static void t_pieces_of_a_secret_shorter_than_the_minimum_are_given(ctest_t *test) {
    CHECK(test, text_given("Sh0rt7x", "Sh0rt7"));
    CHECK(test, text_given("12345678901", "2345678901"));
    CHECK(test, text_given("12345678901", "1234567890"));
    CHECK(test, text_given("abcdef012", "abcdef01"));
}

static void t_a_decimal_piece_of_a_mixed_secret_needs_12_digits(ctest_t *test) {
    CHECK(test, text_given("tok-123456789012345-x", "1234567890"));
    CHECK(test, text_given("tok-123456789012345-x", "12345678901"));
    CHECK(test, text_refused("tok-123456789012345-x", "123456789012"));
    CHECK(test, text_given("tok-0123abcdef55-x", "0123abcde"));
    CHECK(test, text_refused("tok-0123abcdef55-x", "0123abcdef"));
}

static cred_rc read_number(const char *secret, const char *digits) {
    credfx_clear(&g_rules);
    credfx_text(&g_rules, CRED_TAKEN, "tok");
    add_plain(CRED_PLAIN_NUMBER, UINT32_MAX, "field");
    return capture_body(written(snprintf(g_body, sizeof g_body, "{\"tok\":\"%s\",\"field\":%s}", secret, digits)));
}

static bool number_given(uint64_t value) {
    return g_captured.plain_count == 1 && g_captured.plain_state[0] == CRED_PLAIN_GIVEN &&
           g_captured.plain_number[0] == value && g_captured.plain_text[0].ptr == NULL;
}

static void t_written_digits_of_a_number_inside_a_secret_refuse_it_from_12(ctest_t *test) {
    CHECK(test, read_number("tok-4294967295000000123456-x", "\"000000123456\"") == CRED_OK && refused());
    CHECK(test, read_number("tok-4294967295000000123456-x", "\"00000123456\"") == CRED_OK && number_given(123456));
    CHECK(test, read_number("tok-4294967295000000123456-x", "4294967295") == CRED_OK && number_given(UINT32_MAX));
    CHECK(test, read_number("tok-4294967295000000123456-x", "123456") == CRED_OK && number_given(123456));
}

static void t_the_comparison_is_byte_exact_in_case(ctest_t *test) {
    CHECK(test, text_given(g_token, "-NOT-REAL-"));
    CHECK(test, text_given(g_token, "faketok3n-"));
    CHECK(test, text_refused(g_token, "FakeTok3n-"));
}

static void t_an_escaped_piece_is_refused(ctest_t *test) {
    CHECK(test, text_refused(g_token, "\\u002dnot-real-"));
    CHECK(test, text_refused(g_token, "-not\\u002drea"));
    CHECK(test, text_given(g_token, "-not\\u002dre"));
    CHECK(test, text_refused(g_token, "-not-rea\\n"));
    CHECK(test, text_given(g_token, "-not-re\\n"));
}

static void t_a_text_cut_to_a_piece_is_refused(ctest_t *test) {
    credfx_clear(&g_rules);
    credfx_text(&g_rules, CRED_TAKEN, "tok");
    add_plain(CRED_PLAIN_TEXT, 10, "field");
    CHECK(test, capture_body(written(snprintf(g_body, sizeof g_body, "{\"tok\":\"%s\",\"field\":\"%s\"}", g_token,
                                              "-not-real-and-then-other-words"))) == CRED_OK);
    CHECK(test, refused());
    CHECK(test, capture_body(written(snprintf(g_body, sizeof g_body, "{\"tok\":\"%s\",\"field\":\"%s\"}", g_token,
                                              "x-not-real-and-then-other-words"))) == CRED_OK);
    CHECK(test, refused());
    CHECK(test, capture_body(written(snprintf(g_body, sizeof g_body, "{\"tok\":\"%s\",\"field\":\"%s\"}", g_token,
                                              "x-not-re-and-then-other-words"))) == CRED_OK);
    CHECK(test, g_captured.plain_state[0] == CRED_PLAIN_CUT && core_str_eq(g_captured.plain_text[0], view("x-not-re-a")));
}

static void t_a_piece_of_a_failed_secret_rule_is_refused(ctest_t *test) {
    credfx_clear(&g_rules);
    credfx_text(&g_rules, CRED_TAKEN, "tok");
    add_plain(CRED_PLAIN_TEXT, TEXT_MOST, "field");
    CHECK(test, capture_body(view("{\"tok\":\"Inv3nted-first-value\",\"tok\":\"Inv3nted-other-value\","
                                  "\"field\":\"d-other-v\"}")) == CRED_TWICE);
    CHECK(test, refused() && g_captured.count == 0);
    CHECK(test, capture_body(view("{\"tok\":\"Inv3nted value with spaces\",\"field\":\"value with\"}")) == CRED_MALFORMED);
    CHECK(test, refused() && g_captured.count == 0);
}

static bool area_holds(const volatile unsigned char *area, const char *needle) {
    size_t length = strlen(needle);
    for (size_t index = 0; index + length <= PROBE_BYTES; index++) {
        size_t matched = 0;
        while (matched < length && area[index + matched] == (unsigned char)needle[matched]) {
            matched++;
        }
        if (matched == length) {
            return true;
        }
    }
    return false;
}

static bool probe_last(const char *needle) {
    volatile unsigned char area[PROBE_BYTES];
    return area_holds(area, needle);
}

static bool (*volatile g_probe_last)(const char *needle) = probe_last;

static bool probe_fourth(const char *needle) {
    volatile unsigned char area[PROBE_BYTES];
    bool deeper = g_probe_last(needle);
    return area_holds(area, needle) || deeper;
}

static bool (*volatile g_probe_fourth)(const char *needle) = probe_fourth;

static bool probe_third(const char *needle) {
    volatile unsigned char area[PROBE_BYTES];
    bool deeper = g_probe_fourth(needle);
    return area_holds(area, needle) || deeper;
}

static bool (*volatile g_probe_third)(const char *needle) = probe_third;

static bool probe_second(const char *needle) {
    volatile unsigned char area[PROBE_BYTES];
    bool deeper = g_probe_third(needle);
    return area_holds(area, needle) || deeper;
}

static bool (*volatile g_probe_second)(const char *needle) = probe_second;

static bool probe_first(const char *needle) {
    volatile unsigned char area[PROBE_BYTES];
    bool deeper = g_probe_second(needle);
    return area_holds(area, needle) || deeper;
}

static bool (*volatile g_probe)(const char *needle) = probe_first;

static void t_a_refusal_leaves_no_byte_of_the_piece_behind(ctest_t *test) {
    bool on_stack;
    credfx_clear(&g_rules);
    credfx_text(&g_rules, CRED_TAKEN, "tok");
    add_plain(CRED_PLAIN_TEXT, TEXT_MOST, "field");
    CHECK(test, capture_body(view(g_probed_body)) == CRED_OK);
    on_stack = g_probe("-not-real-");
    CHECK(test, refused() && g_captured.count == 1);
    CHECK(test, !on_stack);
    CHECK(test, !credfx_holds((const char *)&g_captured, sizeof g_captured, "-not-real-"));
    CHECK(test, !credfx_holds((const char *)&g_captured, sizeof g_captured, "-not-rea"));
}

static void t_a_shared_run_refusal_leaves_no_copy_on_the_stack(ctest_t *test) {
    bool on_stack;
    credfx_clear(&g_rules);
    credfx_text(&g_rules, CRED_TAKEN, "tok");
    add_plain(CRED_PLAIN_TEXT, TEXT_MOST, "field");
    CHECK(test, capture_body(view(g_shared_body)) == CRED_OK);
    on_stack = g_probe("FakeTok3n-not");
    CHECK(test, refused() && g_captured.count == 1);
    CHECK(test, !on_stack);
    CHECK(test, !credfx_holds((const char *)&g_captured, sizeof g_captured, "FakeTok3"));
}

CTEST_SUITE("cred_piece",
            {"a_piece_at_the_start_middle_or_end_of_the_secret_is_refused",
             t_a_piece_at_the_start_middle_or_end_of_the_secret_is_refused},
            {"a_piece_of_the_echo_minimum_is_refused_one_shorter_given",
             t_a_piece_of_the_echo_minimum_is_refused_one_shorter_given},
            {"a_text_equal_to_the_whole_secret_is_still_refused", t_a_text_equal_to_the_whole_secret_is_still_refused},
            {"a_text_running_past_the_secret_end_is_refused", t_a_text_running_past_the_secret_end_is_refused},
            {"the_order_of_the_secret_and_plain_fields_does_not_matter",
             t_the_order_of_the_secret_and_plain_fields_does_not_matter},
            {"a_piece_of_the_second_secret_is_refused", t_a_piece_of_the_second_secret_is_refused},
            {"pieces_of_a_secret_shorter_than_the_minimum_are_given", t_pieces_of_a_secret_shorter_than_the_minimum_are_given},
            {"a_decimal_piece_of_a_mixed_secret_needs_12_digits", t_a_decimal_piece_of_a_mixed_secret_needs_12_digits},
            {"written_digits_of_a_number_inside_a_secret_refuse_it_from_12",
             t_written_digits_of_a_number_inside_a_secret_refuse_it_from_12},
            {"the_comparison_is_byte_exact_in_case", t_the_comparison_is_byte_exact_in_case},
            {"an_escaped_piece_is_refused", t_an_escaped_piece_is_refused},
            {"a_text_cut_to_a_piece_is_refused", t_a_text_cut_to_a_piece_is_refused},
            {"a_piece_of_a_failed_secret_rule_is_refused", t_a_piece_of_a_failed_secret_rule_is_refused},
            {"a_refusal_leaves_no_byte_of_the_piece_behind", t_a_refusal_leaves_no_byte_of_the_piece_behind},
            {"a_shared_run_refusal_leaves_no_copy_on_the_stack", t_a_shared_run_refusal_leaves_no_copy_on_the_stack})
