#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_bench.h"

enum { DEC_04_2200 = 1796414400, DEC_05_0600 = 1796443200, NOON_DEC_4 = 1796378400 };

static bool one_reply_for(uint16_t tool, uint8_t outcome) {
    calendar_answered answered = calendar_view_vb_answered(tool, outcome);
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply fixed;
    answered.limit = 3;
    answered.first_night = answered.last_night = calendar_view_vb_day("2026-12-04");
    if (calendar_view_vb_deliver(&answered, "x", true) != EVTEST_OK) return false;
    if (evtest_output_count(calendar_view_vb_get()) != 1u) return false;
    if (!evtest_output(calendar_view_vb_get(), 0, &head, &payload) || head.kind != CALENDAR_CALL_REPLY) return false;
    memcpy(&fixed, payload, sizeof fixed);
    return fixed.conn == 0x1122334455667788u && fixed.overflow == 0u && fixed.bytes == head.len - CALL_REPLY_BYTES;
}

static void t_every_answer_gets_one_reply_for_its_conn(ctest_t *test) {
    CHECK(test, vb_standard() && calendar_view_vb_publish() == EVTEST_OK);
    for (uint16_t tool = 0; tool <= CALENDAR_TOOLS; tool++) {
        for (uint16_t outcome = 0; outcome <= UINT8_MAX; outcome++) CHECK(test, one_reply_for(tool, (uint8_t)outcome));
    }
}

static bool two_events_staged(void) {
    return vb_standard() && vb_series(1, "Monthly Example") && vb_published(1, DEC_04_2200, DEC_05_0600, "Example Night") &&
           vb_link(1, 1) && vb_published(2, DEC_04_2200 + 3600, DEC_05_0600 + 3600, "Second Example") &&
           calendar_view_vb_publish() == EVTEST_OK;
}

static bool series_line_is(const char *upcoming) {
    calendar_answered series = vb_list_series();
    char want[128] = "1 series.\nMonthly Example | upcoming: ";
    strcat(want, upcoming);
    strcat(want, " | id: 5e000000-0000-0000-0000-000000000001\n");
    return vb_shows(&series) && vb_text_is(want);
}

static void t_a_new_call_time_changes_upcoming_events_and_list_series(ctest_t *test) {
    calendar_answered upcoming = vb_upcoming(20, 0);
    CHECK(test, two_events_staged());
    vb_set_now(NOON_DEC_4);
    CHECK(test, series_line_is("1"));
    CHECK(test, vb_shows(&upcoming) && vb_has("\"count\":2,"));
    vb_set_now(DEC_05_0600 + 1);
    CHECK(test, series_line_is("0"));
    CHECK(test, vb_shows(&upcoming) && vb_has("\"count\":1,"));
    CHECK(test, vb_has("\"now_utc\":\"2026-12-05T04:00:01Z\"") && !vb_is_error());
}

static void t_a_read_is_not_an_error_and_an_argument_text_is(ctest_t *test) {
    calendar_answered find = vb_date("2026-12-04");
    calendar_answered series = vb_list_series();
    calendar_answered bad = calendar_view_vb_answered(CALENDAR_VIEW_TOOL_FIND, CALENDAR_OUTCOME_BAD_ARGUMENTS);
    CHECK(test, vb_standard() && calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, vb_shows(&find) && !vb_is_error());
    CHECK(test, vb_shows(&series) && !vb_is_error());
    CHECK(test, calendar_view_vb_deliver(&bad, "unknown series", false) == EVTEST_OK && vb_is_error());
}

static void t_the_module_reads_one_selector_and_emits_one_kind(ctest_t *test) {
    CHECK_EQ_U64(test, calendar_view_module.read_count, 1u);
    CHECK_EQ_U64(test, calendar_view_module.handler_count, 1u);
    CHECK_EQ_U64(test, calendar_view_module.handlers[0].kind, CALENDAR_ANSWERED);
    CHECK_EQ_U64(test, calendar_view_module.handlers[0].emit_count, 1u);
    CHECK_EQ_U64(test, calendar_view_module.handlers[0].emits[0].kind, CALENDAR_CALL_REPLY);
    CHECK_EQ_U64(test, calendar_view_module.handlers[0].emits[0].most, 1u);
    CHECK_EQ_U64(test, calendar_view_module.state_bytes, 0u);
    CHECK_EQ_U64(test, calendar_view_module.selector_count, 0u);
    CHECK_EQ_U64(test, calendar_view_module.scratch_bytes, sizeof(calendar_view_scratch));
}

