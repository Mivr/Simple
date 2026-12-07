#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credfx.h"

enum { BODY_ROOM = 1024, PAYLOAD_ROOM = 80, LONG_TEXT = 300, TEXT_MOST = 256, LIFE_MOST = 86400 };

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

static cred_rc read_one(uint8_t kind, uint32_t most, const char *body) {
    credfx_clear(&g_rules);
    add_plain(kind, most, "field");
    return cred_capture(credfx_str(&g_rules), view(body), &g_captured);
}

static cred_rc read_beside(const char *secret, const char *body) {
    credfx_clear(&g_rules);
    credfx_text(&g_rules, CRED_TAKEN, secret);
    add_plain(CRED_PLAIN_TEXT, TEXT_MOST, "field");
    return cred_capture(credfx_str(&g_rules), view(body), &g_captured);
}

static bool state_is(uint8_t state) {
    return g_captured.plain_count == 1 && g_captured.plain_state[0] == state &&
           core_str_eq(g_captured.plain_names[0], view("field"));
}

static bool number_is(uint64_t value) {
    return state_is(CRED_PLAIN_GIVEN) && g_captured.plain_number[0] == value && g_captured.plain_text[0].len == 0;
}

static bool text_is(uint8_t state, const char *text) {
    return state_is(state) && core_str_eq(g_captured.plain_text[0], view(text)) && g_captured.plain_number[0] == 0;
}

static bool refused(void) {
    return state_is(CRED_PLAIN_REFUSED) && g_captured.plain_text[0].ptr == NULL && g_captured.plain_number[0] == 0;
}

static void t_expires_in_is_read_as_number_and_as_string(ctest_t *test) {
    CHECK(test, read_one(CRED_PLAIN_NUMBER, LIFE_MOST, "{\"field\":3600}") == CRED_OK);
    CHECK(test, number_is(3600));
    CHECK(test, read_one(CRED_PLAIN_NUMBER, LIFE_MOST, "{\"field\":\"3600\"}") == CRED_OK);
    CHECK(test, number_is(3600));
    CHECK(test, read_one(CRED_PLAIN_NUMBER, LIFE_MOST, "{\"field\":86400}") == CRED_OK);
    CHECK(test, number_is(LIFE_MOST));
    CHECK(test, read_one(CRED_PLAIN_NUMBER, LIFE_MOST, "{\"field\":0}") == CRED_OK);
    CHECK(test, number_is(0));
    CHECK(test, g_captured.count == 0);
}

static void t_a_number_outside_its_rule_is_refused(ctest_t *test) {
    static const char *const bodies[] = {"{\"field\":86401}",     "{\"field\":-1}",       "{\"field\":36.5}",
                                         "{\"field\":3e3}",       "{\"field\":\"\"}",      "{\"field\":\" 36\"}",
                                         "{\"field\":\"\\u0031\"}", "{\"field\":true}",     "{\"field\":null}",
                                         "{\"field\":[1]}",       "{\"field\":{\"a\":1}}", "{\"field\":\"0x10\"}"};
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        CHECK(test, read_one(CRED_PLAIN_NUMBER, LIFE_MOST, bodies[index]) == CRED_OK);
        CHECK(test, refused());
    }
}

static void t_a_number_of_twenty_digits_must_fit_64_bits(ctest_t *test) {
    CHECK(test, read_one(CRED_PLAIN_NUMBER, UINT32_MAX, "{\"field\":4294967295}") == CRED_OK);
    CHECK(test, number_is(UINT32_MAX));
    CHECK(test, read_one(CRED_PLAIN_NUMBER, UINT32_MAX, "{\"field\":4294967296}") == CRED_OK);
    CHECK(test, refused());
}

static void t_a_number_of_more_than_20_digits_or_64_bits_is_refused(ctest_t *test) {
    CHECK(test, read_one(CRED_PLAIN_NUMBER, UINT32_MAX, "{\"field\":\"18446744073709551616\"}") == CRED_OK);
    CHECK(test, refused());
    CHECK(test, read_one(CRED_PLAIN_NUMBER, UINT32_MAX, "{\"field\":\"000000000000000000007\"}") == CRED_OK);
    CHECK(test, refused());
    CHECK(test, read_one(CRED_PLAIN_NUMBER, UINT32_MAX, "{\"field\":\"00000000000000000007\"}") == CRED_OK);
    CHECK(test, number_is(7));
}

