#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/ask_shifts/tests/ask_shifts_bench.h"

static char arguments[512];

static const char *on_event(bench_name event, const char *rest) {
    (void)snprintf(arguments, sizeof arguments, "{\"event_id\":\"%s\",%s", bench_uuid_of(event), rest);
    return arguments;
}

static staff_shift_key removal(bench_name event, uint8_t position, uint8_t slot) {
    return ask_shifts_bench_key(STAFF_TOOL_REMOVE_SHIFT, bench_uuid_of(event), position, slot);
}

static void t_an_event_without_series_is_built_by_hand(ctest_t *test) {
    const char *sun = bench_uuid_of(BENCH_SUN);
    staff_put_shift put = ask_shifts_bench_put(STAFF_TOOL_ADD_SHIFT, sun, BENCH_DOOR, 0);
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, bench_put_is(STAFF_TOOL_ADD_SHIFT, "{\"date\":\"2026-12-06\",\"position\":\"door\"}", &put, NULL));
    put = ask_shifts_bench_put(STAFF_TOOL_ADD_SHIFT, sun, BENCH_BARMAN, 0);
    put.person = BENCH_ALEX;
    put.fix = STAFF_FIX_TIMES;
    put.start_offset = -30;
    put.end_offset = 30;
    CHECK(test, bench_put_is(STAFF_TOOL_ADD_SHIFT,
                             "{\"date\":\"2026-12-06\",\"position\":\"barman\",\"person\":1,\"start_time\":\"17:30\","
                             "\"end_time\":\"22:30\",\"note\":\"keys at the bar\"}",
                             &put, "keys at the bar"));
    put = ask_shifts_bench_put(STAFF_TOOL_ADD_SHIFT, sun, BENCH_DOOR, 0);
    put.fix = STAFF_FIX_PAY;
    put.pay_cents = 3500;
    CHECK(test, bench_put_is(STAFF_TOOL_ADD_SHIFT, "{\"date\":\"2026-12-06\",\"position\":\"door\",\"pay_cents\":3500}",
                             &put, NULL));
}

static void t_an_added_and_a_removed_shift_on_one_event(ctest_t *test) {
    staff_shift_key barman = removal(BENCH_FRI, BENCH_BARMAN, 2);
    staff_shift_key host = removal(BENCH_FRI, BENCH_HOST, 1);
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, bench_key_is(STAFF_TOOL_REMOVE_SHIFT, on_event(BENCH_FRI, "\"position\":\"barman\"}"), &barman));
    CHECK(test, bench_key_is(STAFF_TOOL_REMOVE_SHIFT, on_event(BENCH_FRI, "\"position\":\"host\",\"slot\":1}"), &host));
}

static void t_a_shift_with_a_person_is_not_removed(ctest_t *test) {
    staff_shift_key host = removal(BENCH_FRI, BENCH_HOST, 1);
    staff_shift_row row = {.position = BENCH_HOST, .slot = 1, .person = BENCH_KIM, .pay_cents = SHIFTS_NO_PAY};
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, ask_shifts_bench_row(bench_uuid_of(BENCH_FRI), &row));
    CHECK(test, bench_key_is(STAFF_TOOL_REMOVE_SHIFT, on_event(BENCH_FRI, "\"position\":\"host\",\"slot\":1}"), &host));
    CHECK(test, bench_refused(STAFF_TOOL_REMOVE_SHIFT, on_event(BENCH_FRI, "\"position\":\"host\"}"),
                              "no open host shift on this event; give slot, or use add_shift\n"));
}

static void t_unassign_add_and_remove_repeated(ctest_t *test) {
    staff_shift_key door = removal(BENCH_SUN, BENCH_DOOR, 1);
    staff_shift_row row = {.position = BENCH_DOOR, .slot = 1, .flags = STAFF_ROW_ADDED, .pay_cents = SHIFTS_NO_PAY};
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, bench_refused(STAFF_TOOL_UNASSIGN_SHIFT, on_event(BENCH_SUN, "\"person\":1}"),
                              "Alex Example (#1) has no shift on this event\n"));
    CHECK(test, bench_refused(STAFF_TOOL_REMOVE_SHIFT, on_event(BENCH_SUN, "\"position\":\"door\"}"),
                              "no open door shift on this event; give slot, or use add_shift\n"));
    CHECK(test, bench_key_is(STAFF_TOOL_REMOVE_SHIFT, on_event(BENCH_SUN, "\"position\":\"door\",\"slot\":1}"), &door));
    CHECK(test, ask_shifts_bench_row(bench_uuid_of(BENCH_SUN), &row));
    CHECK(test, bench_key_is(STAFF_TOOL_REMOVE_SHIFT, on_event(BENCH_SUN, "\"position\":\"door\"}"), &door));
}

static bool defaults_sent(const char *call, const char *series, const staff_request_line *lines, uint16_t count) {
    staff_put_defaults put;
    bench_request request = {STAFF_SHIFTS_PUT_DEFAULTS, &put, sizeof put, lines,
                             (uint32_t)count * STAFF_REQUEST_LINE_BYTES};
    memset(&put, 0, sizeof put);
    put.line_count = count;
    return bench_uuid(series, put.series) && ask_shifts_bench_requested(STAFF_TOOL_SET_DEFAULT_SHIFTS, call, &request);
}

