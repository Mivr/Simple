#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_venue/tests/money_venue_bench.h"

static money_venue_roster once;
static money_venue_roster base;

static const money_venue_roster *roster(void) {
    return &money_venue_bench_state()->roster;
}

static bool place_row(unsigned event, uint8_t position, uint8_t slot, uint8_t flags) {
    return money_venue_bench_row(event, (money_venue_bench_place){position, slot}, flags, 0);
}

static void t_position_set_overwrites_its_slot_and_counts_bad_ids(ctest_t *test) {
    staff_position fact = {.position = 3, .pay_cents = 6000};
    staff_position zero = {.position = 0};
    staff_position big = {.position = 33};
    memcpy(fact.name, "door", 4);
    CHECK(test, money_venue_bench_open());
    CHECK_EQ_I64(test, money_venue_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &fact, sizeof fact, true), EVTEST_OK);
    CHECK_EQ_U64(test, roster()->position[2].number, 3);
    CHECK_EQ_MEM(test, roster()->position[2].name, 4, "door", 4);
    fact.pay_cents = 6100;
    CHECK_EQ_I64(test, money_venue_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &fact, sizeof fact, true), EVTEST_OK);
    CHECK_EQ_I64(test, roster()->position[2].pay_cents, 6100);
    CHECK_EQ_I64(test, money_venue_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &zero, sizeof zero, true), EVTEST_OK);
    CHECK_EQ_I64(test, money_venue_bench_fold(MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &big, sizeof big, true), EVTEST_OK);
    CHECK_EQ_U64(test, roster()->n_unapplied, 2);
    CHECK_EQ_U64(test, roster()->position[0].number, 0);
}

static void t_defaults_set_claims_keeps_since_and_frees_on_zero(ctest_t *test) {
    money_venue_line lines[2] = {{1, 2, -60, 60}, {2, 3, 0, 0}};
    uint8_t series[MONEY_VENUE_ID_BYTES];
    CHECK(test, money_venue_bench_open());
    money_venue_bench_series_id(series, 5);
    CHECK(test, money_venue_bench_defaults(5, lines, 2));
    CHECK_EQ_U64(test, roster()->n_series, 1);
    CHECK_EQ_I64(test, roster()->series[0].since_utc, BENCH_NOW);
    CHECK_EQ_U64(test, roster()->series[0].n_lines, 2);
    CHECK_EQ_U64(test, roster()->series[0].n_heads, 5);
    CHECK(test, money_venue_bench_defaults(5, lines, 1));
    CHECK_EQ_I64(test, roster()->series[0].since_utc, BENCH_NOW);
    CHECK_EQ_U64(test, roster()->series[0].n_heads, 2);
    CHECK_EQ_U64(test, roster()->series[0].line[1].count, 0);
    CHECK(test, money_venue_bench_defaults(5, lines, 0));
    CHECK_EQ_U64(test, roster()->n_series, 0);
    CHECK(test, money_venue_defaults_of(money_venue_bench_state(), series) == NULL);
}

static void t_row_set_claims_an_entry_replaces_by_key_and_appends(ctest_t *test) {
    const money_venue_held *entry;
    CHECK(test, money_venue_bench_open());
    CHECK(test, money_venue_bench_row(1, (money_venue_bench_place){1, 1}, 0, 12));
    entry = money_venue_bench_held(1);
    CHECK(test, entry != NULL);
    CHECK(test, entry->state == MONEY_VENUE_ENTRY_OPEN);
    CHECK_EQ_U64(test, roster()->n_events, 1);
    CHECK(test, place_row(1, 2, 1, STAFF_ROW_ADDED));
    CHECK(test, money_venue_bench_row(1, (money_venue_bench_place){1, 1}, 0, 30));
    CHECK_EQ_U64(test, entry->n_rows, 2);
    CHECK_EQ_U64(test, entry->row[0].person, 30);
    CHECK_EQ_U64(test, entry->row[1].flags, STAFF_ROW_ADDED);
    CHECK(test, place_row(1, 0, 1, 0));
    CHECK(test, place_row(1, 1, 0, 0));
    CHECK_EQ_U64(test, roster()->n_unapplied, 2);
}

static void t_row_set_of_a_17th_key_is_unapplied(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    for (uint8_t slot = 1; slot <= MONEY_VENUE_PER_EVENT; slot++) CHECK(test, place_row(1, 1, slot, STAFF_ROW_ADDED));
    CHECK_EQ_U64(test, money_venue_bench_held(1)->n_rows, MONEY_VENUE_PER_EVENT);
    CHECK_EQ_U64(test, roster()->n_unapplied, 0);
    CHECK(test, place_row(1, 1, 17, STAFF_ROW_ADDED));
    CHECK_EQ_U64(test, roster()->n_unapplied, 1);
}

