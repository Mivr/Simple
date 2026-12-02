#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credfx.h"

enum { BODY_ROOM = 1024, PAYLOAD_ROOM = 80, TEXT_MOST = 256 };

static const char g_token[] = "FakeTok3n-not-real-0000-abcdefghijklmnop";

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

static int write_message(const char *secret, const char *message, bool plain_first) {
    if (plain_first) {
        return snprintf(g_body, sizeof g_body, "{\"error_message\":\"%s\",\"tok\":\"%s\"}", message, secret);
    }
    return snprintf(g_body, sizeof g_body, "{\"tok\":\"%s\",\"error_message\":\"%s\"}", secret, message);
}

static cred_rc read_message(const char *secret, const char *message, bool plain_first) {
    credfx_clear(&g_rules);
    credfx_text(&g_rules, CRED_TAKEN, "tok");
    add_plain(CRED_PLAIN_TEXT, TEXT_MOST, "error_message");
    return cred_capture(credfx_str(&g_rules), written(write_message(secret, message, plain_first)), &g_captured);
}

static bool refused(void) {
    return g_captured.plain_count == 1 && g_captured.plain_state[0] == CRED_PLAIN_REFUSED &&
           g_captured.plain_text[0].ptr == NULL && g_captured.plain_text[0].len == 0 && g_captured.plain_number[0] == 0;
}

static bool given(const char *text) {
    return g_captured.plain_count == 1 && g_captured.plain_state[0] == CRED_PLAIN_GIVEN &&
           core_str_eq(g_captured.plain_text[0], view(text));
}

static bool message_refused(const char *secret, const char *message) {
    return read_message(secret, message, false) == CRED_OK && refused() && g_captured.count == 1;
}

static bool message_given(const char *secret, const char *message) {
    return read_message(secret, message, false) == CRED_OK && given(message) && g_captured.count == 1;
}

static void t_a_text_sharing_a_run_with_a_secret_is_refused(ctest_t *test) {
    CHECK(test, message_refused(g_token, "bad token FakeTok3n-not-real-0000-abcdef"));
    CHECK(test, message_given(g_token, "bad token FakeTok"));
}

static void t_a_shared_run_at_the_start_middle_or_end_is_refused(ctest_t *test) {
    CHECK(test, message_refused(g_token, "FakeTok3n- and more"));
    CHECK(test, message_refused(g_token, "xx real-0000-ab yy"));
    CHECK(test, message_refused(g_token, "see ghijklmnop"));
    CHECK(test, message_refused(g_token, "ijklmnop and so on"));
    CHECK(test, message_refused(g_token, "it was FakeTok3"));
    CHECK(test, message_given(g_token, "it was FakeTok"));
}

static void t_a_mixed_run_needs_8_bytes(ctest_t *test) {
    CHECK(test, message_refused(g_token, "<<-not-rea>>"));
    CHECK(test, message_given(g_token, "<<-not-re>>"));
    CHECK(test, message_refused("tok_123456789012345_zz", "k_1234567"));
    CHECK(test, message_refused("tok_123456789012345_zz", "_1234567"));
    CHECK(test, message_given("tok_123456789012345_zz", "_123456"));
}

static void t_a_hex_run_needs_10_bytes(ctest_t *test) {
    CHECK(test, message_refused("tok_0123456789abcdef_zz", "x 23456789ab y"));
    CHECK(test, message_given("tok_0123456789abcdef_zz", "x 3456789ab y"));
    CHECK(test, message_given("tok_0123456789abcdef_zz", "x 3456789ABC y"));
}

static void t_a_decimal_run_needs_12_bytes(ctest_t *test) {
    CHECK(test, message_refused("tok_123456789012345_zz", "n 234567890123 n"));
    CHECK(test, message_given("tok_123456789012345_zz", "n 34567890123 n"));
    CHECK(test, message_given(g_token, "order 0000 of 0000"));
}

static void t_the_whole_secret_and_a_piece_are_still_refused(ctest_t *test) {
    CHECK(test, message_refused(g_token, "bad FakeTok3n-not-real-0000-abcdefghijklmnop!"));
    CHECK(test, message_refused(g_token, "-not-real-"));
    CHECK(test, message_refused(g_token, g_token));
    CHECK(test, message_refused("Sh0rt7x", "Sh0rt7x"));
}

static void t_the_order_of_the_fields_does_not_matter(ctest_t *test) {
    CHECK(test, read_message(g_token, "bad token FakeTok3n-not-real", true) == CRED_OK && refused());
    CHECK(test, read_message(g_token, "bad token FakeTok3n-not-real", false) == CRED_OK && refused());
    CHECK(test, read_message(g_token, "bad token FakeTok", true) == CRED_OK && given("bad token FakeTok"));
    CHECK(test, read_message(g_token, "bad token FakeTok", false) == CRED_OK && given("bad token FakeTok"));
}

