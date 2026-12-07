#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/shifts/tests/shifts_bench.h"

enum { FAR_EVENT = 1000 };

static shifts_scope scope;
static shifts_item item;

static bool scope_of(unsigned event) {
    shifts_reader reader = shifts_bench_reader();
    uint8_t identity[STAFF_ID_BYTES];
    shifts_bench_id(identity, event);
    return shifts_scope_for(&reader, identity, &scope);
}

static shifts_place place(uint8_t position, uint8_t slot) {
    return (shifts_place){position, slot};
}

static void t_a_scope_is_found_for_a_known_event_only(ctest_t *test) {
    CHECK(test, shifts_bench_scene());
    CHECK(test, scope_of(1));
    CHECK_EQ_U64(test, scope.state, SHIFTS_STATE_PLANNED);
    CHECK(test, scope.defaults != NULL);
    CHECK(test, scope.entry == NULL);
    CHECK(test, !scope_of(9));
    CHECK(test, scope.roster == bench_roster());
    CHECK(test, scope.entry == NULL);
    CHECK(test, scope.defaults == NULL);
    CHECK(test, !shifts_scope_for(NULL, NULL, &scope));
}

static void t_find_shift_finds_default_and_row_shifts(ctest_t *test) {
    CHECK(test, shifts_bench_scene());
    CHECK(test, bench_row(1, (shifts_place){BENCH_DOOR, 1}, STAFF_ROW_ADDED, BENCH_KIM));
    CHECK(test, scope_of(1));
    CHECK(test, shifts_find_shift(&scope, place(BENCH_BARMAN, 2), &item));
    CHECK_EQ_U64(test, item.source, SHIFTS_FROM_DEFAULTS);
    CHECK_EQ_I64(test, item.pay_cents, 7000);
    CHECK(test, shifts_find_shift(&scope, place(BENCH_DOOR, 1), &item));
    CHECK_EQ_U64(test, item.person, BENCH_KIM);
    CHECK(test, !shifts_find_shift(&scope, place(BENCH_DOOR, 2), &item));
    CHECK(test, !shifts_find_shift(&scope, place(BENCH_BARMAN, 3), &item));
    CHECK_EQ_U64(test, shifts_count_shifts(&scope), 4);
}

static void t_other_holder_finds_a_second_shift_of_a_person(ctest_t *test) {
    CHECK(test, shifts_bench_scene());
    CHECK(test, bench_row(1, (shifts_place){BENCH_BARMAN, 1}, 0, BENCH_ALEX));
    CHECK(test, scope_of(1));
    CHECK(test, shifts_other_holder(&scope, BENCH_ALEX, place(BENCH_HOST, 1), &item));
    CHECK_EQ_U64(test, item.position, BENCH_BARMAN);
    CHECK(test, !shifts_other_holder(&scope, BENCH_ALEX, place(BENCH_BARMAN, 1), &item));
    CHECK(test, !shifts_other_holder(&scope, BENCH_SAM, place(BENCH_HOST, 1), &item));
}

static void t_top_slot_counts_rows_hidden_from_the_view(ctest_t *test) {
    CHECK(test, shifts_bench_scene());
    CHECK(test, bench_row(2, (shifts_place){BENCH_DOOR, 254}, STAFF_ROW_ADDED, 0));
    CHECK(test, scope_of(2));
    CHECK_EQ_U64(test, shifts_top_slot(&scope, BENCH_DOOR), 254);
    CHECK(test, bench_row(2, (shifts_place){BENCH_DOOR, 255}, STAFF_ROW_REMOVED, 0));
    CHECK(test, scope_of(2));
    CHECK_EQ_U64(test, shifts_top_slot(&scope, BENCH_DOOR), 255);
    CHECK_EQ_U64(test, shifts_top_slot(&scope, BENCH_HOST), 0);
    CHECK(test, scope_of(1));
    CHECK_EQ_U64(test, shifts_top_slot(&scope, BENCH_BARMAN), 2);
}

static void t_takes_work_only_for_planned_and_started_events(ctest_t *test) {
    CHECK_EQ_U64(test, shifts_bench_scene(), 1);
    CHECK_EQ_U64(test, bench_row(2, (shifts_place){BENCH_DOOR, 1}, STAFF_ROW_ADDED, 0), 1);
    CHECK_EQ_U64(test, scope_of(2), 1);
    CHECK_EQ_U64(test, shifts_takes_work(&scope), 1);
    CHECK_EQ_U64(test, bench_frozen(1, 3, shifts_bench_start(1), shifts_bench_start(1) + BENCH_HOUR), 1);
    CHECK_EQ_U64(test, scope_of(1), 1);
    CHECK_EQ_U64(test, scope.state, SHIFTS_STATE_STARTED);
    CHECK_EQ_U64(test, shifts_takes_work(&scope), 1);
    CHECK_EQ_U64(test, bench_drop_event(2), 1);
    CHECK_EQ_U64(test, bench_commit_calendar(), 1);
    CHECK_EQ_U64(test, scope_of(2), 1);
    CHECK_EQ_U64(test, scope.state, SHIFTS_STATE_ORPHAN);
    CHECK_EQ_U64(test, !shifts_takes_work(&scope), 1);
}

