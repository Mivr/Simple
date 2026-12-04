#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/ask_labour/tests/ask_labour_bench.h"

enum { SHIFT_MINUTES = 480, TEXT_BYTES = 256 };

static const char k_new[] = "{\"person\":2,\"kind\":\"part_time\",\"daily_hours\":4,\"start_date\":\"2026-10-01\"}";
static const char k_overlap[] = "Refused: Bar A (2) already has contract 1 on 2026-10-01; end it first. Nothing changed.";

static staff_contract widest(uint32_t person) {
    staff_contract contract = bench_contract_of(person, STAFF_KIND_PART_TIME, "2026-10-01", BENCH_PART_DAILY);
    contract.contract = 0;
    contract.start_day = STAFF_DAY_MIN;
    contract.end_day = STAFF_DAY_MAX;
    return contract;
}

static void t_a_contract_spanning_every_day_overlaps_and_merges(ctest_t *test) {
    staff_contract contract = widest(BENCH_BAR_A);
    CHECK(test, bench_world("2026-12-01", 10));
    CHECK(test, bench_contract(&contract));
    CHECK(test, bench_refused(STAFF_TOOL_SET_CONTRACT, k_new, k_overlap));
    CHECK(test, bench_refused(STAFF_TOOL_SET_CONTRACT,
                              "{\"person\":2,\"kind\":\"owner\",\"start_date\":\"2099-12-31\"}",
                              "Refused: Bar A (2) already has contract 1 on 2099-12-31; end it first. Nothing changed."));
    contract.contract = 1;
    contract.end_day = 0;
    CHECK(test, bench_put_is("{\"contract\":1,\"end_date\":\"\"}", &contract));
}

static void t_names_without_an_end_and_a_huge_count_stay_bounded(ctest_t *test) {
    staff_contract contract = widest(BENCH_BAR_A);
    venue_people_people *people = bench_people_image();
    staff_answered_report wanted = {.from_day = bench_day("2026-12-01"), .to_day = bench_day("2026-12-31"),
                                    .person = PEOPLE_CAP};
    char text[TEXT_BYTES];
    CHECK(test, bench_world("2026-12-01", 10) && bench_contract(&contract));
    memset(people->person[1].name, 'x', sizeof people->person[1].name);
    people->n_people = UINT32_MAX;
    CHECK(test, evtest_kit_preset(bench_kit(), "venue.people", people, sizeof *people) == EVTEST_OK);
    (void)snprintf(text, sizeof text, "Refused: %.*s (2) already has contract 1 on 2026-10-01; end it first. Nothing changed.",
                   (int)sizeof people->person[1].name, people->person[1].name);
    CHECK(test, bench_refused(STAFF_TOOL_SET_CONTRACT, k_new, text));
    CHECK(test, bench_report(STAFF_TOOL_GET_LABOUR_REPORT, "{\"person\":128}", &wanted));
    CHECK(test, bench_refused(STAFF_TOOL_GET_LABOUR_REPORT, "{\"person\":129}",
                              "person: give a person id or email from people."));
    CHECK(test, bench_refused(STAFF_TOOL_GET_LABOUR_REPORT, "{\"person\":4294967295}",
                              "person: give a person id or email from people."));
}

static bool ends_of_time(void) {
    staff_contract contract = bench_employed(BENCH_BAR_A, "2026-10-01", "2026-11");
    bench_shift_spec specs[3] = {{1, "2026-11-06", 22, SHIFT_MINUTES, BENCH_BAR, BENCH_BAR_A},
                                 {2, "2026-11-13", 22, SHIFT_MINUTES, BENCH_BAR, BENCH_BAR_A},
                                 {3, "2026-11-20", 22, SHIFT_MINUTES, BENCH_BAR, BENCH_BAR_A}};
    venue_calendar_calendar *calendar = bench_calendar_image();
    if (!bench_world("2026-10-28", 18) || !bench_contract(&contract) || !bench_shifts(specs, 3)) return false;
    for (unsigned index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        venue_calendar_entry *entry = &calendar->events[index];
        if (entry->used == 0 || entry->core.event_id[1] == 1u) continue;
        entry->core.start_utc = entry->core.event_id[1] == 2u ? INT64_MAX : INT64_MIN;
        entry->core.end_utc = entry->core.event_id[1] == 2u ? INT64_MIN : INT64_MAX;
    }
    return evtest_kit_preset(bench_kit(), "venue.calendar", calendar, sizeof *calendar) == EVTEST_OK;
}

static void t_events_at_the_ends_of_time_fall_outside_every_month(ctest_t *test) {
    staff_schedule_row row = bench_row(1, "2026-11-06", 22, SHIFT_MINUTES);
    staff_approve request = {.month_day = bench_month("2026-11"), .shifts = 1, .minutes = 450, .row_count = 1};
    CHECK(test, ends_of_time());
    row.person = BENCH_BAR_A;
    request.hash = bench_hash(&row, 1);
    CHECK(test, bench_approve_is("{\"month\":\"2026-11\"}", &request, &row));
    CHECK(test, bench_refused(STAFF_TOOL_APPROVE_SCHEDULE, "{\"month\":\"2099-12\"}",
                              "Refused: 2099-12 has no planned shift of a declared person; nothing approved."));
    CHECK(test, bench_refused(STAFF_TOOL_APPROVE_SCHEDULE, "{\"month\":\"2000-01\"}",
                              "Refused: 2000-01 has no planned shift of a declared person; nothing approved."));
}

static void t_the_largest_person_number_is_approved_as_stored(ctest_t *test) {
    staff_contract contract = bench_contract_of(UINT32_MAX, STAFF_KIND_OWNER, "2026-10-01", 0);
    bench_shift_spec spec = {1, "2099-12-31", 22, SHIFT_MINUTES, BENCH_BAR, UINT32_MAX};
    staff_schedule_row row = bench_row(1, "2099-12-31", 22, SHIFT_MINUTES);
    staff_approve request = {.month_day = bench_month("2099-12"), .shifts = 1, .minutes = SHIFT_MINUTES,
                             .row_count = 1};
    CHECK(test, bench_world("2026-10-28", 18));
    CHECK(test, bench_contract(&contract) && bench_shift(&spec));
    row.person = UINT32_MAX;
    request.hash = bench_hash(&row, 1);
    CHECK(test, bench_approve_is("{\"month\":\"2099-12\"}", &request, &row));
}

CTEST_SUITE("ask_labour_stored",
            {"a_contract_spanning_every_day_overlaps_and_merges", t_a_contract_spanning_every_day_overlaps_and_merges},
            {"names_without_an_end_and_a_huge_count_stay_bounded",
             t_names_without_an_end_and_a_huge_count_stay_bounded},
            {"events_at_the_ends_of_time_fall_outside_every_month",
             t_events_at_the_ends_of_time_fall_outside_every_month},
            {"the_largest_person_number_is_approved_as_stored", t_the_largest_person_number_is_approved_as_stored})
