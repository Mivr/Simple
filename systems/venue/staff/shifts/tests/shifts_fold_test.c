#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/shifts/src/shifts_glue.h"
#include "systems/venue/staff/shifts/tests/shifts_bench.h"

static shifts_roster once;
static shifts_roster twice;
static shifts_roster base;
static shifts_roster saved;

static bool fold_defaults(unsigned series, const shifts_line *lines, unsigned count, int64_t since) {
    return bench_defaults(series, lines, count, since);
}

static void t_position_set_overwrites_its_slot_and_counts_bad_ids(ctest_t *test) {
    staff_position fact = {.position = 3, .pay_cents = 6000};
    staff_position zero = {.position = 0}, big = {.position = 33};
    memcpy(fact.name, "door", 4);
    CHECK(test, shifts_bench_open());
    CHECK(test, shifts_bench_fold(STAFF_SHIFTS_POSITION_SET, &fact, sizeof fact));
    CHECK_EQ_U64(test, bench_roster()->position[2].number, 3);
    CHECK_EQ_MEM(test, bench_roster()->position[2].name, 4, "door", 4);
    fact.pay_cents = 6100;
    CHECK(test, shifts_bench_fold(STAFF_SHIFTS_POSITION_SET, &fact, sizeof fact));
    CHECK_EQ_I64(test, bench_roster()->position[2].pay_cents, 6100);
    CHECK(test, shifts_bench_fold(STAFF_SHIFTS_POSITION_SET, &zero, sizeof zero));
    CHECK(test, shifts_bench_fold(STAFF_SHIFTS_POSITION_SET, &big, sizeof big));
    CHECK_EQ_U64(test, bench_roster()->n_unapplied, 2);
    CHECK_EQ_U64(test, bench_roster()->position[0].number, 0);
}

static void t_defaults_set_claims_keeps_since_and_frees_on_zero(ctest_t *test) {
    shifts_line lines[2] = {{1, 2, -60, 60}, {2, 3, 0, 0}};
    uint8_t series[STAFF_ID_BYTES];
    CHECK(test, shifts_bench_open());
    shifts_bench_series_id(series, 5);
    CHECK(test, fold_defaults(5, lines, 2, 1000));
    CHECK_EQ_U64(test, bench_roster()->n_series, 1);
    CHECK_EQ_I64(test, bench_roster()->series[0].since_utc, 1000);
    CHECK_EQ_U64(test, bench_roster()->series[0].n_lines, 2);
    CHECK_EQ_U64(test, bench_roster()->series[0].n_heads, 5);
    CHECK(test, fold_defaults(5, lines, 1, 2000));
    CHECK_EQ_I64(test, bench_roster()->series[0].since_utc, 1000);
    CHECK_EQ_U64(test, bench_roster()->series[0].n_heads, 2);
    CHECK_EQ_U64(test, bench_roster()->series[0].line[1].count, 0);
    CHECK(test, fold_defaults(5, lines, 0, 2500));
    CHECK_EQ_U64(test, bench_roster()->n_series, 0);
    CHECK(test, shifts_defaults_of(bench_roster(), series) == NULL);
    CHECK(test, fold_defaults(5, lines, 2, 3000));
    CHECK_EQ_I64(test, bench_roster()->series[0].since_utc, 3000);
}

static void t_row_set_claims_an_entry_replaces_by_key_and_appends(ctest_t *test) {
    const shifts_entry *entry;
    CHECK(test, shifts_bench_open());
    CHECK(test, bench_row(1, (shifts_place){1, 1}, 0, 12));
    entry = shifts_bench_entry(1);
    CHECK(test, entry != NULL);
    CHECK(test, entry->state == SHIFTS_ENTRY_OPEN);
    CHECK_EQ_U64(test, bench_roster()->n_events, 1);
    CHECK(test, bench_row(1, (shifts_place){2, 1}, STAFF_ROW_ADDED, 0));
    CHECK(test, bench_row(1, (shifts_place){1, 1}, 0, 30));
    CHECK_EQ_U64(test, entry->n_rows, 2);
    CHECK_EQ_U64(test, entry->row[0].person, 30);
    CHECK_EQ_U64(test, entry->row[1].flags, STAFF_ROW_ADDED);
    CHECK(test, bench_row(1, (shifts_place){0, 1}, 0, 0));
    CHECK(test, bench_row(1, (shifts_place){1, 0}, 0, 0));
    CHECK_EQ_U64(test, bench_roster()->n_unapplied, 2);
}

static void t_row_set_of_a_17th_key_is_unapplied(ctest_t *test) {
    CHECK(test, shifts_bench_open());
    for (uint8_t slot = 1; slot <= SHIFTS_PER_EVENT; slot++) CHECK(test, bench_row(1, (shifts_place){1, slot}, STAFF_ROW_ADDED, 0));
    CHECK_EQ_U64(test, shifts_bench_entry(1)->n_rows, SHIFTS_PER_EVENT);
    CHECK_EQ_U64(test, bench_roster()->n_unapplied, 0);
    CHECK(test, bench_row(1, (shifts_place){1, 17}, STAFF_ROW_ADDED, 0));
    CHECK_EQ_U64(test, bench_roster()->n_unapplied, 1);
}