static void t_the_704th_entry_fits_and_then_every_new_row_is_refused(ctest_t *test) {
    CHECK(test, shifts_bench_scene());
    for (unsigned index = 0; index < SHIFTS_EVENTS_CAP - 1; index++) {
        CHECK(test, bench_row(FAR_EVENT + index, (shifts_place){BENCH_DOOR, 1}, STAFF_ROW_ADDED, 0));
    }
    CHECK(test, !shifts_store_full(bench_roster()));
    CHECK(test, scope_of(1));
    CHECK_EQ_U64(test, shifts_room_problem(&scope), 0);
    CHECK(test, bench_row(1, (shifts_place){BENCH_BARMAN, 1}, 0, BENCH_ALEX));
    CHECK(test, shifts_store_full(bench_roster()));
    CHECK(test, scope_of(2));
    CHECK_EQ_U64(test, shifts_room_problem(&scope), STAFF_SHIFT_REASON_FULL_EVENTS);
    CHECK(test, scope_of(1));
    CHECK_EQ_U64(test, shifts_room_problem(&scope), 0);
}

static void t_the_16th_shift_fits_and_the_17th_is_refused(ctest_t *test) {
    CHECK(test, shifts_bench_scene());
    for (uint8_t slot = 1; slot <= SHIFTS_PER_EVENT; slot++) {
        CHECK(test, bench_row(2, (shifts_place){BENCH_DOOR, slot}, STAFF_ROW_ADDED, 0));
        CHECK(test, scope_of(2));
        CHECK_EQ_U64(test, shifts_room_problem(&scope), slot < SHIFTS_PER_EVENT ? 0 : STAFF_SHIFT_REASON_FULL_EVENT);
    }
    CHECK_EQ_U64(test, shifts_bench_entry(2)->n_rows, SHIFTS_PER_EVENT);
}

static void t_sixteen_rows_refuse_a_new_row_for_an_open_default(ctest_t *test) {
    shifts_line twelve[1] = {{BENCH_BARMAN, 12, 0, 0}};
    shifts_line host[1] = {{BENCH_HOST, 1, 0, 0}};
    CHECK(test, shifts_bench_scene());
    CHECK(test, bench_defaults(3, twelve, 1, BENCH_NOW));
    for (uint8_t slot = 1; slot <= 12; slot++) CHECK(test, bench_row(1, (shifts_place){BENCH_BARMAN, slot}, STAFF_ROW_REMOVED, 0));
    for (uint8_t slot = 1; slot <= 4; slot++) CHECK(test, bench_row(1, (shifts_place){BENCH_DOOR, slot}, STAFF_ROW_ADDED, 0));
    CHECK(test, bench_defaults(3, host, 1, BENCH_NOW));
    CHECK(test, scope_of(1));
    CHECK_EQ_U64(test, shifts_bench_entry(1)->n_rows, SHIFTS_PER_EVENT);
    CHECK(test, shifts_find_shift(&scope, place(BENCH_HOST, 1), &item));
    CHECK_EQ_U64(test, item.person, 0);
    CHECK_EQ_U64(test, shifts_room_problem(&scope), STAFF_SHIFT_REASON_FULL_EVENT);
}

static void t_row_for_gives_the_stored_row_or_a_fresh_one(ctest_t *test) {
    shifts_row row;
    CHECK(test, shifts_bench_scene());
    CHECK(test, bench_row(1, (shifts_place){BENCH_BARMAN, 1}, 0, BENCH_ALEX));
    CHECK(test, scope_of(1));
    CHECK(test, shifts_find_shift(&scope, place(BENCH_BARMAN, 1), &item));
    row = shifts_row_for(&scope, &item);
    CHECK_EQ_U64(test, row.person, BENCH_ALEX);
    CHECK(test, shifts_find_shift(&scope, place(BENCH_BARMAN, 2), &item));
    row = shifts_row_for(&scope, &item);
    CHECK_EQ_U64(test, row.person, 0);
    CHECK_EQ_U64(test, row.flags, 0);
    CHECK_EQ_I64(test, row.start_offset, -60);
    CHECK_EQ_I64(test, row.end_offset, 60);
    CHECK_EQ_I64(test, row.pay_cents, SHIFTS_NO_PAY);
}

