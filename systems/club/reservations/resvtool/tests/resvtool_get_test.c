#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/reservations/resvtool/tests/rvtfx.h"

static const char k_ana_head[] =
    "Reservation 2b7e1516-28ae-4d2a-9f15-88094f3c4a01: in sync.\n"
    "event: 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f \"Winter Opening\", starts 2026-12-05 22:00\n"
    "table: booth-1\n"
    "party: 4\n"
    "arrival: 21:30 local\n"
    "status: active\n"
    "name: Ana Example\n"
    "phone: +000 000 0101\n"
    "email: ana@example.com\n"
    "language: en\n"
    "notes: Window seat if possible.\n"
    "created: 2026-11-20 20:04\n"
    "updated: 2026-11-20 20:04\n";

static bool seeded(void) {
    rvtfx_row_t ana = rvtfx_ana();
    return rvtfx_standard() && rvtfx_put(&ana);
}

static void get(unsigned resv) {
    rvtfx_args_begin();
    rvtfx_args_str("reservation_id", rvtfx_resv_text(resv));
    rvtfx_call("get_reservation", rvtfx_args_end());
}

static bool update(uint32_t person, int64_t at, const char *key, const char *json) {
    rvtfx_as(person, at);
    rvtfx_args_begin();
    rvtfx_args_str("reservation_id", rvtfx_resv_text(1));
    rvtfx_args_raw(key, json);
    return rvtfx_call("update_reservation", rvtfx_args_end()) && !rvtfx_is_error();
}

static void t_a_mirrored_reservation_shows_in_full_and_in_sync(ctest_t *test) {
    CHECK(test, seeded());
    get(1);
    rvtfx_expect_begin(k_ana_head);
    rvtfx_expect_add("cancelled: -\nwaiting for the website: -\nchanged on the website: -\nhistory: none\n");
    CHECK_EQ_STR(test, rvtfx_text(), rvtfx_expected());
    CHECK(test, !rvtfx_is_error());
    CHECK_EQ_U64(test, rvtfx_new_facts(), 0);
}

static void t_history_names_who_asked_when_and_each_outcome(ctest_t *test) {
    CHECK(test, seeded());
    CHECK(test, update(RVTFX_TEO, RVTFX_NOW, "table", "\"booth-2\""));
    CHECK(test, rvtfx_fail(1, "website: table taken"));
    CHECK(test, update(RVTFX_MIRA, RVTFX_NOW + RVTFX_MINUTE, "notes", "\"\""));
    CHECK(test, rvtfx_apply(2));
    rvtfx_as(RVTFX_DARA, RVTFX_NOW + RVTFX_HOUR);
    rvtfx_args_begin();
    rvtfx_args_str("reservation_id", rvtfx_resv_text(1));
    rvtfx_args_raw("party_size", "5");
    rvtfx_args_str("arrival", "22:00");
    CHECK(test, rvtfx_call("update_reservation", rvtfx_args_end()));
    get(1);
    CHECK(test, strstr(rvtfx_text(), "Reservation 2b7e1516-28ae-4d2a-9f15-88094f3c4a01: change waiting.\n") == rvtfx_text());
    CHECK(test, strstr(rvtfx_text(), "party: 5\narrival: 22:00 local\n") != NULL);
    CHECK(test, strstr(rvtfx_text(), "notes: -\n") != NULL);
    CHECK(test, strstr(rvtfx_text(),
                       "cancelled: -\nwaiting for the website: party, arrival\nchanged on the website: -\n"
                       "history: 3 changes\n"
                       "change 1 | 2026-11-29 12:00 | Teo Lazarov | update table | failed: website: table taken\n"
                       "change 2 | 2026-11-29 12:01 | Mira Dobreva | update notes | applied\n"
                       "change 3 | 2026-11-29 13:00 | Дара Петкова | update party, arrival | waiting\n") != NULL);
}

static void t_a_change_by_someone_unknown_names_the_person_number(ctest_t *test) {
    CHECK(test, seeded());
    CHECK(test, update(9, RVTFX_NOW, "party_size", "3"));
    get(1);
    CHECK(test, strstr(rvtfx_text(), "change 1 | 2026-11-29 12:00 | person 9 | update party | waiting\n") != NULL);
}

static void t_an_event_missing_from_the_calendar_is_named_so(ctest_t *test) {
    rvtfx_row_t lost = rvtfx_row(5, 0x70, "bar-2", 2, 1380);
    rvtfx_row_t draft = rvtfx_row(6, RVTFX_DRAFT, "bar-3", 3, 1385);
    CHECK(test, rvtfx_standard() && rvtfx_put(&lost) && rvtfx_named_draft(RVTFX_DRAFT, "Only A Name"));
    CHECK(test, rvtfx_put(&draft));
    get(5);
    CHECK(test, strstr(rvtfx_text(), "event: 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e70 (not in the calendar)\n") != NULL);
    CHECK(test, strstr(rvtfx_text(), "name: -\nphone: -\nemail: -\nlanguage: en\nnotes: -\n") != NULL);
    get(6);
    CHECK(test, strstr(rvtfx_text(), "event: 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e62 (not in the calendar)\n") != NULL);
}

