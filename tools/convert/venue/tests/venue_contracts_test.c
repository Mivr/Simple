#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/convert/venue/tests/venue_staff_kit.h"

enum { MONTH = 20000 };

static void start(ctest_t *test) {
    CHECK(test, convert_venue_kit_reset());
    st_use();
}

static void stops(ctest_t *test, uint16_t old_type) {
    convert_report report;
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_MAPPING);
    CHECK_EQ_U64(test, report.old_type, old_type);
}

static old_contracts_contract_t contract_of(void) {
    old_contracts_contract_t old;
    memset(&old, 0, sizeof old);
    old.contract = 3;
    old.kind = STAFF_KIND_FULL_TIME;
    old.person = 4;
    old.start_day = MONTH;
    old.daily_minutes = 480;
    old.break_minutes = 30;
    old.flags = 1;
    old.position = 2;
    return old;
}

static void t_contract_set_keeps_its_first_forty_bytes(ctest_t *test) {
    old_contracts_contract_t old = contract_of();
    int index;
    start(test);
    kit_log(OLD_CONTRACTS_CONTRACT_SET, 0, &old, sizeof old);
    CHECK(test, st_converted());
    index = kit_find(STAFF_CONTRACTS_CONTRACT_SET, 0);
    CHECK(test, index >= 0);
    if (index < 0) return;
    CHECK_EQ_U64(test, convert_venue_kit_records[index].bytes, sizeof(staff_contract));
    CHECK_EQ_MEM(test, convert_venue_kit_records[index].copy, sizeof(staff_contract), &old, sizeof(staff_contract));
}

static void t_contract_set_with_bytes_past_the_new_layout_stops(ctest_t *test) {
    old_contracts_contract_t old = contract_of();
    old.reserved[sizeof old.reserved - 1u] = 1;
    start(test);
    kit_log(OLD_CONTRACTS_CONTRACT_SET, 0, &old, sizeof old);
    stops(test, OLD_CONTRACTS_CONTRACT_SET);
}

static void t_role_set_keeps_its_layout(ctest_t *test) {
    old_contracts_role_t old = {2, STAFF_ROLE_DOOR, {0}};
    int index;
    start(test);
    kit_log(OLD_CONTRACTS_ROLE_SET, 0, &old, sizeof old);
    CHECK(test, st_converted());
    index = kit_find(STAFF_CONTRACTS_ROLE_SET, 0);
    CHECK(test, index >= 0);
    if (index >= 0) CHECK_EQ_MEM(test, convert_venue_kit_records[index].copy, sizeof old, &old, sizeof old);
}

static void t_approved_reorders_and_takes_decided_utc_as_its_time(ctest_t *test) {
    old_contracts_approval_t old = {MONTH, 4, ST_DECIDED, 12, 5400, 0x1122334455667788ull, 1, {0}};
    staff_approval event;
    int index;
    start(test);
    kit_log(OLD_CONTRACTS_APPROVED, 0, &old, sizeof old);
    CHECK(test, st_converted());
    index = kit_find(STAFF_CONTRACTS_APPROVED, 0);
    CHECK(test, index >= 0);
    if (index < 0) return;
    memcpy(&event, convert_venue_kit_records[index].copy, sizeof event);
    CHECK_EQ_U64(test, event.hash, old.hash);
    CHECK_EQ_I64(test, event.month_day, MONTH);
    CHECK_EQ_U64(test, event.person, 4);
    CHECK_EQ_U64(test, event.shifts, 12);
    CHECK_EQ_U64(test, event.minutes, 5400);
    CHECK_EQ_U64(test, event.late, 1);
    CHECK_EQ_I64(test, convert_venue_kit_records[index].head.time_us, (int64_t)ST_DECIDED * 1000000);
}

static void t_rejected_maps_its_four_commands(ctest_t *test) {
    staff_contract_refusal event;
    int index = -1;
    start(test);
    for (uint16_t command = 0; command < 4; command++) {
        old_contracts_rejected_t old = {MONTH, (uint16_t)(OLD_CONTRACTS_PUT + command), STAFF_CONTRACT_REASON_FULL, 0, 4, 0};
        kit_log(OLD_CONTRACTS_REJECTED, 0, &old, sizeof old);
    }
    CHECK(test, st_converted());
    for (uint16_t command = 0; command < 4; command++) {
        index = kit_find(STAFF_CONTRACTS_REJECTED, index + 1);
        CHECK(test, index >= 0);
        if (index < 0) return;
        memcpy(&event, convert_venue_kit_records[index].copy, sizeof event);
        CHECK_EQ_U64(test, event.command, command + 1u);
        CHECK_EQ_U64(test, event.subject, MONTH);
        CHECK_EQ_U64(test, event.reason, STAFF_CONTRACT_REASON_FULL);
        CHECK_EQ_U64(test, event.person, 4);
    }
}

