#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/reservations_view/tests/reservations_view_bench.h"

static const char ana_head[] =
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
    "updated: 2026-11-20 20:04\n"
    "cancelled: -\nwaiting for the website: -\nchanged on the website: -\nhistory: none\n";

static bool seeded(void) {
    view_bench_row ana = view_bench_ana();
    return reserve_view_bench_standard() && view_bench_put(&ana);
}

static bool seen(unsigned resv, bool *is_error) {
    reservations_answered answered = reserve_view_bench_answered(RESERVATIONS_TOOL_GET, RESERVATIONS_OUTCOME_READ, resv);
    core_str_t text;
    return view_bench_deliver(&answered, "", false) == EVTEST_OK && reserve_view_bench_rendered(&text, is_error);
}

static bool get(unsigned resv) {
    bool is_error = false;
    return seen(resv, &is_error);
}

static uint32_t update(uint32_t person, int64_t at_utc, uint8_t fields, uint8_t party) {
    view_bench_change change = view_bench_change_of(1, RESERVATIONS_KIND_UPDATE, fields, person);
    change.at_utc = at_utc;
    change.party = party;
    return view_bench_request(&change);
}

static void t_a_mirrored_reservation_shows_in_full_and_in_sync(ctest_t *test) {
    bool is_error = true;
    CHECK(test, seeded());
    CHECK(test, seen(1, &is_error));
    CHECK(test, !is_error);
    CHECK_EQ_STR(test, view_bench_text(), ana_head);
}

static const char *const history_parts[] = {
    "party: 5\narrival: 22:00 local\n", "notes: -\n",
    "cancelled: -\nwaiting for the website: party, arrival\nchanged on the website: -\nhistory: 3 changes\n"
    "change 1 | 2026-11-29 12:00 | Teo Lazarov | update table | failed: website: table taken\n"
    "change 2 | 2026-11-29 12:01 | Mira Dobreva | update notes | applied\n"
    "change 3 | 2026-11-29 13:00 | \xD0\x94\xD0\xB0\xD1\x80\xD0\xB0 \xD0\x9F\xD0\xB5\xD1\x82\xD0\xBA\xD0\xBE\xD0\xB2\xD0\xB0"
    " | update party, arrival | waiting\n",
    NULL};

static void t_history_names_who_asked_when_and_each_outcome(ctest_t *test) {
    view_bench_change notes = view_bench_change_of(1, RESERVATIONS_KIND_UPDATE, RESERVATIONS_CHANGE_NOTES, VB_MIRA);
    view_bench_change both = view_bench_change_of(1, RESERVATIONS_KIND_UPDATE,
                                                  RESERVATIONS_CHANGE_PARTY | RESERVATIONS_CHANGE_ARRIVAL, VB_DARA);
    CHECK(test, seeded());
    CHECK(test, update(VB_TEO, VB_NOW, RESERVATIONS_CHANGE_TABLE, 0) == 1);
    CHECK(test, view_bench_fail(1, "website: table taken"));
    notes.at_utc = VB_NOW + VB_MINUTE;
    CHECK(test, view_bench_request(&notes) == 2);
    CHECK(test, view_bench_apply(2));
    both.at_utc = VB_NOW + VB_HOUR;
    both.party = 5;
    both.arrival = 1320;
    CHECK(test, view_bench_request(&both) == 3);
    CHECK(test, get(1));
    CHECK(test, view_bench_starts("Reservation 2b7e1516-28ae-4d2a-9f15-88094f3c4a01: change waiting.\n"));
    CHECK(test, view_bench_has_each(history_parts));
}

static void t_a_change_by_someone_unknown_names_the_person_number(ctest_t *test) {
    CHECK(test, seeded());
    CHECK_EQ_U64(test, update(9, VB_NOW, RESERVATIONS_CHANGE_PARTY, 3), 1);
    CHECK(test, get(1));
    CHECK(test, view_bench_has("change 1 | 2026-11-29 12:00 | person 9 | update party | waiting\n"));
}

