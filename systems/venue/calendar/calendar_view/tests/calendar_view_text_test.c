#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_bench.h"

enum { DEC_04_2200 = 1796414400, DEC_05_0600 = 1796443200, FIELD = VENUE_CALENDAR_TEXT };

static const char invalid_text[] = "the calendar holds text that is not valid UTF-8";

static bool setup(void) {
    return vb_open() && vb_brand(1, "Party Hall", "https://events.example/e/");
}

static bool upcoming_has(const char *part) {
    calendar_answered answered = vb_upcoming(20, 0);
    return calendar_view_vb_publish() == EVTEST_OK && vb_shows(&answered) && !vb_is_error() && vb_has(part);
}

static void t_quotes_backslashes_and_newlines_are_escaped(ctest_t *test) {
    CHECK(test, setup() && vb_published(1, 100, 900, "Say \"hi\" \\ back\nline\ttab"));
    CHECK(test, upcoming_has("Say \\\"hi\\\" \\\\ back\\u000aline\\u0009tab"));
    CHECK(test, strchr(calendar_view_vb_text(), '\n') == NULL);
}

static void t_non_ascii_names_pass_through_as_utf8(ctest_t *test) {
    static const char name[] = "Caf\xC3\xA9 \xD0\x9D\xD0\xBE\xD1\x89 \xE2\x82\xAC \xF0\x9F\x8E\xB5";
    CHECK(test, setup() && vb_published(1, 100, 900, name));
    CHECK(test, upcoming_has(name));
}

static void t_a_full_name_without_a_terminator_is_read_whole(ctest_t *test) {
    char want[FIELD + 16] = "\"name\":\"";
    CHECK(test, setup());
    memset(vb_event(1, 100, 900, "")->name, 'n', FIELD);
    memset(want + 8, 'n', FIELD);
    memcpy(want + 8 + FIELD, "\",", 3);
    CHECK(test, upcoming_has(want));
}

static void t_a_full_name_followed_by_other_fields_does_not_leak_them(ctest_t *test) {
    char want[FIELD + 16] = "\"name\":\"";
    venue_calendar_entry *entry;
    CHECK(test, setup());
    entry = vb_event(1, 100, 900, "");
    memset(entry->name, 'n', FIELD);
    memcpy(entry->slug, "slug", 4);
    memset(want + 8, 'n', FIELD);
    memcpy(want + 8 + FIELD, "\",", 3);
    CHECK(test, upcoming_has(want));
    CHECK(test, vb_has("\"url\":\"https://events.example/e/slug\"}"));
}

static void t_a_short_name_stops_at_the_first_nul(ctest_t *test) {
    static const char name[] = {'A', 'B', '\0', 'C', 'D'};
    CHECK(test, setup());
    memcpy(vb_event(1, 100, 900, "")->name, name, sizeof name);
    CHECK(test, upcoming_has("\"name\":\"AB\",\"start_utc\""));
    CHECK(test, !vb_has("CD"));
}

static void t_an_empty_name_is_an_empty_string(ctest_t *test) {
    CHECK(test, setup() && vb_published(1, 100, 900, ""));
    CHECK(test, upcoming_has("\"name\":\"\",\"start_utc\""));
}

static void t_a_brand_name_with_escapes_and_non_ascii_is_reported(ctest_t *test) {
    CHECK(test, setup() && vb_brand(2, "Caf\xC3\xA9 \"Two\"", ""));
    vb_event(1, 100, 900, "x")->core.brand = 2;
    CHECK(test, upcoming_has("\"brand\":\"Caf\xC3\xA9 \\\"Two\\\"\""));
}