static bool stage_long_names(unsigned count) {
    char name[VENUE_CALENDAR_TEXT + 1];
    char base[VENUE_CALENDAR_BRAND_URL + 1];
    memset(name, 1, VENUE_CALENDAR_TEXT);
    name[VENUE_CALENDAR_TEXT] = '\0';
    memset(base, 1, VENUE_CALENDAR_BRAND_URL);
    base[VENUE_CALENDAR_BRAND_URL] = '\0';
    if (!vb_open() || !vb_brand(1, name, base)) return false;
    for (unsigned number = 1; number <= count; number++) {
        venue_calendar_entry *entry = vb_event(number, 100 + (int64_t)number, 900, name);
        if (entry == NULL) return false;
        memset(entry->slug, 1, sizeof entry->slug);
    }
    return true;
}

static bool overflow_reply(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply fixed;
    if (evtest_output_count(calendar_view_vb_get()) != 1u) return false;
    if (!evtest_output(calendar_view_vb_get(), 0, &head, &payload) || head.kind != CALENDAR_CALL_REPLY) return false;
    memcpy(&fixed, payload, sizeof fixed);
    return fixed.overflow == 1u && fixed.bytes == 0u && head.len == CALL_REPLY_BYTES;
}

static void t_a_reply_over_the_text_cap_is_flagged_as_overflow(ctest_t *test) {
    calendar_answered answered = vb_upcoming(50, 0);
    CHECK(test, stage_long_names(50) && calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, calendar_view_vb_deliver(&answered, "", false) == EVTEST_OK && overflow_reply());
}

static void t_an_invalid_text_after_an_overflowing_prefix_is_still_an_overflow(ctest_t *test) {
    calendar_answered answered = vb_upcoming(50, 0);
    CHECK(test, stage_long_names(50));
    memcpy(vb_staged()->events[49].name, "\xFF", 2);
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK && calendar_view_vb_deliver(&answered, "", false) == EVTEST_OK && overflow_reply());
}

static void t_an_invalid_text_before_the_cap_is_the_error_text(ctest_t *test) {
    calendar_answered answered = vb_upcoming(50, 0);
    vb_reply reply = {.is_error = true, .text = "the calendar holds text that is not valid UTF-8"};
    CHECK(test, stage_long_names(50));
    memcpy(vb_staged()->events[3].name, "\xFF", 2);
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK && vb_reply_is(&answered, "", &reply));
}

static bool renders_too_long(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply fixed;
    static char text[ROWS_TEXT_MAX + 1];
    core_buf_t buffer;
    if (evtest_output_count(calendar_view_vb_get()) != 1u) return false;
    if (!evtest_output(calendar_view_vb_get(), 0, &head, &payload) || head.kind != CALENDAR_CALL_REPLY) return false;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.overflow != 0u || !core_buf_init(&buffer, text, ROWS_TEXT_MAX)) return false;
    return rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) == ROWS_TOO_LONG;
}

static void t_an_invalid_text_after_a_prefix_past_the_cap_is_a_text_too_long(ctest_t *test) {
    calendar_answered answered = vb_upcoming(50, 0);
    CHECK(test, stage_long_names(30) && calendar_view_vb_publish() == EVTEST_OK);
    CHECK(test, calendar_view_vb_deliver(&answered, "", false) == EVTEST_OK && renders_too_long());
    memcpy(vb_staged()->events[29].name, "\xFF", 2);
    CHECK(test, calendar_view_vb_publish() == EVTEST_OK && calendar_view_vb_deliver(&answered, "", false) == EVTEST_OK && renders_too_long());
}

CTEST_SUITE("calendar_view_reply",
            {"every_answer_gets_one_reply_for_its_conn", t_every_answer_gets_one_reply_for_its_conn},
            {"a_new_call_time_changes_upcoming_events_and_list_series",
             t_a_new_call_time_changes_upcoming_events_and_list_series},
            {"a_read_is_not_an_error_and_an_argument_text_is", t_a_read_is_not_an_error_and_an_argument_text_is},
            {"the_module_reads_one_selector_and_emits_one_kind", t_the_module_reads_one_selector_and_emits_one_kind},
            {"a_reply_over_the_text_cap_is_flagged_as_overflow", t_a_reply_over_the_text_cap_is_flagged_as_overflow},
            {"an_invalid_text_after_an_overflowing_prefix_is_still_an_overflow",
             t_an_invalid_text_after_an_overflowing_prefix_is_still_an_overflow},
            {"an_invalid_text_before_the_cap_is_the_error_text", t_an_invalid_text_before_the_cap_is_the_error_text},
            {"an_invalid_text_after_a_prefix_past_the_cap_is_a_text_too_long",
             t_an_invalid_text_after_a_prefix_past_the_cap_is_a_text_too_long})
