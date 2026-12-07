#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_bench.h"

enum { DEC_04_2200 = 1796414400, DEC_05_0600 = 1796443200, EXPECTED_BYTES = 4096, WINDOW = 43 };

static char expected[EXPECTED_BYTES];
static size_t expected_bytes;

static void expect_text(const char *text, size_t length) {
    memcpy(expected + expected_bytes, text, length);
    expected_bytes += length;
    expected[expected_bytes] = '\0';
}

static void expect_literal(const char *text) {
    expect_text(text, strlen(text));
}

static void expect_shown(const char *name, size_t length) {
    for (size_t index = 0; index < length; index++) {
        unsigned char byte = (unsigned char)name[index];
        char shown = (byte < 0x20u || byte == 0x7fu) ? ' ' : (char)byte;
        expect_text(&shown, 1);
    }
}

static void window_of(unsigned number, char *name) {
    for (unsigned index = 0; index < WINDOW; index++) {
        unsigned byte = 1u + ((number - 1u) * WINDOW + index) % 127u;
        name[index] = (char)byte;
    }
    name[WINDOW] = '\0';
}

static void expect_event_line(unsigned number, const char *name) {
    char line[128];
    size_t length = (size_t)snprintf(line, sizeof line, "2026-12-04 22:%02u-06:00 ", number - 1u);
    expect_text(line, length);
    expect_shown(name, strlen(name));
    length = (size_t)snprintf(line, sizeof line, " | series: none | status: published | id: e1000000-0000-0000-0000-0000000000%02x\n", number);
    expect_text(line, length);
}

static void t_user_texts_are_written_as_caltool_wrote_them(ctest_t *test) {
    calendar_answered answered = vb_date("2026-12-04");
    char name[WINDOW + 1];
    CHECK(test, vb_standard());
    expected_bytes = 0;
    expect_literal("3 events on the night of 2026-12-04 (local time).\n");
    for (unsigned number = 1; number <= 3; number++) {
        window_of(number, name);
        CHECK(test, vb_published(number, DEC_04_2200 + (int64_t)(number - 1u) * 60, DEC_05_0600, name));
        expect_event_line(number, name);
    }
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK && vb_shows(&answered) && !vb_is_error());
    CHECK(test, vb_text_is(expected));
}

static void t_a_series_name_is_written_the_same_way(ctest_t *test) {
    calendar_answered answered = vb_list_series();
    char name[VENUE_CALENDAR_TEXT + 1];
    char line[128];
    CHECK(test, vb_open());
    expected_bytes = 0;
    expect_literal("3 series.\n");
    for (unsigned number = 1; number <= 3; number++) {
        for (unsigned index = 0; index < VENUE_CALENDAR_TEXT; index++) name[index] = (char)(1u + ((number - 1u) * 56u + index) % 127u);
        name[VENUE_CALENDAR_TEXT] = '\0';
        CHECK(test, vb_series(number, name));
        expect_shown(name, strlen(name));
        snprintf(line, sizeof line, " | upcoming: 0 | id: 5e000000-0000-0000-0000-00000000000%u\n", number);
        expect_text(line, strlen(line));
    }
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK && vb_shows(&answered) && !vb_is_error());
    CHECK(test, vb_text_is(expected));
}

static void t_a_byte_that_is_no_utf8_by_itself_refuses_the_whole_answer(ctest_t *test) {
    calendar_answered answered = vb_date("2026-12-04");
    vb_reply reply = {.is_error = true, .text = "the calendar holds text that is not valid UTF-8"};
    CHECK(test, vb_standard());
    for (unsigned byte = 0x80u; byte <= 0xffu; byte++) {
        char name[4] = {'x', (char)byte, 'y', '\0'};
        memset(vb_staged(), 0, sizeof *vb_staged());
        CHECK(test, vb_brand(1, "Party Hall", "") && vb_published(1, DEC_04_2200, DEC_05_0600, name));
        CHECK(test, calendar_view_vb_publish() == EVTEST_OK && vb_reply_is(&answered, "", &reply));
    }
}

static void t_a_valid_sequence_of_each_length_is_written_whole(ctest_t *test) {
    static const char name[] = "a\xC2\xA9 b\xE2\x82\xAC c\xF0\x9F\x8E\xB5 d";
    calendar_answered answered = vb_date("2026-12-04");
    char line[256];
    CHECK(test, vb_standard() && vb_published(1, DEC_04_2200, DEC_05_0600, name) && calendar_view_vb_publish() == EVTEST_OK);
    snprintf(line, sizeof line, "1 event on the night of 2026-12-04 (local time).\n2026-12-04 22:00-06:00 %s | series: none | "
             "status: published | id: e1000000-0000-0000-0000-000000000001\n", name);
    CHECK(test, vb_shows(&answered) && vb_text_is(line));
}

static void t_an_empty_name_is_no_name(ctest_t *test) {
    calendar_answered answered = vb_date("2026-12-04");
    CHECK(test, vb_standard() && vb_published(1, DEC_04_2200, DEC_05_0600, "") && calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, vb_shows(&answered) && vb_has("22:00-06:00 (no name) | series: none"));
}

CTEST_SUITE("calendar_view_user",
            {"user_texts_are_written_as_caltool_wrote_them", t_user_texts_are_written_as_caltool_wrote_them},
            {"a_series_name_is_written_the_same_way", t_a_series_name_is_written_the_same_way},
            {"a_byte_that_is_no_utf8_by_itself_refuses_the_whole_answer",
             t_a_byte_that_is_no_utf8_by_itself_refuses_the_whole_answer},
            {"a_valid_sequence_of_each_length_is_written_whole", t_a_valid_sequence_of_each_length_is_written_whole},
            {"an_empty_name_is_no_name", t_an_empty_name_is_no_name})
