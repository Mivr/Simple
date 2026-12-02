#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credfx.h"
#include "lib/fmt/jw/jw.h"

enum { EXPECTED_ROOM = 16, JW_ROOM = 1024, ASCII_COUNT = 128, CONTROL_COUNT = 700 };

static credfx_template g_built;
static credfx_filled g_filled;
static const credfx_store g_empty = {NULL, 0, "none.example"};
static char g_jw_room[JW_ROOM];
static char g_controls[CONTROL_COUNT];

static cred_rc json_over_most(core_str_t input, uint32_t most) {
    credfx_clear(&g_built);
    credfx_op(&g_built, CRED_JSON_STRING, 1, 0);
    credfx_raw(&g_built, CRED_LITERAL, input);
    return credfx_fill_most(&g_filled, credfx_str(&g_built), &g_empty, most);
}

static cred_rc json_over(core_str_t input) {
    return json_over_most(input, CRED_BODY_MAX);
}

static core_str_t jw_string(core_str_t input) {
    core_buf_t buf;
    json_writer_t writer;
    core_str_t none = {NULL, 0};
    if (!core_buf_init(&buf, g_jw_room, sizeof g_jw_room) || !json_w_init(&writer, &buf)) {
        return none;
    }
    json_w_string(&writer, input);
    return json_w_done(&writer) ? core_buf_str(&buf) : none;
}

static void expected_for(unsigned value, char expected[EXPECTED_ROOM]) {
    if (value == '"' || value == '\\') {
        (void)snprintf(expected, EXPECTED_ROOM, "\"\\%c\"", (char)value);
    } else if (value < 0x20) {
        (void)snprintf(expected, EXPECTED_ROOM, "\"\\u%04x\"", value);
    } else {
        (void)snprintf(expected, EXPECTED_ROOM, "\"%c\"", (char)value);
    }
}

static void t_every_ascii_byte_is_escaped_as_json_requires(ctest_t *test) {
    char expected[EXPECTED_ROOM];
    for (unsigned value = 0; value < ASCII_COUNT; value++) {
        char single = (char)value;
        core_str_t input = {&single, 1};
        expected_for(value, expected);
        CHECK(test, json_over(input) == CRED_OK);
        CHECK(test, credfx_output_is(&g_filled, expected));
        CHECK(test, core_str_eq(credfx_output(&g_filled), jw_string(input)));
    }
}

static void t_every_lone_byte_from_0x80_is_malformed(ctest_t *test) {
    for (unsigned value = ASCII_COUNT; value < 256; value++) {
        char single = (char)value;
        core_str_t input = {&single, 1};
        CHECK(test, json_over(input) == CRED_MALFORMED);
        CHECK_EQ_U64(test, core_buf_len(&g_filled.buf), 0);
        CHECK(test, jw_string(input).ptr == NULL);
    }
}

static void t_all_ascii_bytes_in_one_string_equal_the_json_writer(ctest_t *test) {
    char all[ASCII_COUNT];
    core_str_t input = {all, sizeof all};
    for (unsigned value = 0; value < ASCII_COUNT; value++) {
        all[value] = (char)value;
    }
    CHECK(test, json_over(input) == CRED_OK);
    CHECK(test, core_str_eq(credfx_output(&g_filled), jw_string(input)));
    CHECK(test, credfx_output(&g_filled).len > ASCII_COUNT);
}

static void t_valid_utf8_passes_and_invalid_utf8_is_malformed(ctest_t *test) {
    static const char *const good[] = {"\xc3\xa9", "\xe2\x82\xac", "\xf0\x9f\x98\x80", "a\xd0\x96z"};
    static const char *const bad[] = {"\xc0\x80", "\xed\xa0\x80", "\xe2\x82", "\xf4\x90\x80\x80", "\xc3", "a\xff"};
    for (size_t index = 0; index < sizeof good / sizeof good[0]; index++) {
        core_str_t input = credfx_view(good[index]);
        CHECK(test, json_over(input) == CRED_OK);
        CHECK(test, core_str_eq(credfx_output(&g_filled), jw_string(input)));
    }
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, json_over(credfx_view(bad[index])) == CRED_MALFORMED);
        CHECK(test, credfx_zero_after(g_filled.storage, 0, sizeof g_filled.storage));
    }
}

static void t_an_escaped_string_above_its_most_is_too_long(ctest_t *test) {
    core_str_t input = {g_controls, 680};
    memset(g_controls, 0x01, sizeof g_controls);
    CHECK(test, json_over_most(input, 4096) == CRED_OK);
    CHECK_EQ_U64(test, credfx_output(&g_filled).len, 680 * 6 + 2);
    input.len = sizeof g_controls;
    CHECK(test, json_over_most(input, 4096) == CRED_TOO_LONG);
    CHECK_EQ_U64(test, core_buf_len(&g_filled.buf), 0);
}

CTEST_SUITE("cred_json", {"every_ascii_byte_is_escaped_as_json_requires", t_every_ascii_byte_is_escaped_as_json_requires},
            {"every_lone_byte_from_0x80_is_malformed", t_every_lone_byte_from_0x80_is_malformed},
            {"all_ascii_bytes_in_one_string_equal_the_json_writer",
             t_all_ascii_bytes_in_one_string_equal_the_json_writer},
            {"valid_utf8_passes_and_invalid_utf8_is_malformed", t_valid_utf8_passes_and_invalid_utf8_is_malformed},
            {"an_escaped_string_above_its_most_is_too_long", t_an_escaped_string_above_its_most_is_too_long})