static void t_a_string_number_with_a_colon_after_its_digits_is_refused(ctest_t *test) {
    CHECK(test, read_one(CRED_PLAIN_NUMBER, LIFE_MOST, "{\"field\":\"3:\"}") == CRED_OK);
    CHECK(test, refused());
    CHECK(test, read_one(CRED_PLAIN_NUMBER, LIFE_MOST, "{\"field\":\"39\"}") == CRED_OK);
    CHECK(test, number_is(39));
}

static void t_status_is_read_as_number_and_as_string(ctest_t *test) {
    CHECK(test, read_one(CRED_PLAIN_TEXT, 8, "{\"field\":1}") == CRED_OK);
    CHECK(test, text_is(CRED_PLAIN_GIVEN, "1"));
    CHECK(test, read_one(CRED_PLAIN_TEXT, 8, "{\"field\":\"1\"}") == CRED_OK);
    CHECK(test, text_is(CRED_PLAIN_GIVEN, "1"));
    CHECK(test, read_one(CRED_PLAIN_TEXT, 8, "{\"field\":-1.5e3}") == CRED_OK);
    CHECK(test, text_is(CRED_PLAIN_GIVEN, "-1.5e3"));
    CHECK(test, read_one(CRED_PLAIN_TEXT, 8, "{\"field\":\"a\\\"b\\\\c\"}") == CRED_OK);
    CHECK(test, text_is(CRED_PLAIN_GIVEN, "a\\\"b\\\\c"));
}

static void t_text_of_another_type_is_refused(ctest_t *test) {
    static const char *const bodies[] = {"{\"field\":true}", "{\"field\":false}", "{\"field\":null}",
                                         "{\"field\":[\"a\"]}", "{\"field\":{\"a\":\"b\"}}"};
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        CHECK(test, read_one(CRED_PLAIN_TEXT, 8, bodies[index]) == CRED_OK);
        CHECK(test, refused());
    }
}

static core_str_t long_message(size_t filler, const char *tail) {
    size_t used = 0;
    size_t tail_bytes = strlen(tail);
    memcpy(g_body, "{\"field\":\"", 10);
    used = 10;
    memset(g_body + used, 'm', filler);
    used += filler;
    memcpy(g_body + used, tail, tail_bytes);
    used += tail_bytes;
    memcpy(g_body + used, "\"}", 2);
    return (core_str_t){g_body, used + 2};
}

static cred_rc read_long(size_t filler, const char *tail) {
    credfx_clear(&g_rules);
    add_plain(CRED_PLAIN_TEXT, TEXT_MOST, "field");
    return cred_capture(credfx_str(&g_rules), long_message(filler, tail), &g_captured);
}

static bool cut_to(size_t bytes) {
    return state_is(CRED_PLAIN_CUT) && g_captured.plain_text[0].len == bytes &&
           g_captured.plain_text[0].ptr == g_body + 10;
}

static void t_a_300_byte_message_is_cut_at_256(ctest_t *test) {
    CHECK(test, read_long(LONG_TEXT, "") == CRED_OK);
    CHECK(test, cut_to(TEXT_MOST));
    CHECK(test, read_long(TEXT_MOST, "") == CRED_OK);
    CHECK(test, state_is(CRED_PLAIN_GIVEN) && g_captured.plain_text[0].len == TEXT_MOST);
}

static void t_a_cut_never_splits_a_utf8_sequence(ctest_t *test) {
    CHECK(test, read_long(TEXT_MOST - 1, "\xc3\xa9mmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmm") == CRED_OK);
    CHECK(test, cut_to(TEXT_MOST - 1));
    CHECK(test, read_long(TEXT_MOST - 2, "\xe2\x82\xacmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmm") == CRED_OK);
    CHECK(test, cut_to(TEXT_MOST - 2));
    CHECK(test, read_long(TEXT_MOST - 3, "\xf0\x9f\x98\x80mmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmm") == CRED_OK);
    CHECK(test, cut_to(TEXT_MOST - 3));
}