static void t_a_removed_row_drops_the_note_of_its_key(ctest_t *test) {
    CHECK(test, shifts_bench_open());
    CHECK(test, bench_row(1, (shifts_place){1, 1}, 0, 0));
    CHECK(test, bench_note(1, 1, 1, "bring the keys"));
    CHECK_EQ_U64(test, bench_roster()->n_notes, 1);
    CHECK(test, bench_row(1, (shifts_place){1, 1}, STAFF_ROW_REMOVED, 0));
    CHECK_EQ_U64(test, bench_roster()->n_notes, 0);
    CHECK_EQ_U64(test, shifts_note_of(bench_roster(), shifts_bench_entry(1)->identity, 1, 1).len, 0);
}

static void t_row_dropped_keeps_order_and_frees_the_open_entry_with_its_notes(ctest_t *test) {
    const shifts_entry *entry;
    CHECK_EQ_U64(test, shifts_bench_open(), 1);
    CHECK_EQ_U64(test, bench_row(1, (shifts_place){1, 1}, STAFF_ROW_ADDED, 0), 1);
    CHECK_EQ_U64(test, bench_row(1, (shifts_place){1, 2}, STAFF_ROW_ADDED, 0), 1);
    CHECK_EQ_U64(test, bench_row(1, (shifts_place){2, 1}, STAFF_ROW_ADDED, 0), 1);
    CHECK_EQ_U64(test, bench_note(1, 2, 1, "late start"), 1);
    CHECK_EQ_U64(test, bench_note(1, 1, 2, "early start"), 1);
    entry = shifts_bench_entry(1);
    CHECK_EQ_U64(test, bench_drop_row(1, 1, 2), 1);
    CHECK_EQ_U64(test, entry->n_rows, 2);
    CHECK_EQ_U64(test, entry->row[1].position, 2);
    CHECK_EQ_U64(test, entry->row[2].position, 0);
    CHECK_EQ_U64(test, bench_roster()->n_notes, 1);
    CHECK_EQ_U64(test, bench_drop_row(1, 1, 2), 1);
    CHECK_EQ_U64(test, bench_drop_row(9, 1, 1), 1);
    CHECK_EQ_U64(test, bench_roster()->n_unapplied, 0);
    CHECK_EQ_U64(test, bench_drop_row(1, 1, 1), 1);
    CHECK_EQ_U64(test, bench_drop_row(1, 2, 1), 1);
    CHECK_EQ_U64(test, shifts_bench_entry(1) == NULL, 1);
    CHECK_EQ_U64(test, bench_roster()->n_events, 0);
    CHECK_EQ_U64(test, bench_roster()->n_notes, 0);
}

static void t_note_set_claims_overwrites_and_clears(ctest_t *test) {
    core_str_t got;
    CHECK(test, shifts_bench_open());
    CHECK(test, bench_note(1, 1, 1, "first"));
    CHECK(test, bench_note(1, 1, 1, "second"));
    got = shifts_note_of(bench_roster(), bench_roster()->note[0].event, 1, 1);
    CHECK_EQ_U64(test, bench_roster()->n_notes, 1);
    CHECK_EQ_MEM(test, got.ptr, got.len, "second", 6);
    CHECK(test, bench_note(1, 1, 1, ""));
    CHECK_EQ_U64(test, bench_roster()->n_notes, 0);
    CHECK(test, bench_note(1, 1, 1, ""));
    CHECK(test, bench_note(1, 0, 1, "x"));
    CHECK_EQ_U64(test, bench_roster()->n_unapplied, 1);
}

static void t_rejected_counts_and_other_input_changes_nothing(ctest_t *test) {
    staff_shift_refusal refusal = {.command = 1, .reason = 1};
    staff_position fact = {.position = 1, .pay_cents = 1};
    CHECK(test, shifts_bench_open());
    CHECK(test, shifts_bench_fold(STAFF_SHIFTS_REJECTED, &refusal, sizeof refusal));
    CHECK(test, shifts_bench_fold(STAFF_SHIFTS_REJECTED, &refusal, sizeof refusal));
    CHECK_EQ_U64(test, bench_roster()->n_rejected, 2);
    memcpy(&saved, bench_roster(), sizeof saved);
    shifts_bench_fold_into(bench_roster_to_change(), STAFF_SHIFTS_PUT_POSITION, &fact, sizeof fact);
    shifts_bench_fold_into(bench_roster_to_change(), STAFF_CLOCK_TICK, &fact, sizeof fact);
    CHECK_EQ_MEM(test, bench_roster(), sizeof saved, &saved, sizeof saved);
}

