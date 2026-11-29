#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/calendar/caltool/caltool.h"

void ctfx_reset(void);
void ctfx_set_brand(uint8_t brand, const char *name, const char *url_base);
cal_event_core_t ctfx_core(unsigned n, int64_t start, int64_t end, uint8_t brand);
void ctfx_put(const cal_event_core_t *c, const char *name, size_t name_len, const char *slug);
void ctfx_add(unsigned n, int64_t start, int64_t end, uint8_t brand, const char *name, const char *slug);
void ctfx_set_now(int64_t now_utc);
bool ctfx_call(const char *args_json, size_t text_cap, bool *is_error);
bool ctfx_call_ctx(void *ctx, bool *is_error);
const char *ctfx_text(void);
const json_value_t *ctfx_result(void);
const json_value_t *ctfx_member(const json_value_t *obj, const char *key);
bool ctfx_member_is(const json_value_t *obj, const char *key, const char *expected);
bool ctfx_member_is_bytes(const json_value_t *obj, const char *key, const char *expected, size_t n);
int64_t ctfx_member_int(const json_value_t *obj, const char *key);
bool ctfx_member_bool(const json_value_t *obj, const char *key);
const cal_slice_t *ctfx_slice(void);

static void setup(void) {
    ctfx_reset();
    ctfx_set_brand(1, "Party Hall", "https://events.example/e/");
}

static const json_value_t *first_event(ctest_t *t) {
    bool is_error = true;
    CHECK(t, ctfx_call(NULL, 16384, &is_error));
    CHECK(t, !is_error);
    return json_at(ctfx_member(ctfx_result(), "events"), 0);
}

static void t_quotes_backslashes_and_newlines_are_escaped(ctest_t *t) {
    static const char name[] = "Say \"hi\" \\ back\nline\ttab";
    const json_value_t *e;
    setup();
    ctfx_add(1, 100, 900, 1, name, "");
    e = first_event(t);
    CHECK(t, strchr(ctfx_text(), '\n') == NULL);
    CHECK(t, strstr(ctfx_text(), "Say \\\"hi\\\" \\\\ back\\u000aline\\u0009tab") != NULL);
    CHECK(t, ctfx_member_is(e, "name", name));
}

static void t_non_ascii_names_pass_through_as_utf8(ctest_t *t) {
    static const char name[] = "Caf\xC3\xA9 \xD0\x9D\xD0\xBE\xD1\x89 \xE2\x82\xAC \xF0\x9F\x8E\xB5";
    setup();
    ctfx_add(1, 100, 900, 1, name, "");
    CHECK(t, ctfx_member_is(first_event(t), "name", name));
    CHECK(t, strstr(ctfx_text(), name) != NULL);
}

static void t_a_full_name_without_a_terminator_is_read_whole(ctest_t *t) {
    char name[CAL_TEXT + 1];
    cal_event_core_t c;
    setup();
    memset(name, 'n', CAL_TEXT);
    name[CAL_TEXT] = '\0';
    c = ctfx_core(1, 100, 900, 1);
    ctfx_put(&c, name, CAL_TEXT, "slug");
    CHECK(t, ctfx_member_is_bytes(first_event(t), "name", name, CAL_TEXT));
}

static void t_a_full_name_followed_by_other_fields_does_not_leak_them(ctest_t *t) {
    char name[CAL_TEXT + 1];
    const json_value_t *e;
    setup();
    memset(name, 'n', CAL_TEXT);
    name[CAL_TEXT] = '\0';
    ctfx_add(1, 100, 900, 1, name, "slug");
    e = first_event(t);
    CHECK(t, ctfx_member_is(e, "url", "https://events.example/e/slug"));
    CHECK(t, ctfx_member_is_bytes(e, "name", name, CAL_TEXT));
}