static void t_a_cut_never_splits_an_escape(ctest_t *test) {
    CHECK(test, read_long(TEXT_MOST - 1, "\\nmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmm") == CRED_OK);
    CHECK(test, cut_to(TEXT_MOST - 1));
    CHECK(test, read_long(TEXT_MOST - 5, "\\u00e9mmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmm") == CRED_OK);
    CHECK(test, cut_to(TEXT_MOST - 5));
    CHECK(test, read_long(TEXT_MOST - 6, "\\u00e9mmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmm") == CRED_OK);
    CHECK(test, cut_to(TEXT_MOST));
    CHECK(test, read_long(TEXT_MOST - 8, "\\ud83d\\ude00mmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmm") == CRED_OK);
    CHECK(test, cut_to(TEXT_MOST - 8));
}

static void t_an_absent_repeated_or_escaped_field_has_no_value(ctest_t *test) {
    CHECK(test, read_one(CRED_PLAIN_TEXT, 8, "{\"other\":\"1\",\"inner\":{\"field\":\"2\"}}") == CRED_OK);
    CHECK(test, state_is(CRED_PLAIN_ABSENT) && g_captured.plain_text[0].ptr == NULL);
    CHECK(test, read_one(CRED_PLAIN_TEXT, 8, "{\"field\":\"1\",\"field\":\"1\"}") == CRED_OK);
    CHECK(test, refused());
    CHECK(test, read_one(CRED_PLAIN_TEXT, 8, "{\"fi\\u0065ld\":\"1\"}") == CRED_OK);
    CHECK(test, refused());
    CHECK(test, read_one(CRED_PLAIN_NUMBER, 8, "{\"field\":1,\"field\":1}") == CRED_OK);
    CHECK(test, refused());
}

static void t_a_body_that_is_not_one_object_returns_no_plain_value(ctest_t *test) {
    static const char *const bodies[] = {"", "[{\"field\":\"1\"}]", "{\"field\":\"1\"", "{\"field\":\"1\"} x",
                                         "<html>field=1</html>"};
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        CHECK(test, read_one(CRED_PLAIN_TEXT, 8, bodies[index]) == CRED_MALFORMED);
        CHECK(test, state_is(CRED_PLAIN_ABSENT) && g_captured.plain_text[0].ptr == NULL);
    }
}

static void t_a_plain_value_equal_to_the_secret_is_refused(ctest_t *test) {
    CHECK(test, read_beside("tok", "{\"tok\":\"Sh0rt\",\"field\":\"Sh0rt\"}") == CRED_OK);
    CHECK(test, refused());
    CHECK(test, core_str_eq(g_captured.values[0], view("Sh0rt")));
    CHECK(test, read_beside("tok", "{\"tok\":\"Sh0rt\",\"field\":\"Sh\\u0030rt\"}") == CRED_OK);
    CHECK(test, refused());
    CHECK(test, read_beside("tok", "{\"tok\":\"Sh0rt\",\"field\":\"xSh0rt\"}") == CRED_OK);
    CHECK(test, text_is(CRED_PLAIN_GIVEN, "xSh0rt"));
}

static void t_a_value_cut_to_the_secret_is_refused(ctest_t *test) {
    credfx_clear(&g_rules);
    credfx_text(&g_rules, CRED_TAKEN, "tok");
    add_plain(CRED_PLAIN_TEXT, 5, "field");
    CHECK(test, cred_capture(credfx_str(&g_rules), view("{\"tok\":\"Sh0rt\",\"field\":\"Sh0rtXYZ\"}"), &g_captured) ==
                    CRED_OK);
    CHECK(test, refused());
    CHECK(test, cred_capture(credfx_str(&g_rules), view("{\"tok\":\"Sh0rt\",\"field\":\"xSh0rtXYZ\"}"), &g_captured) ==
                    CRED_OK);
    CHECK(test, text_is(CRED_PLAIN_CUT, "xSh0r"));
}

static void t_a_number_equal_to_the_secret_is_refused(ctest_t *test) {
    credfx_clear(&g_rules);
    credfx_text(&g_rules, CRED_TAKEN, "tok");
    add_plain(CRED_PLAIN_NUMBER, LIFE_MOST, "field");
    CHECK(test, cred_capture(credfx_str(&g_rules), view("{\"tok\":\"3600\",\"field\":3600}"), &g_captured) == CRED_OK);
    CHECK(test, refused());
    CHECK(test, cred_capture(credfx_str(&g_rules), view("{\"tok\":\"3600\",\"field\":3601}"), &g_captured) == CRED_OK);
    CHECK(test, number_is(3601));
}