static void base_state(void) {
    shifts_line lines[2] = {{BENCH_HOST, 1, -30, 0}, {BENCH_BARMAN, 2, -60, 60}};
    (void)shifts_bench_open();
    (void)bench_positions();
    (void)fold_defaults(5, lines, 2, 0);
    (void)bench_row(1, (shifts_place){BENCH_BARMAN, 1}, 0, 12);
    (void)bench_row(2, (shifts_place){BENCH_HOST, 4}, STAFF_ROW_ADDED, 0);
    (void)bench_note(1, BENCH_BARMAN, 1, "keys");
    memcpy(&base, bench_roster(), sizeof base);
}

static bool twice_equals_once(uint16_t kind, const void *payload, uint32_t bytes) {
    memcpy(&once, &base, sizeof once);
    memcpy(&twice, &base, sizeof twice);
    shifts_bench_fold_into(&once, kind, payload, bytes);
    shifts_bench_fold_into(&twice, kind, payload, bytes);
    shifts_bench_fold_into(&twice, kind, payload, bytes);
    return memcmp(&once, &twice, sizeof once) == 0 && memcmp(&once, &base, sizeof once) != 0;
}

static void t_each_state_fact_twice_gives_the_bytes_of_once(ctest_t *test) {
    staff_position position = {.position = BENCH_HOST, .pay_cents = 6600};
    staff_shift_row removed = bench_row_fact(1, (shifts_place){BENCH_BARMAN, 2}, STAFF_ROW_REMOVED, 0);
    staff_row_drop drop = {.position = BENCH_HOST, .slot = 4};
    staff_frozen frozen = {.start_utc = 50000, .end_utc = 60000};
    unsigned char note[sizeof(staff_note) + 10] = {0};
    staff_note head = {.position = BENCH_BARMAN, .slot = 1, .note_bytes = 10};
    memcpy(position.name, "hostess", 7);
    shifts_bench_id(drop.event, 2);
    shifts_bench_id(frozen.event, 1);
    shifts_bench_series_id(frozen.series, 5);
    shifts_bench_id(head.event, 1);
    memcpy(note, &head, sizeof head);
    memcpy(note + sizeof head, "spare keys", 10);
    base_state();
    CHECK(test, twice_equals_once(STAFF_SHIFTS_POSITION_SET, &position, sizeof position));
    CHECK(test, twice_equals_once(STAFF_SHIFTS_ROW_SET, &removed, sizeof removed));
    CHECK(test, twice_equals_once(STAFF_SHIFTS_ROW_DROPPED, &drop, sizeof drop));
    CHECK(test, twice_equals_once(STAFF_SHIFTS_NOTE_SET, note, sizeof note));
    CHECK(test, twice_equals_once(STAFF_SHIFTS_EVENT_FROZEN, &frozen, sizeof frozen));
}

static void t_defaults_set_twice_gives_the_bytes_of_once(ctest_t *test) {
    unsigned char fact[sizeof(staff_defaults) + sizeof(shifts_line)] = {0};
    staff_defaults head = {.line_count = 1};
    shifts_line line = {BENCH_HOST, 3, 0, 0};
    uint8_t series[STAFF_ID_BYTES];
    shifts_bench_series_id(head.series, 6);
    shifts_bench_series_id(series, 6);
    memcpy(fact, &head, sizeof head);
    memcpy(fact + sizeof head, &line, sizeof line);
    base_state();
    CHECK(test, twice_equals_once(STAFF_SHIFTS_DEFAULTS_SET, fact, sizeof fact));
    CHECK_EQ_U64(test, twice.n_series, 2);
    CHECK(test, shifts_defaults_of(&twice, series) != NULL);
}

CTEST_SUITE("shifts_fold",
    {"each_state_fact_twice_gives_the_bytes_of_once", t_each_state_fact_twice_gives_the_bytes_of_once},
    {"defaults_set_twice_gives_the_bytes_of_once", t_defaults_set_twice_gives_the_bytes_of_once},
    {"position_set_overwrites_its_slot_and_counts_bad_ids", t_position_set_overwrites_its_slot_and_counts_bad_ids},
    {"defaults_set_claims_keeps_since_and_frees_on_zero", t_defaults_set_claims_keeps_since_and_frees_on_zero},
    {"row_set_claims_an_entry_replaces_by_key_and_appends", t_row_set_claims_an_entry_replaces_by_key_and_appends},
    {"row_set_of_a_17th_key_is_unapplied", t_row_set_of_a_17th_key_is_unapplied},
    {"a_removed_row_drops_the_note_of_its_key", t_a_removed_row_drops_the_note_of_its_key},
    {"row_dropped_keeps_order_and_frees_the_open_entry_with_its_notes",
     t_row_dropped_keeps_order_and_frees_the_open_entry_with_its_notes},
    {"note_set_claims_overwrites_and_clears", t_note_set_claims_overwrites_and_clears},
    {"rejected_counts_and_other_input_changes_nothing", t_rejected_counts_and_other_input_changes_nothing})