static void t_an_event_missing_from_the_calendar_is_named_so(ctest_t *test) {
    view_bench_row lost = view_bench_row_of(5, 0x70, "bar-2", 1380);
    lost.party = 2;
    view_bench_row draft = view_bench_row_of(6, VB_DRAFT, "bar-3", 1385);
    draft.party = 3;
    CHECK(test, reserve_view_bench_standard());
    CHECK(test, view_bench_put(&lost));
    CHECK(test, view_bench_draft(VB_DRAFT));
    CHECK(test, view_bench_put(&draft));
    CHECK(test, get(5));
    CHECK(test, view_bench_has("event: 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e70 (not in the calendar)\n"));
    CHECK(test, view_bench_has("name: -\nphone: -\nemail: -\nlanguage: en\nnotes: -\n"));
    CHECK(test, get(6));
    CHECK(test, view_bench_has("event: 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e62 (not in the calendar)\n"));
}

static void t_a_cancelled_reservation_shows_when_and_why(ctest_t *test) {
    view_bench_row gone = view_bench_ana();
    view_bench_row unknown_time = view_bench_ben();
    gone.status = RESERVATIONS_STATUS_CANCELLED;
    gone.cancelled_utc = VB_CREATED + VB_HOUR;
    gone.text[4] = "Guest called to cancel";
    unknown_time.status = RESERVATIONS_STATUS_CANCELLED;
    CHECK(test, reserve_view_bench_standard());
    CHECK(test, view_bench_put(&gone));
    CHECK(test, view_bench_put(&unknown_time));
    CHECK(test, get(1));
    CHECK(test, view_bench_has("status: cancelled\n"));
    CHECK(test, view_bench_has("cancelled: 2026-11-20 21:04 (Guest called to cancel)\n"));
    CHECK(test, get(2));
    CHECK(test, view_bench_has("cancelled: time unknown (-)\n"));
}

static void t_an_edit_seen_on_the_website_shows_when_and_what(ctest_t *test) {
    view_bench_row edited = view_bench_ana();
    CHECK(test, seeded());
    edited.party = 6;
    edited.updated_utc = VB_CREATED + VB_DAY;
    edited.text[3] = "Birthday.";
    CHECK(test, view_bench_put(&edited));
    CHECK(test, view_bench_outside(1, VB_CREATED + VB_DAY, RESERVATIONS_CHANGE_PARTY | RESERVATIONS_CHANGE_NOTES));
    CHECK(test, get(1));
    CHECK(test, view_bench_has("updated: 2026-11-21 20:04\n"));
    CHECK(test, view_bench_has("changed on the website: 2026-11-21 20:04 (party, notes)\n"));
}

static void t_only_the_newest_changes_are_listed_after_a_count_of_older_ones(ctest_t *test) {
    CHECK(test, seeded());
    for (uint32_t index = 0; index < RESERVATIONS_VIEW_HISTORY_CAP + 3; index++) {
        CHECK_EQ_U64(test, update(VB_MIRA, VB_NOW + (int64_t)index * VB_MINUTE, RESERVATIONS_CHANGE_PARTY,
                                  index % 2 ? 2 : 3), index + 1);
        CHECK(test, view_bench_apply(index + 1));
    }
    CHECK(test, get(1));
    CHECK(test, view_bench_has("history: 35 changes\n3 older not shown.\nchange 4 | 2026-11-29 12:03 "));
    CHECK(test, !view_bench_has("change 3 |"));
    CHECK(test, view_bench_has("change 35 | 2026-11-29 12:34 | Mira Dobreva | update party | applied\n"));
}

static void t_control_bytes_in_texts_print_as_spaces(ctest_t *test) {
    view_bench_row odd = view_bench_ana();
    odd.table = "a\tb";
    odd.text[3] = "first line\nsecond\tline";
    CHECK(test, reserve_view_bench_standard());
    CHECK(test, view_bench_put(&odd));
    CHECK(test, get(1));
    CHECK(test, view_bench_has("table: a b\n"));
    CHECK(test, view_bench_has("notes: first line second line\n"));
}

static void t_reading_writes_nothing_to_the_log(ctest_t *test) {
    const uint32_t before = 0;
    bool is_error = true;
    CHECK(test, seeded());
    CHECK(test, seen(1, &is_error));
    CHECK_EQ_U64(test, evtest_output_count(reserve_view_bench_get()), before + 1);
    CHECK_EQ_U64(test, view_bench_book()->last_change, 0);
}

CTEST_SUITE("reservations_view_get",
            {"a_mirrored_reservation_shows_in_full_and_in_sync", t_a_mirrored_reservation_shows_in_full_and_in_sync},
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