static void t_row_dropped_keeps_order_of_the_rows_left(ctest_t *test) {
    const money_venue_held *entry;
    CHECK(test, money_venue_bench_open());
    CHECK(test, place_row(1, 1, 1, STAFF_ROW_ADDED));
    CHECK(test, place_row(1, 1, 2, STAFF_ROW_ADDED));
    CHECK(test, place_row(1, 2, 1, STAFF_ROW_ADDED));
    entry = money_venue_bench_held(1);
    CHECK(test, money_venue_bench_drop_row(1, (money_venue_bench_place){1, 2}));
    CHECK_EQ_U64(test, entry->n_rows, 2);
    CHECK_EQ_U64(test, entry->row[1].position, 2);
    CHECK_EQ_U64(test, entry->row[2].position, 0);
    CHECK(test, money_venue_bench_drop_row(1, (money_venue_bench_place){1, 2}));
    CHECK(test, money_venue_bench_drop_row(9, (money_venue_bench_place){1, 1}));
    CHECK_EQ_U64(test, roster()->n_unapplied, 0);
}

static void t_row_dropped_frees_the_open_entry_with_its_last_row(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    CHECK(test, place_row(1, 1, 1, STAFF_ROW_ADDED));
    CHECK(test, place_row(1, 2, 1, STAFF_ROW_ADDED));
    CHECK(test, money_venue_bench_drop_row(1, (money_venue_bench_place){1, 1}));
    CHECK(test, money_venue_bench_held(1) != NULL);
    CHECK(test, money_venue_bench_drop_row(1, (money_venue_bench_place){2, 1}));
    CHECK(test, money_venue_bench_held(1) == NULL);
    CHECK_EQ_U64(test, roster()->n_events, 0);
}

static bool prepare(void) {
    money_venue_line lines[2] = {{BENCH_HOST, 1, -30, 0}, {BENCH_BARMAN, 2, -60, 60}};
    return money_venue_bench_open() && money_venue_bench_positions() && money_venue_bench_defaults_at(5, lines, 2, 0);
}

static void t_event_frozen_copies_the_view_with_times_and_pay_fixed(ctest_t *test) {
    const money_venue_held *entry;
    CHECK(test, prepare());
    CHECK(test, money_venue_bench_row(1, (money_venue_bench_place){BENCH_BARMAN, 2}, 0, 12));
    CHECK(test, money_venue_bench_frozen(1, 5, 50000, 60000));
    entry = money_venue_bench_held(1);
    CHECK(test, entry != NULL);
    CHECK(test, entry->state == MONEY_VENUE_ENTRY_FROZEN);
    CHECK_EQ_I64(test, entry->start_utc, 50000);
    CHECK_EQ_I64(test, entry->end_utc, 60000);
    CHECK_EQ_U64(test, entry->n_rows, 3);
    CHECK_EQ_U64(test, entry->row[0].position, BENCH_BARMAN);
    CHECK_EQ_U64(test, entry->row[1].person, 12);
    CHECK_EQ_U64(test, entry->row[1].flags, STAFF_ROW_TIMES_FIXED | STAFF_ROW_PAY_FIXED);
    CHECK_EQ_I64(test, entry->row[1].start_offset, -60);
    CHECK_EQ_I64(test, entry->row[2].pay_cents, 6500);
}

static void t_event_frozen_leaves_a_started_entry_alone(ctest_t *test) {
    const money_venue_held *entry;
    static money_venue_roster before;
    CHECK(test, money_venue_bench_open());
    CHECK(test, money_venue_bench_positions());
    CHECK(test, place_row(1, BENCH_HOST, 1, 0));
    CHECK(test, place_row(1, BENCH_BARMAN, 1, STAFF_ROW_ADDED));
    CHECK(test, money_venue_bench_frozen(1, 0, 50000, 60000));
    entry = money_venue_bench_held(1);
    CHECK_EQ_U64(test, entry->n_rows, 1);
    CHECK_EQ_U64(test, entry->row[0].flags, STAFF_ROW_ADDED | STAFF_ROW_TIMES_FIXED | STAFF_ROW_PAY_FIXED);
    before = *roster();
    CHECK(test, money_venue_bench_frozen(1, 0, 70000, 80000));
    CHECK_EQ_MEM(test, roster(), sizeof before, &before, sizeof before);
}