static void t_a_plain_value_holding_the_secret_is_refused_from_8_bytes(ctest_t *test) {
    CHECK(test, read_beside("tok", "{\"tok\":\"abcdefgh\",\"field\":\"bad abcdefgh!\"}") == CRED_OK);
    CHECK(test, refused());
    CHECK(test, read_beside("tok", "{\"tok\":\"abcdefg\",\"field\":\"bad abcdefg!\"}") == CRED_OK);
    CHECK(test, text_is(CRED_PLAIN_GIVEN, "bad abcdefg!"));
    CHECK(test, read_beside("tok", "{\"tok\":\"abcdefgh\",\"field\":\"bad \\u0061bcdefgh!\"}") == CRED_OK);
    CHECK(test, refused());
    CHECK(test, read_beside("tok", "{\"tok\":\"abcdefgh\",\"field\":\"bad abcdefg\\u00e9\"}") == CRED_OK);
    CHECK(test, state_is(CRED_PLAIN_GIVEN));
}

static void t_hex_needs_10_digits_and_decimal_12(ctest_t *test) {
    CHECK(test, read_beside("tok", "{\"tok\":\"abcdef0123\",\"field\":\"x abcdef0123\"}") == CRED_OK);
    CHECK(test, refused());
    CHECK(test, read_beside("tok", "{\"tok\":\"abcdef012\",\"field\":\"x abcdef012\"}") == CRED_OK);
    CHECK(test, state_is(CRED_PLAIN_GIVEN));
    CHECK(test, read_beside("tok", "{\"tok\":\"123456789012\",\"field\":\"x123456789012\"}") == CRED_OK);
    CHECK(test, refused());
    CHECK(test, read_beside("tok", "{\"tok\":\"12345678901\",\"field\":\"x12345678901\"}") == CRED_OK);
    CHECK(test, state_is(CRED_PLAIN_GIVEN));
}

static cred_rc read_session(const char *message) {
    int written = snprintf(g_body, sizeof g_body, "{\"data\":{\"session_id\":\"%s\"},\"error_message\":\"%s\"}",
                           "FakeTok3n-not-real-0000-abcdefghijklmnop", message);
    credfx_clear(&g_rules);
    credfx_text(&g_rules, CRED_TAKEN, "data.session_id");
    add_plain(CRED_PLAIN_TEXT, TEXT_MOST, "error_message");
    return cred_capture(credfx_str(&g_rules), (core_str_t){g_body, written > 0 ? (size_t)written : 0}, &g_captured);
}

static bool message_is(uint8_t state, const char *text) {
    return g_captured.count == 1 && g_captured.plain_count == 1 && g_captured.plain_state[0] == state &&
           core_str_eq(g_captured.plain_text[0], view(text));
}

static void t_piece_of_a_secret_is_refused(ctest_t *test) {
    CHECK(test, read_session("-not-real-") == CRED_OK);
    CHECK(test, message_is(CRED_PLAIN_REFUSED, "") && g_captured.plain_text[0].ptr == NULL);
    CHECK(test, read_session("not-rea") == CRED_OK);
    CHECK(test, message_is(CRED_PLAIN_GIVEN, "not-rea"));
}

static void t_a_failed_secret_rule_still_reads_the_plain_fields(ctest_t *test) {
    CHECK(test, read_beside("tok", "{\"error\":\"no\",\"field\":\"denied\"}") == CRED_NOT_FOUND);
    CHECK(test, text_is(CRED_PLAIN_GIVEN, "denied"));
    CHECK(test, g_captured.count == 0 && g_captured.values[0].ptr == NULL && g_captured.names[0].ptr == NULL);
    CHECK(test, read_beside("tok", "{\"tok\":\"abc def\",\"field\":\"denied\"}") == CRED_MALFORMED);
    CHECK(test, text_is(CRED_PLAIN_GIVEN, "denied"));
    CHECK(test, g_captured.count == 0 && g_captured.values[0].ptr == NULL);
}