static void t_an_unknown_contract_command_stops(ctest_t *test) {
    old_contracts_rejected_t old = {MONTH, OLD_CONTRACTS_PUT_PLANNED + 1, 1, 0, 4, 0};
    start(test);
    kit_log(OLD_CONTRACTS_REJECTED, 0, &old, sizeof old);
    stops(test, OLD_CONTRACTS_REJECTED);
}

static void t_planned_set_of_two_rows_becomes_a_batch_of_two(ctest_t *test) {
    staff_planned event;
    int index;
    start(test);
    st_planned(0, 2, 4);
    CHECK(test, st_converted());
    index = kit_find(STAFF_CONTRACTS_PLANNED_SET, 0);
    CHECK(test, index >= 0);
    if (index < 0) return;
    memcpy(&event, convert_venue_kit_records[index].copy, sizeof event);
    CHECK_EQ_I64(test, event.month_day, MONTH);
    CHECK_EQ_U64(test, event.index, 4);
    CHECK_EQ_U64(test, event.row_count, 2);
    CHECK_EQ_U64(test, convert_venue_kit_records[index].bytes, sizeof event + 2 * sizeof(staff_schedule_row));
    CHECK_EQ_I64(test, kit_count(STAFF_CONTRACTS_PLANNED_SET), 1);
}

static void t_planned_set_rows_keep_their_values(ctest_t *test) {
    staff_schedule_row row;
    int index;
    start(test);
    st_planned(0, 2, 0);
    CHECK(test, st_converted());
    index = kit_find(STAFF_CONTRACTS_PLANNED_SET, 0);
    CHECK(test, index >= 0);
    if (index < 0) return;
    memcpy(&row, st_tail(index, sizeof(staff_planned)) + sizeof row, sizeof row);
    CHECK_EQ_I64(test, row.start_utc, ST_SINCE + 3600);
    CHECK_EQ_I64(test, row.end_utc, ST_SINCE + 3600 + 1800);
    CHECK_EQ_U64(test, row.person, 2);
    CHECK_EQ_U64(test, row.position, 2);
    CHECK_EQ_U64(test, row.slot, 2);
    CHECK_EQ_U64(test, row.event_first, 6);
}

static void t_planned_set_of_one_row_becomes_a_batch_of_one(ctest_t *test) {
    int index;
    start(test);
    st_planned(0, 1, 0);
    CHECK(test, st_converted());
    index = kit_find(STAFF_CONTRACTS_PLANNED_SET, 0);
    CHECK(test, index >= 0);
    if (index >= 0) CHECK_EQ_U64(test, convert_venue_kit_records[index].bytes, sizeof(staff_planned) + sizeof(staff_schedule_row));
}

static void t_a_row_past_the_count_stops(ctest_t *test) {
    old_contracts_planned_t old;
    start(test);
    memset(&old, 0, sizeof old);
    old.month_day = MONTH;
    old.count = 1;
    old.rows[1].person = 3;
    kit_log(OLD_CONTRACTS_PLANNED_SET, 0, &old, sizeof old);
    stops(test, OLD_CONTRACTS_PLANNED_SET);
}

static void t_more_than_two_rows_stop(ctest_t *test) {
    old_contracts_planned_t old;
    memset(&old, 0, sizeof old);
    old.month_day = MONTH;
    old.count = 3;
    start(test);
    kit_log(OLD_CONTRACTS_PLANNED_SET, 0, &old, sizeof old);
    stops(test, OLD_CONTRACTS_PLANNED_SET);
}

CTEST_SUITE("venue_contracts", {"contract_set_keeps_its_first_forty_bytes", t_contract_set_keeps_its_first_forty_bytes},
            {"contract_set_with_bytes_past_the_new_layout_stops", t_contract_set_with_bytes_past_the_new_layout_stops},
            {"role_set_keeps_its_layout", t_role_set_keeps_its_layout},
            {"approved_reorders_and_takes_decided_utc_as_its_time", t_approved_reorders_and_takes_decided_utc_as_its_time},
            {"rejected_maps_its_four_commands", t_rejected_maps_its_four_commands},
            {"an_unknown_contract_command_stops", t_an_unknown_contract_command_stops},
            {"planned_set_of_two_rows_becomes_a_batch_of_two", t_planned_set_of_two_rows_becomes_a_batch_of_two},
            {"planned_set_rows_keep_their_values", t_planned_set_rows_keep_their_values},
            {"planned_set_of_one_row_becomes_a_batch_of_one", t_planned_set_of_one_row_becomes_a_batch_of_one},
            {"a_row_past_the_count_stops", t_a_row_past_the_count_stops},
            {"more_than_two_rows_stop", t_more_than_two_rows_stop})