static void t_the_512th_note_fits_and_the_513th_is_refused(ctest_t *test) {
    uint8_t first[STAFF_ID_BYTES];
    uint8_t other[STAFF_ID_BYTES];
    CHECK(test, shifts_bench_scene());
    for (unsigned index = 0; index < SHIFTS_NOTES_CAP - 1; index++) {
        CHECK(test, bench_note(FAR_EVENT + index / 16, BENCH_DOOR, (uint8_t)(1 + index % 16), "invented note"));
    }
    shifts_bench_id(first, 1);
    shifts_bench_id(other, 2);
    CHECK_EQ_U64(test, bench_roster()->n_notes, SHIFTS_NOTES_CAP - 1);
    CHECK(test, shifts_note_has_room(bench_roster(), first, place(BENCH_BARMAN, 1)));
    CHECK(test, bench_note(1, BENCH_BARMAN, 1, "the 512th"));
    CHECK_EQ_U64(test, bench_roster()->n_notes, SHIFTS_NOTES_CAP);
    CHECK(test, !shifts_note_has_room(bench_roster(), other, place(BENCH_BARMAN, 2)));
    CHECK(test, shifts_note_has_room(bench_roster(), first, place(BENCH_BARMAN, 1)));
    CHECK(test, !shifts_note_has_room(NULL, first, place(BENCH_BARMAN, 1)));
}

static void t_note_text_follows_the_text_rules(ctest_t *test) {
    CHECK_EQ_U64(test, shifts_text_ok(core_str_from_cstr("")), 1);
    CHECK_EQ_U64(test, shifts_text_ok(core_str_from_cstr("bring the keys \xc3\xa9")), 1);
    CHECK_EQ_U64(test, !shifts_text_ok(core_str_from_cstr("bar\tman")), 1);
    CHECK_EQ_U64(test, !shifts_text_ok(core_str_from_cstr("bar\x7f")), 1);
    CHECK_EQ_U64(test, !shifts_text_ok(core_str_from_cstr("\xc0\xaf")), 1);
    CHECK_EQ_U64(test, !shifts_text_ok(core_str_from_cstr("\xed\xa0\x80")), 1);
    CHECK_EQ_U64(test, !shifts_text_ok(core_str_from_cstr("\xf4\x90\x80\x80")), 1);
    CHECK_EQ_U64(test, !shifts_text_ok(core_str_from_cstr("\xe2\x82")), 1);
    CHECK_EQ_U64(test, shifts_text_ok(core_str_from_cstr("\xf0\x9f\x98\x80")), 1);
    CHECK_EQ_U64(test, !shifts_text_ok((core_str_t){NULL, 3}), 1);
}

static void t_row_index_finds_a_row_by_its_place(ctest_t *test) {
    CHECK(test, shifts_bench_scene());
    CHECK(test, bench_row(1, (shifts_place){BENCH_DOOR, 2}, STAFF_ROW_ADDED, 0));
    CHECK(test, bench_row(1, (shifts_place){BENCH_BARMAN, 1}, 0, 0));
    CHECK_EQ_U64(test, shifts_row_index(shifts_bench_entry(1), place(BENCH_BARMAN, 1)), 1);
    CHECK_EQ_U64(test, shifts_row_index(shifts_bench_entry(1), place(BENCH_DOOR, 2)), 0);
    CHECK_EQ_U64(test, shifts_row_index(shifts_bench_entry(1), place(BENCH_DOOR, 3)), SHIFTS_NOT_FOUND);
    CHECK_EQ_U64(test, shifts_row_index(NULL, place(BENCH_DOOR, 2)), SHIFTS_NOT_FOUND);
}

CTEST_SUITE("shifts_scope",
    {"a_scope_is_found_for_a_known_event_only", t_a_scope_is_found_for_a_known_event_only},
    {"find_shift_finds_default_and_row_shifts", t_find_shift_finds_default_and_row_shifts},
    {"other_holder_finds_a_second_shift_of_a_person", t_other_holder_finds_a_second_shift_of_a_person},
    {"top_slot_counts_rows_hidden_from_the_view", t_top_slot_counts_rows_hidden_from_the_view},
    {"takes_work_only_for_planned_and_started_events", t_takes_work_only_for_planned_and_started_events},
    {"the_704th_entry_fits_and_then_every_new_row_is_refused",
     t_the_704th_entry_fits_and_then_every_new_row_is_refused},
    {"the_16th_shift_fits_and_the_17th_is_refused", t_the_16th_shift_fits_and_the_17th_is_refused},
    {"sixteen_rows_refuse_a_new_row_for_an_open_default", t_sixteen_rows_refuse_a_new_row_for_an_open_default},
    {"row_for_gives_the_stored_row_or_a_fresh_one", t_row_for_gives_the_stored_row_or_a_fresh_one},
    {"the_512th_note_fits_and_the_513th_is_refused", t_the_512th_note_fits_and_the_513th_is_refused},
    {"note_text_follows_the_text_rules", t_note_text_follows_the_text_rules},
    {"row_index_finds_a_row_by_its_place", t_row_index_finds_a_row_by_its_place})