static void t_a_short_name_stops_at_the_first_nul(ctest_t *t) {
    static const char name[] = {'A', 'B', '\0', 'C', 'D'};
    cal_event_core_t c;
    setup();
    c = ctfx_core(1, 100, 900, 1);
    ctfx_put(&c, name, sizeof name, "");
    CHECK(t, ctfx_member_is(first_event(t), "name", "AB"));
}

static void t_an_empty_name_is_an_empty_string(ctest_t *t) {
    setup();
    ctfx_add(1, 100, 900, 1, "", "");
    CHECK(t, ctfx_member_is(first_event(t), "name", ""));
}

static void t_a_brand_name_with_escapes_and_non_ascii_is_reported(ctest_t *t) {
    setup();
    ctfx_set_brand(2, "Caf\xC3\xA9 \"Two\"", "");
    ctfx_add(1, 100, 900, 2, "x", "");
    CHECK(t, ctfx_member_is(first_event(t), "brand", "Caf\xC3\xA9 \"Two\""));
}

static void t_the_brand_filter_matches_non_ascii_names_byte_for_byte(ctest_t *t) {
    bool is_error = true;
    setup();
    ctfx_set_brand(2, "Caf\xC3\xA9", "");
    ctfx_add(1, 100, 900, 2, "x", "");
    CHECK(t, ctfx_call("{\"brand\":\"CAF\\u00e9\"}", 4096, &is_error));
    CHECK(t, !is_error);
    CHECK(t, ctfx_member_is(first_event(t), "name", "x"));
    CHECK(t, ctfx_call("{\"brand\":\"CAF\\u00c9\"}", 4096, &is_error));
    CHECK(t, is_error);
}

static void t_a_full_28_byte_brand_name_is_matched_whole(ctest_t *t) {
    char name[29];
    char args[64];
    bool is_error = true;
    setup();
    memset(name, 'q', 28);
    name[28] = '\0';
    ctfx_set_brand(2, name, "");
    ctfx_add(1, 100, 900, 2, "x", "");
    strcpy(args, "{\"brand\":\"");
    strcat(args, name);
    strcat(args, "\"}");
    CHECK(t, ctfx_call(args, 4096, &is_error));
    CHECK(t, !is_error);
    CHECK(t, ctfx_member_is_bytes(first_event(t), "brand", name, 28));
}

static void t_invalid_utf8_in_the_slice_is_a_tool_error(ctest_t *t) {
    bool is_error = false;
    setup();
    ctfx_add(1, 100, 900, 1, "Bad \xFF byte", "");
    CHECK(t, ctfx_call(NULL, 4096, &is_error));
    CHECK(t, is_error);
    CHECK_EQ_STR(t, ctfx_text(), "the calendar holds text that is not valid UTF-8");
}

CTEST_SUITE("caltool_text", { "quotes_backslashes_and_newlines_are_escaped", t_quotes_backslashes_and_newlines_are_escaped },
            { "non_ascii_names_pass_through_as_utf8", t_non_ascii_names_pass_through_as_utf8 },
            { "a_full_name_without_a_terminator_is_read_whole", t_a_full_name_without_a_terminator_is_read_whole },
            { "a_full_name_followed_by_other_fields_does_not_leak_them",
              t_a_full_name_followed_by_other_fields_does_not_leak_them },
            { "a_short_name_stops_at_the_first_nul", t_a_short_name_stops_at_the_first_nul },
            { "an_empty_name_is_an_empty_string", t_an_empty_name_is_an_empty_string },
            { "a_brand_name_with_escapes_and_non_ascii_is_reported",
              t_a_brand_name_with_escapes_and_non_ascii_is_reported },
            { "the_brand_filter_matches_non_ascii_names_byte_for_byte",
              t_the_brand_filter_matches_non_ascii_names_byte_for_byte },
            { "a_full_28_byte_brand_name_is_matched_whole", t_a_full_28_byte_brand_name_is_matched_whole },
            { "invalid_utf8_in_the_slice_is_a_tool_error", t_invalid_utf8_in_the_slice_is_a_tool_error })