static int write_two(const char *message) {
    return snprintf(g_body, sizeof g_body, "{\"one\":\"Inv3nted-first-value\",\"two\":\"%s\",\"error_message\":\"%s\"}",
                    g_token, message);
}

static cred_rc read_two(const char *message) {
    credfx_clear(&g_rules);
    credfx_text(&g_rules, CRED_TAKEN, "one");
    credfx_text(&g_rules, CRED_TAKEN, "two");
    add_plain(CRED_PLAIN_TEXT, TEXT_MOST, "error_message");
    return cred_capture(credfx_str(&g_rules), written(write_two(message)), &g_captured);
}

static void t_a_run_shared_with_only_the_second_secret_is_refused(ctest_t *test) {
    CHECK(test, read_two("x abcdefghij x") == CRED_OK && refused() && g_captured.count == 2);
    CHECK(test, read_two("Inv3nte and FakeTok3") == CRED_OK && refused());
    CHECK(test, read_two("Inv3nte and FakeTok") == CRED_OK && given("Inv3nte and FakeTok"));
}

static void t_a_secret_shorter_than_the_minimum_is_not_searched(ctest_t *test) {
    CHECK(test, message_given("Sh0rt7x", "the Sh0rt7x value"));
    CHECK(test, message_given("12345678901", "id 12345678901 ok"));
    CHECK(test, message_given("abcdef012", "x abcdef012 x"));
    CHECK(test, message_refused("12345678901", "12345678901"));
}

static cred_rc read_number(const char *secret, const char *digits) {
    credfx_clear(&g_rules);
    credfx_text(&g_rules, CRED_TAKEN, "tok");
    add_plain(CRED_PLAIN_NUMBER, UINT32_MAX, "error_message");
    return cred_capture(credfx_str(&g_rules),
                        written(snprintf(g_body, sizeof g_body, "{\"tok\":\"%s\",\"error_message\":%s}", secret, digits)),
                        &g_captured);
}

static void t_a_number_sharing_12_digits_with_a_secret_is_refused(ctest_t *test) {
    CHECK(test, read_number("tok-x000012345678-y", "\"000012345678\"") == CRED_OK && refused());
    CHECK(test, read_number("tok-x000012345678-y", "\"00012345678\"") == CRED_OK);
    CHECK(test, g_captured.plain_state[0] == CRED_PLAIN_GIVEN && g_captured.plain_number[0] == 12345678);
    CHECK(test, read_number("tok-x000012345678-y", "12345678") == CRED_OK && g_captured.plain_state[0] == CRED_PLAIN_GIVEN);
}

static void t_a_refusal_carries_no_byte_of_the_run(ctest_t *test) {
    CHECK(test, message_refused(g_token, "bad token FakeTok3n-not-real-0000-abcdef"));
    CHECK(test, !credfx_holds((const char *)&g_captured, sizeof g_captured, "FakeTok3"));
    CHECK(test, !credfx_holds((const char *)&g_captured, sizeof g_captured, "bad token"));
}

CTEST_SUITE("cred_run", {"a_text_sharing_a_run_with_a_secret_is_refused", t_a_text_sharing_a_run_with_a_secret_is_refused},
            {"a_shared_run_at_the_start_middle_or_end_is_refused", t_a_shared_run_at_the_start_middle_or_end_is_refused},
            {"a_mixed_run_needs_8_bytes", t_a_mixed_run_needs_8_bytes},
            {"a_hex_run_needs_10_bytes", t_a_hex_run_needs_10_bytes},
            {"a_decimal_run_needs_12_bytes", t_a_decimal_run_needs_12_bytes},
            {"the_whole_secret_and_a_piece_are_still_refused", t_the_whole_secret_and_a_piece_are_still_refused},
            {"the_order_of_the_fields_does_not_matter", t_the_order_of_the_fields_does_not_matter},
            {"a_run_shared_with_only_the_second_secret_is_refused", t_a_run_shared_with_only_the_second_secret_is_refused},
            {"a_secret_shorter_than_the_minimum_is_not_searched", t_a_secret_shorter_than_the_minimum_is_not_searched},
            {"a_number_sharing_12_digits_with_a_secret_is_refused", t_a_number_sharing_12_digits_with_a_secret_is_refused},
            {"a_refusal_carries_no_byte_of_the_run", t_a_refusal_carries_no_byte_of_the_run})