static void t_a_set_is_sent_with_its_lines_in_order(ctest_t *test) {
    static const staff_request_line quiet[] = {{BENCH_DOOR, 2, -60, 30}, {BENCH_BARMAN, 1, 0, 0}};
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, defaults_sent("{\"series_id\":\"1c2d3e4f-5a6b-4c7d-8e9f-0a1b2c3d4e5f\",\"shifts\":[{\"position\":\"DOOR\","
                              "\"count\":2,\"start_offset_min\":-60,\"end_offset_min\":30},{\"position\":\"barman\"}]}",
                              bench_uuid_of(BENCH_QUIET), quiet, 2));
    CHECK(test, defaults_sent("{\"date\":\"2026-12-11\",\"shifts\":[{\"position\":\"door\",\"count\":2,"
                              "\"start_offset_min\":-60,\"end_offset_min\":30},{\"position\":\"barman\",\"count\":1}]}",
                              bench_uuid_of(BENCH_VELVET), quiet, 2));
}

static void t_an_empty_list_clears_and_clearing_again_is_unchanged(ctest_t *test) {
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, defaults_sent("{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"shifts\":[]}",
                              bench_uuid_of(BENCH_VELVET), NULL, 0));
    CHECK(test, defaults_sent("{\"series_id\":\"00000000-0000-4000-8000-0000000000aa\",\"shifts\":[]}",
                              "00000000-0000-4000-8000-0000000000aa", NULL, 0));
}

static void t_ten_lines_take_two_stages_and_one_commit(ctest_t *test) {
    static staff_request_line lines[10];
    static char call[700];
    size_t used = (size_t)snprintf(call, sizeof call, "{\"series_id\":\"%s\",\"shifts\":[", bench_uuid_of(BENCH_QUIET));
    for (int index = 0; index < 10; index++) {
        lines[index] = (staff_request_line){(uint8_t)(index % 5 + 1), 1, (int16_t)(-index), (int16_t)index};
        used += (size_t)snprintf(call + used, sizeof call - used,
                                 "%s{\"position\":\"%s\",\"start_offset_min\":%d,\"end_offset_min\":%d}",
                                 index == 0 ? "" : ",",
                                 (const char *[]){"barman", "host", "security", "door", "dj"}[index % 5], -index, index);
    }
    (void)snprintf(call + used, sizeof call - used, "]}");
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, defaults_sent(call, bench_uuid_of(BENCH_QUIET), lines, 10));
}

static bool position_sent(const char *call, uint8_t number, const char *name, int32_t pay_cents) {
    staff_put_position put;
    memset(&put, 0, sizeof put);
    put.call = ask_shifts_bench_call(STAFF_TOOL_SET_POSITION, (uint32_t)strlen(call));
    put.position = number;
    put.pay_cents = pay_cents;
    memcpy(put.name, name, strlen(name));
    return ask_shifts_bench_requested(STAFF_TOOL_SET_POSITION, call,
                           &(bench_request){STAFF_SHIFTS_PUT_POSITION, &put, sizeof put, NULL, 0});
}

static void t_a_new_name_adds_a_position(ctest_t *test) {
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, position_sent("{\"name\":\"wardrobe\",\"pay_cents\":5000}", 0, "wardrobe", 5000));
    CHECK(test, position_sent("{\"name\":\"cloak\"}", 0, "cloak", SHIFTS_NO_PAY));
    CHECK(test, position_sent("{\"name\":\"123456789012345678901234\"}", 0, "123456789012345678901234", SHIFTS_NO_PAY));
}

static void t_a_known_name_changes_its_pay_or_stays(ctest_t *test) {
    staff_answered_shifts unchanged = {.outcome = STAFF_OUTCOME_UNCHANGED, .position = BENCH_BARMAN};
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, position_sent("{\"name\":\"BARMAN\",\"pay_cents\":7500}", BENCH_BARMAN, "barman", 7500));
    CHECK(test, ask_shifts_bench_answered(STAFF_TOOL_SET_POSITION, "{\"name\":\"barman\"}", &unchanged, ""));
    CHECK(test, position_sent("{\"name\":\"barman\",\"pay_cents\":7000}", BENCH_BARMAN, "barman", 7000));
}

static void t_an_id_renames_or_changes_pay(ctest_t *test) {
    CHECK(test, ask_shifts_bench_scene());
    CHECK(test, position_sent("{\"id\":4,\"name\":\"doorman\"}", BENCH_DOOR, "doorman", 6000));
    CHECK(test, position_sent("{\"id\":2,\"pay_cents\":null}", BENCH_HOST, "host", SHIFTS_NO_PAY));
    CHECK(test, position_sent("{\"id\":2,\"name\":\"Barman\"}", BENCH_HOST, "Barman", 6500));
    CHECK(test, position_sent("{\"id\":3,\"name\":\"guard\",\"pay_cents\":100}", BENCH_SECURITY, "guard", 100));
}

CTEST_SUITE("ask_shifts_change",
            {"an_event_without_series_is_built_by_hand", t_an_event_without_series_is_built_by_hand},
            {"an_added_and_a_removed_shift_on_one_event", t_an_added_and_a_removed_shift_on_one_event},
            {"a_shift_with_a_person_is_not_removed", t_a_shift_with_a_person_is_not_removed},
            {"unassign_add_and_remove_repeated", t_unassign_add_and_remove_repeated},
            {"a_set_is_sent_with_its_lines_in_order", t_a_set_is_sent_with_its_lines_in_order},
            {"an_empty_list_clears_and_clearing_again_is_unchanged",
             t_an_empty_list_clears_and_clearing_again_is_unchanged},
            {"ten_lines_take_two_stages_and_one_commit", t_ten_lines_take_two_stages_and_one_commit},
            {"a_new_name_adds_a_position", t_a_new_name_adds_a_position},
            {"a_known_name_changes_its_pay_or_stays", t_a_known_name_changes_its_pay_or_stays},
            {"an_id_renames_or_changes_pay", t_an_id_renames_or_changes_pay})