static void t_a_secret_seen_twice_still_refuses_both_values(ctest_t *test) {
    CHECK(test, read_beside("tok", "{\"tok\":\"abcdefgh1\",\"tok\":\"zyxwvuts2\",\"field\":\"zyxwvuts2\"}") == CRED_TWICE);
    CHECK(test, refused());
    CHECK(test, read_beside("tok", "{\"tok\":\"abcdefgh1\",\"tok\":\"zyxwvuts2\",\"field\":\"other\"}") == CRED_TWICE);
    CHECK(test, text_is(CRED_PLAIN_GIVEN, "other"));
    CHECK(test, read_beside("tok", "{\"tok\":\"a1\",\"tok\":\"b2\",\"tok\":\"c3\",\"field\":\"other\"}") == CRED_TWICE);
    CHECK(test, refused());
    CHECK(test, g_captured.count == 0 && g_captured.values[0].ptr == NULL);
}

static void t_a_plain_path_reads_a_nested_key(ctest_t *test) {
    credfx_clear(&g_rules);
    credfx_text(&g_rules, CRED_TAKEN, "data.session_id");
    add_plain(CRED_PLAIN_TEXT, 8, "data.code");
    add_plain(CRED_PLAIN_TEXT, 8, "status");
    CHECK(test, cred_capture(credfx_str(&g_rules), view("{\"status\":\"1\",\"data\":{\"code\":\"ok\",\"session_id\":\"s1\"}}"),
                             &g_captured) == CRED_OK);
    CHECK_EQ_U64(test, g_captured.plain_count, 2);
    CHECK(test, core_str_eq(g_captured.plain_names[0], view("data.code")));
    CHECK(test, core_str_eq(g_captured.plain_text[0], view("ok")));
    CHECK(test, core_str_eq(g_captured.plain_text[1], view("1")));
    CHECK(test, core_str_eq(g_captured.values[0], view("s1")));
}

static void t_a_name_used_as_secret_and_plain_is_malformed(ctest_t *test) {
    credfx_clear(&g_rules);
    credfx_text(&g_rules, CRED_TAKEN, "field");
    add_plain(CRED_PLAIN_TEXT, 8, "field");
    CHECK(test, cred_capture(credfx_str(&g_rules), view("{\"field\":\"1\"}"), &g_captured) == CRED_MALFORMED);
    CHECK(test, g_captured.plain_count == 0 && g_captured.count == 0);
    credfx_clear(&g_rules);
    add_plain(CRED_PLAIN_TEXT, 8, "field");
    add_plain(CRED_PLAIN_NUMBER, 8, "field");
    CHECK(test, cred_capture(credfx_str(&g_rules), view("{\"field\":\"1\"}"), &g_captured) == CRED_MALFORMED);
    CHECK(test, g_captured.plain_count == 0);
}

static void t_text_most_is_1_to_256(ctest_t *test) {
    CHECK(test, read_one(CRED_PLAIN_TEXT, 0, "{\"field\":\"1\"}") == CRED_MALFORMED);
    CHECK(test, read_one(CRED_PLAIN_TEXT, TEXT_MOST + 1, "{\"field\":\"1\"}") == CRED_MALFORMED);
    CHECK(test, g_captured.plain_count == 0);
    CHECK(test, read_one(CRED_PLAIN_TEXT, 1, "{\"field\":\"12\"}") == CRED_OK);
    CHECK(test, text_is(CRED_PLAIN_CUT, "1"));
    CHECK(test, read_one(CRED_PLAIN_TEXT, 1, "{\"field\":\"\xc3\xa9\"}") == CRED_OK);
    CHECK(test, text_is(CRED_PLAIN_CUT, ""));
}

static void t_four_plain_and_four_secret_rules_are_the_limit(ctest_t *test) {
    static const char *const plains[] = {"p1", "p2", "p3", "p4", "p5"};
    static const char *const secrets[] = {"s1", "s2", "s3", "s4"};
    credfx_clear(&g_rules);
    for (size_t index = 0; index < 4; index++) {
        credfx_text(&g_rules, CRED_TAKEN, secrets[index]);
        add_plain(CRED_PLAIN_NUMBER, 9, plains[index]);
    }
    CHECK(test, cred_capture(credfx_str(&g_rules), view("{\"s1\":\"a\",\"s2\":\"b\",\"s3\":\"c\",\"s4\":\"d\",\"p4\":4}"),
                             &g_captured) == CRED_OK);
    CHECK(test, g_captured.count == 4 && g_captured.plain_count == 4);
    CHECK(test, g_captured.plain_state[3] == CRED_PLAIN_GIVEN && g_captured.plain_number[3] == 4);
    CHECK(test, g_captured.plain_state[0] == CRED_PLAIN_ABSENT);
}