static void t_the_brand_filter_matches_non_ascii_names_byte_for_byte(ctest_t *test) {
    calendar_answered answered = vb_upcoming(20, 2);
    CHECK(test, setup() && vb_brand(2, "Caf\xC3\xA9", ""));
    vb_event(1, 100, 900, "x")->core.brand = 2;
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK && vb_shows(&answered) && !vb_is_error());
    CHECK(test, vb_has("\"count\":1,\"events\":[{\"name\":\"x\",") && vb_has("\"brand\":\"Caf\xC3\xA9\""));
    answered.brand = 3;
    CHECK(test, vb_shows(&answered) && vb_has("\"count\":0,"));
}

static void t_a_full_28_byte_brand_name_is_matched_whole(ctest_t *test) {
    char name[29];
    char want[64] = "\"brand\":\"";
    memset(name, 'q', 28);
    name[28] = '\0';
    CHECK(test, setup() && vb_brand(2, name, ""));
    vb_event(1, 100, 900, "x")->core.brand = 2;
    memcpy(want + 9, name, 28);
    memcpy(want + 37, "\",", 3);
    CHECK(test, upcoming_has(want));
}

static void t_invalid_utf8_in_the_slice_is_a_tool_error(ctest_t *test) {
    calendar_answered answered = vb_upcoming(20, 0);
    vb_reply reply = {.is_error = true, .text = invalid_text};
    CHECK(test, setup() && vb_published(1, 100, 900, "Bad \xFF byte") && calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, vb_reply_is(&answered, "", &reply));
}

static void t_invalid_utf8_in_a_brand_or_a_url_is_a_tool_error(ctest_t *test) {
    calendar_answered answered = vb_upcoming(20, 0);
    vb_reply reply = {.is_error = true, .text = invalid_text};
    CHECK(test, setup() && vb_brand(2, "Bad \xC3", ""));
    vb_event(1, 100, 900, "Fine")->core.brand = 2;
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK && vb_reply_is(&answered, "", &reply));
    CHECK(test, setup() && vb_brand(1, "Party Hall", "https://x/\xE2\x82"));
    memcpy(vb_event(1, 100, 900, "Fine")->slug, "slug", 4);
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK && vb_reply_is(&answered, "", &reply));
}

static void t_a_url_is_checked_as_one_string(ctest_t *test) {
    CHECK(test, setup() && vb_brand(1, "Party Hall", "https://x/\xC3"));
    memcpy(vb_event(1, 100, 900, "Fine")->slug, "\xA9z", 2);
    CHECK(test, upcoming_has("\"url\":\"https://x/\xC3\xA9z\"}"));
}

CTEST_SUITE("calendar_view_text",
            {"quotes_backslashes_and_newlines_are_escaped", t_quotes_backslashes_and_newlines_are_escaped},
            {"non_ascii_names_pass_through_as_utf8", t_non_ascii_names_pass_through_as_utf8},
            {"a_full_name_without_a_terminator_is_read_whole", t_a_full_name_without_a_terminator_is_read_whole},
            {"a_full_name_followed_by_other_fields_does_not_leak_them",
             t_a_full_name_followed_by_other_fields_does_not_leak_them},
            {"a_short_name_stops_at_the_first_nul", t_a_short_name_stops_at_the_first_nul},
            {"an_empty_name_is_an_empty_string", t_an_empty_name_is_an_empty_string},
            {"a_brand_name_with_escapes_and_non_ascii_is_reported", t_a_brand_name_with_escapes_and_non_ascii_is_reported},
            {"the_brand_filter_matches_non_ascii_names_byte_for_byte",
             t_the_brand_filter_matches_non_ascii_names_byte_for_byte},
            {"a_full_28_byte_brand_name_is_matched_whole", t_a_full_28_byte_brand_name_is_matched_whole},
            {"invalid_utf8_in_the_slice_is_a_tool_error", t_invalid_utf8_in_the_slice_is_a_tool_error},
            {"invalid_utf8_in_a_brand_or_a_url_is_a_tool_error", t_invalid_utf8_in_a_brand_or_a_url_is_a_tool_error},
            {"a_url_is_checked_as_one_string", t_a_url_is_checked_as_one_string})
