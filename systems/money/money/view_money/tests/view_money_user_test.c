#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_money/tests/view_money_bench.h"

static const char identity_text[] = "00000000-0000-4000-8000-000000000001";

static bool shows_bytes(const money_answered_money *answered, const char *expected, size_t length) {
    core_str_t shown;
    bool flagged = false;
    if (vmb_deliver(answered, "") != EVTEST_OK || !vmb_rendered(&shown, &flagged)) return false;
    if (shown.len < length) return false;
    for (size_t position = 0; position + length <= shown.len; position++) {
        if (memcmp(shown.ptr + position, expected, length) == 0) return true;
    }
    return false;
}

static bool name_is_written_raw(unsigned byte) {
    money_answered_money get = vmb_get_night("2026-12-12");
    money_answered_money list = vmb_list("2026-12-12", "2026-12-12", 0);
    char expected[96];
    size_t length;
    memset(vmb_venue()->calendar.events[0].name, 0, MONEY_VENUE_TEXT);
    memcpy(vmb_venue()->calendar.events[0].name, (char[]){'a', (char)byte, 'b'}, 3);
    if (vmb_publish_venue() != EVTEST_OK) return false;
    vmb_hold(true);
    memcpy(expected, "Events: a", 9);
    expected[9] = (char)byte;
    memcpy(expected + 10, "b (event ", 9);
    memcpy(expected + 19, identity_text, 36);
    length = 55;
    if (!shows_bytes(&get, expected, length)) return false;
    memcpy(expected, "| events: a", 11);
    expected[11] = (char)byte;
    expected[12] = 'b';
    expected[13] = '\n';
    return shows_bytes(&list, expected, 14);
}

static void t_user_texts_are_written_as_moneytool_wrote_them(ctest_t *test) {
    CHECK(test, vmb_reset() && vmb_event(identity_text, "2026-12-12", 20, "x"));
    vmb_set_now(vmb_local("2026-12-20", 12, 0));
    for (unsigned byte = 1; byte <= UINT8_MAX; byte++) {
        CHECK(test, name_is_written_raw(byte));
    }
    vmb_hold(false);
}

static void t_a_name_is_cut_at_its_first_terminator_and_an_empty_one_is_named(ctest_t *test) {
    money_answered_money get = vmb_get_night("2026-12-12");
    CHECK(test, vmb_reset() && vmb_event(identity_text, "2026-12-12", 20, "x"));
    memcpy(vmb_venue()->calendar.events[0].name, "ab\0cd", 5);
    vmb_set_now(vmb_local("2026-12-20", 12, 0));
    CHECK(test, vmb_shows(&get) && vmb_has("Events: ab (event "));
    memset(vmb_venue()->calendar.events[0].name, 0, MONEY_VENUE_TEXT);
    CHECK(test, vmb_shows(&get) && vmb_has("Events: (no name) (event "));
}

static void t_an_argument_text_keeps_every_byte_value(ctest_t *test) {
    money_answered_money answered = vmb_answered(MONEY_TOOL_SET_NIGHT_FORECAST, MONEY_OUTCOME_BAD_ARGUMENTS);
    unsigned char tail[3] = {'x', 0, 'y'};
    unsigned char expected[4] = {'x', 0, 'y', '\n'};
    CHECK(test, vmb_reset() && vmb_publish() == EVTEST_OK);
    vmb_hold(true);
    for (unsigned byte = 0; byte <= UINT8_MAX; byte++) {
        core_str_t shown;
        bool is_error = false;
        tail[1] = expected[1] = (unsigned char)byte;
        CHECK(test, vmb_deliver_bytes(&answered, tail, sizeof tail) == EVTEST_OK);
        CHECK(test, vmb_rendered(&shown, &is_error) && is_error);
        CHECK(test, shown.len == sizeof expected && memcmp(shown.ptr, expected, sizeof expected) == 0);
    }
    vmb_hold(false);
}

CTEST_SUITE("view_money_user",
            {"user_texts_are_written_as_moneytool_wrote_them", t_user_texts_are_written_as_moneytool_wrote_them},
            {"a_name_is_cut_at_its_first_terminator_and_an_empty_one_is_named",
             t_a_name_is_cut_at_its_first_terminator_and_an_empty_one_is_named},
            {"an_argument_text_keeps_every_byte_value", t_an_argument_text_keeps_every_byte_value})