static void t_a_fifth_plain_rule_is_malformed(ctest_t *test) {
    static const char *const plains[] = {"p1", "p2", "p3", "p4", "p5"};
    credfx_clear(&g_rules);
    for (size_t index = 0; index < 4; index++) {
        add_plain(CRED_PLAIN_NUMBER, 9, plains[index]);
    }
    CHECK(test, cred_capture(credfx_str(&g_rules), view("{\"p1\":1}"), &g_captured) == CRED_OK);
    CHECK_EQ_U64(test, g_captured.plain_count, 4);
    add_plain(CRED_PLAIN_NUMBER, 9, plains[4]);
    CHECK(test, cred_capture(credfx_str(&g_rules), view("{}"), &g_captured) == CRED_MALFORMED);
    CHECK(test, g_captured.plain_count == 0 && g_captured.count == 0);
}

CTEST_SUITE("cred_plain", {"expires_in_is_read_as_number_and_as_string", t_expires_in_is_read_as_number_and_as_string},
            {"a_number_outside_its_rule_is_refused", t_a_number_outside_its_rule_is_refused},
            {"a_string_number_with_a_colon_after_its_digits_is_refused", t_a_string_number_with_a_colon_after_its_digits_is_refused},
            {"a_number_of_twenty_digits_must_fit_64_bits", t_a_number_of_twenty_digits_must_fit_64_bits},
            {"a_number_of_more_than_20_digits_or_64_bits_is_refused",
             t_a_number_of_more_than_20_digits_or_64_bits_is_refused},
            {"status_is_read_as_number_and_as_string", t_status_is_read_as_number_and_as_string},
            {"text_of_another_type_is_refused", t_text_of_another_type_is_refused},
            {"a_300_byte_message_is_cut_at_256", t_a_300_byte_message_is_cut_at_256},
            {"a_cut_never_splits_a_utf8_sequence", t_a_cut_never_splits_a_utf8_sequence},
            {"a_cut_never_splits_an_escape", t_a_cut_never_splits_an_escape},
            {"an_absent_repeated_or_escaped_field_has_no_value", t_an_absent_repeated_or_escaped_field_has_no_value},
            {"a_body_that_is_not_one_object_returns_no_plain_value",
             t_a_body_that_is_not_one_object_returns_no_plain_value},
            {"a_plain_value_equal_to_the_secret_is_refused", t_a_plain_value_equal_to_the_secret_is_refused},
            {"a_value_cut_to_the_secret_is_refused", t_a_value_cut_to_the_secret_is_refused},
            {"a_number_equal_to_the_secret_is_refused", t_a_number_equal_to_the_secret_is_refused},
            {"a_plain_value_holding_the_secret_is_refused_from_8_bytes",
             t_a_plain_value_holding_the_secret_is_refused_from_8_bytes},
            {"hex_needs_10_digits_and_decimal_12", t_hex_needs_10_digits_and_decimal_12},
            {"piece_of_a_secret_is_refused", t_piece_of_a_secret_is_refused},
            {"a_failed_secret_rule_still_reads_the_plain_fields", t_a_failed_secret_rule_still_reads_the_plain_fields},
            {"a_secret_seen_twice_still_refuses_both_values", t_a_secret_seen_twice_still_refuses_both_values},
            {"a_plain_path_reads_a_nested_key", t_a_plain_path_reads_a_nested_key},
            {"a_name_used_as_secret_and_plain_is_malformed", t_a_name_used_as_secret_and_plain_is_malformed},
            {"text_most_is_1_to_256", t_text_most_is_1_to_256},
            {"four_plain_and_four_secret_rules_are_the_limit", t_four_plain_and_four_secret_rules_are_the_limit},
            {"a_fifth_plain_rule_is_malformed", t_a_fifth_plain_rule_is_malformed})