static void t_a_started_entry_keeps_its_rows_sorted_by_position_then_slot(ctest_t *test) {
    const money_venue_held *entry;
    CHECK(test, prepare());
    CHECK(test, place_row(1, BENCH_HOST, 1, STAFF_ROW_ADDED));
    CHECK(test, place_row(1, BENCH_DOOR, 1, STAFF_ROW_ADDED));
    CHECK(test, money_venue_bench_frozen(1, 5, 50000, 60000));
    entry = money_venue_bench_held(1);
    CHECK_EQ_U64(test, entry->n_rows, 4);
    for (unsigned index = 1; index < entry->n_rows; index++) {
        const money_venue_row *last = &entry->row[index - 1u];
        const money_venue_row *row = &entry->row[index];
        CHECK(test, last->position < row->position || (last->position == row->position && last->slot < row->slot));
    }
}

static void base_state(void) {
    (void)prepare();
    (void)place_row(1, BENCH_BARMAN, 1, 0);
    (void)place_row(2, BENCH_HOST, 4, STAFF_ROW_ADDED);
    base = *roster();
}

static bool twice_equals_once(uint16_t kind, const void *payload, uint32_t bytes) {
    base_state();
    if (money_venue_bench_fold(kind, payload, bytes, true) != EVTEST_OK) return false;
    once = *roster();
    if (money_venue_bench_fold(kind, payload, bytes, true) != EVTEST_OK) return false;
    return memcmp(&once, roster(), sizeof once) == 0 && memcmp(&once, &base, sizeof once) != 0;
}

static void t_each_state_fact_twice_gives_the_bytes_of_once(ctest_t *test) {
    staff_position position = {.position = BENCH_HOST, .pay_cents = 6600};
    staff_shift_row removed = money_venue_bench_row_fact(1, (money_venue_bench_place){BENCH_BARMAN, 2}, STAFF_ROW_REMOVED, 0);
    staff_row_drop drop = {.position = BENCH_HOST, .slot = 4};
    staff_frozen frozen = {.start_utc = 50000, .end_utc = 60000};
    memcpy(position.name, "hostess", 7);
    money_venue_bench_id(drop.event, 2);
    money_venue_bench_id(frozen.event, 1);
    money_venue_bench_series_id(frozen.series, 5);
    CHECK(test, twice_equals_once(MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &position, sizeof position));
    CHECK(test, twice_equals_once(MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, &removed, sizeof removed));
    CHECK(test, twice_equals_once(MONEY_FOREIGN_STAFF_SHIFTS_ROW_DROPPED, &drop, sizeof drop));
    CHECK(test, twice_equals_once(MONEY_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN, &frozen, sizeof frozen));
}

static void t_defaults_set_twice_gives_the_bytes_of_once(ctest_t *test) {
    unsigned char fact[sizeof(staff_defaults) + sizeof(money_venue_line)] = {0};
    staff_defaults head = {.line_count = 1};
    money_venue_line line = {BENCH_HOST, 3, 0, 0};
    uint8_t series[MONEY_VENUE_ID_BYTES];
    money_venue_bench_series_id(head.series, 6);
    money_venue_bench_series_id(series, 6);
    memcpy(fact, &head, sizeof head);
    memcpy(fact + sizeof head, &line, sizeof line);
    CHECK(test, twice_equals_once(MONEY_FOREIGN_STAFF_SHIFTS_DEFAULTS_SET, fact, sizeof fact));
    CHECK_EQ_U64(test, roster()->n_series, 2);
    CHECK(test, money_venue_defaults_of(money_venue_bench_state(), series) != NULL);
}

CTEST_SUITE("money_venue_shifts_fold",
    {"each_state_fact_twice_gives_the_bytes_of_once", t_each_state_fact_twice_gives_the_bytes_of_once},
    {"defaults_set_twice_gives_the_bytes_of_once", t_defaults_set_twice_gives_the_bytes_of_once},
    {"position_set_overwrites_its_slot_and_counts_bad_ids", t_position_set_overwrites_its_slot_and_counts_bad_ids},
    {"defaults_set_claims_keeps_since_and_frees_on_zero", t_defaults_set_claims_keeps_since_and_frees_on_zero},
    {"row_set_claims_an_entry_replaces_by_key_and_appends", t_row_set_claims_an_entry_replaces_by_key_and_appends},
    {"row_set_of_a_17th_key_is_unapplied", t_row_set_of_a_17th_key_is_unapplied},
    {"row_dropped_keeps_order_of_the_rows_left", t_row_dropped_keeps_order_of_the_rows_left},
    {"row_dropped_frees_the_open_entry_with_its_last_row", t_row_dropped_frees_the_open_entry_with_its_last_row},
    {"event_frozen_copies_the_view_with_times_and_pay_fixed", t_event_frozen_copies_the_view_with_times_and_pay_fixed},
    {"event_frozen_leaves_a_started_entry_alone", t_event_frozen_leaves_a_started_entry_alone},
    {"a_started_entry_keeps_its_rows_sorted_by_position_then_slot",
     t_a_started_entry_keeps_its_rows_sorted_by_position_then_slot})