static void t_a_cancelled_reservation_shows_when_and_why(ctest_t *test) {
    rvtfx_row_t gone = rvtfx_ana();
    rvtfx_row_t unknown_time = rvtfx_ben();
    gone.status = RESV_CANCELLED;
    gone.cancelled_utc = RVTFX_CREATED + RVTFX_HOUR;
    gone.text[RESV_TEXT_REASON - 1] = "Guest called to cancel";
    unknown_time.status = RESV_CANCELLED;
    CHECK(test, rvtfx_standard() && rvtfx_put(&gone) && rvtfx_put(&unknown_time));
    get(1);
    CHECK(test, strstr(rvtfx_text(), "status: cancelled\n") != NULL);
    CHECK(test, strstr(rvtfx_text(), "cancelled: 2026-11-20 21:04 (Guest called to cancel)\n") != NULL);
    get(2);
    CHECK(test, strstr(rvtfx_text(), "cancelled: time unknown (-)\n") != NULL);
}

static void t_an_edit_seen_on_the_website_shows_when_and_what(ctest_t *test) {
    rvtfx_row_t edited = rvtfx_ana();
    CHECK(test, seeded());
    edited.party = 6;
    edited.updated_utc = RVTFX_CREATED + RVTFX_DAY;
    edited.text[RESV_TEXT_NOTES - 1] = "Birthday.";
    CHECK(test, rvtfx_put(&edited));
    get(1);
    CHECK(test, strstr(rvtfx_text(), "updated: 2026-11-21 20:04\n") != NULL);
    CHECK(test, strstr(rvtfx_text(), "changed on the website: 2026-11-21 20:04 (party, notes)\n") != NULL);
}

static void t_only_the_newest_changes_are_listed_after_a_count_of_older_ones(ctest_t *test) {
    size_t at;
    CHECK(test, seeded());
    for (at = 0; at < RESVTOOL_HISTORY_CAP + 3; at++) {
        CHECK(test, update(RVTFX_MIRA, RVTFX_NOW + (int64_t)at * RVTFX_MINUTE, "party_size", at % 2 ? "2" : "3"));
        CHECK(test, rvtfx_apply((uint32_t)at + 1));
    }
    get(1);
    CHECK(test, strstr(rvtfx_text(), "history: 35 changes\n3 older not shown.\nchange 4 | 2026-11-29 12:03 ") != NULL);
    CHECK(test, strstr(rvtfx_text(), "change 3 |") == NULL);
    CHECK(test, strstr(rvtfx_text(), "change 35 | 2026-11-29 12:34 | Mira Dobreva | update party | applied\n") != NULL);
}

static void t_control_bytes_in_texts_print_as_spaces(ctest_t *test) {
    rvtfx_row_t odd = rvtfx_ana();
    odd.table = "a\tb";
    odd.text[RESV_TEXT_NOTES - 1] = "first line\nsecond\tline";
    CHECK(test, rvtfx_standard() && rvtfx_put(&odd));
    get(1);
    CHECK(test, strstr(rvtfx_text(), "table: a b\n") != NULL);
    CHECK(test, strstr(rvtfx_text(), "notes: first line second line\n") != NULL);
}

static void t_reading_writes_nothing_to_the_log(ctest_t *test) {
    size_t before;
    CHECK(test, seeded());
    before = rvtfx_submits();
    get(1);
    CHECK_EQ_U64(test, rvtfx_submits(), before);
    CHECK_EQ_U64(test, rvtfx_new_facts(), 0);
}

CTEST_SUITE("resvtool_get", {"a_mirrored_reservation_shows_in_full_and_in_sync",
                             t_a_mirrored_reservation_shows_in_full_and_in_sync},
            {"history_names_who_asked_when_and_each_outcome", t_history_names_who_asked_when_and_each_outcome},
            {"a_change_by_someone_unknown_names_the_person_number",
             t_a_change_by_someone_unknown_names_the_person_number},
            {"an_event_missing_from_the_calendar_is_named_so", t_an_event_missing_from_the_calendar_is_named_so},
            {"a_cancelled_reservation_shows_when_and_why", t_a_cancelled_reservation_shows_when_and_why},
            {"an_edit_seen_on_the_website_shows_when_and_what", t_an_edit_seen_on_the_website_shows_when_and_what},
            {"only_the_newest_changes_are_listed_after_a_count_of_older_ones",
             t_only_the_newest_changes_are_listed_after_a_count_of_older_ones},
            {"control_bytes_in_texts_print_as_spaces", t_control_bytes_in_texts_print_as_spaces},
            {"reading_writes_nothing_to_the_log", t_reading_writes_nothing_to_the_log})
