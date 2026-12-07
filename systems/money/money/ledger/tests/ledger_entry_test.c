#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ledger/tests/ledger_bench.h"

enum { NIGHT = BENCH_NIGHT };

typedef void (*mutate_fn)(bench_entry *entry);

static void set_reserved(bench_entry *entry) { entry->add.reserved[1] = 1; }
static void set_provisional(bench_entry *entry) { entry->add.flags = LEDGER_SHARED_FLAG_PROVISIONAL; }
static void set_from_count(bench_entry *entry) { entry->add.flags = LEDGER_SHARED_FLAG_FROM_COUNT; }
static void set_imported_flag(bench_entry *entry) { entry->add.flags = LEDGER_SHARED_FLAG_IMPORTED; }
static void set_voided_flag(bench_entry *entry) { entry->add.flags = LEDGER_SHARED_FLAG_VOIDED; }
static void set_direction(bench_entry *entry) { entry->add.direction = 3; }
static void set_kind(bench_entry *entry) { entry->add.kind = 7; }
static void set_category(bench_entry *entry) { entry->add.category = 11; }
static void set_till(bench_entry *entry) { entry->add.till = 4; }
static void set_bad_pair(bench_entry *entry) { entry->add.direction = LEDGER_SHARED_OUT; entry->add.kind = LEDGER_SHARED_KIND_INCOME; }
static void set_no_person(bench_entry *entry) { entry->add.call.ticket.person = 0; }
static void set_long_note(bench_entry *entry) { entry->note = bench_repeat("n", LEDGER_SHARED_NOTE_MAX + 1u); }
static void set_long_counterparty(bench_entry *entry) { entry->counterparty = bench_repeat("c", 33); }
static void set_line_break(bench_entry *entry) { entry->counterparty = "Inv\nented"; }
static void set_delete_byte(bench_entry *entry) { entry->counterparty = "\x7Fnvented"; }

static const mutate_fn bad_fields[] = {
    set_reserved,  set_provisional, set_from_count, set_imported_flag, set_voided_flag,       set_direction,
    set_kind,      set_category,    set_till,       set_bad_pair,      set_no_person,         set_long_note,
    set_long_counterparty, set_line_break, set_delete_byte,
};

static void t_an_entry_is_added_with_the_next_id_and_its_fields_unchanged(ctest_t *test) {
    bench_entry entry = bench_cash(LEDGER_SHARED_IN, 39500, NIGHT);
    money_ledger_entry_added added;
    CHECK(test, bench_open());
    entry.add.till = LEDGER_SHARED_TILL_BAR;
    entry.note = "twelve bytes";
    CHECK_EQ_I64(test, bench_send_entry(&entry), EVTEST_OK);
    CHECK_EQ_U64(test, ledger_bench_outputs(), 2);
    CHECK_EQ_U64(test, ledger_bench_kind(0), MONEY_LEDGER_ENTRY_ADDED);
    CHECK(test, bench_caused_by_the_request());
    added = bench_added_at(0);
    CHECK_EQ_U64(test, added.entry, 1);
    CHECK_EQ_I64(test, added.night, NIGHT);
    CHECK_EQ_I64(test, added.amount_cents, 39500);
    CHECK_EQ_U64(test, added.recorded_by, BENCH_PERSON);
    CHECK_EQ_U64(test, added.till, LEDGER_SHARED_TILL_BAR);
    CHECK_EQ_U64(test, added.counterparty_bytes, 17);
    CHECK_EQ_U64(test, added.note_bytes, 12);
    CHECK_EQ_U64(test, added.flags + added.import_key + added.replaces + added.text_missing, 0);
    CHECK_EQ_U64(test, bench_ledger()->n_entries, 1);
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), 39500);
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_OUT, 1850, NIGHT), 2);
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), 37650);
}

static void t_every_bad_field_is_refused_bad_field(ctest_t *test) {
    uint32_t count = sizeof bad_fields / sizeof bad_fields[0];
    bench_entry nul = bench_cash(LEDGER_SHARED_IN, 1000, NIGHT);
    static bench_record record;
    nul.counterparty = "x";
    CHECK(test, ledger_bench_open_direct());
    for (uint32_t slot = 0; slot < count; slot++) {
        bench_entry entry = bench_cash(LEDGER_SHARED_IN, 1000, NIGHT);
        bad_fields[slot](&entry);
        CHECK_EQ_U64(test, bench_entry_refusal(&entry), LEDGER_REASON_BAD_FIELD);
    }
    bench_entry_record(&nul, &record);
    record.bytes[sizeof(money_ledger_add)] = 0;
    CHECK_EQ_I64(test, ledger_bench_send(&record), EVTEST_OK);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_BAD_FIELD);
    ledger_bench_at(0);
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 1000, NIGHT), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_BAD_FIELD);
    CHECK_EQ_U64(test, bench_ledger()->n_entries, 0);
    CHECK_EQ_U64(test, bench_ledger()->n_rejected, count + 2u);
}

static void t_a_rejection_carries_the_command_and_what_it_named(ctest_t *test) {
    bench_entry entry = bench_cash(LEDGER_SHARED_IN, 0, NIGHT);
    money_ledger_rejected rejected;
    CHECK(test, bench_open());
    entry.add.replaces = 9;
    CHECK_EQ_I64(test, bench_send_entry(&entry), EVTEST_OK);
    CHECK_EQ_U64(test, ledger_bench_outputs(), 2);
    rejected = ledger_bench_rejected();
    CHECK_EQ_U64(test, rejected.reason, LEDGER_REASON_BAD_AMOUNT);
    CHECK_EQ_U64(test, rejected.command, MONEY_LEDGER_COMMAND_ADD_ENTRY);
    CHECK_EQ_U64(test, rejected.subject, 9);
    CHECK_EQ_I64(test, rejected.night, NIGHT);
    CHECK_EQ_U64(test, rejected.field, 0);
    CHECK_EQ_U64(test, rejected.import_key, 0);
    CHECK(test, bench_caused_by_the_request());
    CHECK_EQ_U64(test, bench_ledger()->n_rejected, 1);
}

static void t_nights_out_of_range_or_in_the_future_are_refused(ctest_t *test) {
    bench_entry early = bench_cash(LEDGER_SHARED_IN, 1000, LEDGER_SHARED_NIGHT_MIN - 1);
    bench_entry late = bench_cash(LEDGER_SHARED_IN, 1000, LEDGER_SHARED_NIGHT_MAX + 1);
    bench_entry ahead = bench_cash(LEDGER_SHARED_IN, 1000, NIGHT + 1);
    bench_entry first = bench_cash(LEDGER_SHARED_IN, 1000, LEDGER_SHARED_NIGHT_MIN);
    CHECK(test, bench_open());
    ledger_bench_at(bench_time_of(NIGHT));
    CHECK_EQ_U64(test, bench_entry_refusal(&early), LEDGER_REASON_BAD_NIGHT);
    CHECK_EQ_U64(test, bench_entry_refusal(&late), LEDGER_REASON_BAD_NIGHT);
    CHECK_EQ_U64(test, bench_entry_refusal(&ahead), LEDGER_REASON_BAD_NIGHT);
    CHECK_EQ_U64(test, bench_add(&first), 1);
    ahead.add.night = NIGHT;
    CHECK_EQ_U64(test, bench_add(&ahead), 2);
}

static void t_amounts_outside_one_cent_to_twenty_thousand_euro_are_refused(ctest_t *test) {
    bench_entry zero = bench_cash(LEDGER_SHARED_IN, 0, NIGHT);
    bench_entry negative = bench_cash(LEDGER_SHARED_IN, -1, NIGHT);
    bench_entry above = bench_cash(LEDGER_SHARED_OUT, LEDGER_SHARED_ENTRY_MAX_CENTS + 1, NIGHT);
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, bench_entry_refusal(&zero), LEDGER_REASON_BAD_AMOUNT);
    CHECK_EQ_U64(test, bench_entry_refusal(&negative), LEDGER_REASON_BAD_AMOUNT);
    CHECK_EQ_U64(test, bench_entry_refusal(&above), LEDGER_REASON_BAD_AMOUNT);
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 1, NIGHT), 1);
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, LEDGER_SHARED_ENTRY_MAX_CENTS, NIGHT), 2);
}

static void t_a_replacement_needs_a_voided_entry_not_yet_replaced(ctest_t *test) {
    bench_entry again = bench_cash(LEDGER_SHARED_OUT, 7000, NIGHT);
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_OUT, 6000, NIGHT), 1);
    again.add.replaces = 2;
    CHECK_EQ_U64(test, bench_entry_refusal(&again), LEDGER_REASON_UNKNOWN);
    again.add.replaces = 1;
    CHECK_EQ_U64(test, bench_entry_refusal(&again), LEDGER_REASON_NOT_VOIDED);
    CHECK_EQ_U64(test, bench_void_entry(1, 0), 1);
    CHECK_EQ_U64(test, money_ledger_shared_void_of(bench_ledger(), 1)->replaced_by, 0);
    CHECK_EQ_U64(test, bench_add(&again), 2);
    CHECK_EQ_U64(test, ledger_bench_answered().replaces, 1);
    CHECK_EQ_U64(test, money_ledger_shared_void_of(bench_ledger(), 1)->replaced_by, 2);
    CHECK_EQ_U64(test, money_ledger_shared_replaced_entry(bench_ledger(), 2), 1);
    CHECK_EQ_U64(test, money_ledger_shared_replaced_entry(bench_ledger(), 1), 0);
    CHECK_EQ_U64(test, bench_entry_refusal(&again), LEDGER_REASON_ALREADY_REPLACED);
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), -7000);
}

static void t_an_opening_goes_only_into_an_empty_ledger(ctest_t *test) {
    bench_entry opening = bench_typed(LEDGER_SHARED_IN, LEDGER_SHARED_KIND_OPENING, LEDGER_SHARED_CATEGORY_OPERATIONS, 120000);
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, bench_add(&opening), 1);
    CHECK_EQ_U64(test, bench_entry_refusal(&opening), LEDGER_REASON_NOT_EMPTY);
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, 0, true), 1);
    CHECK_EQ_U64(test, bench_entry_refusal(&opening), LEDGER_REASON_NOT_EMPTY);
}

static void t_the_first_failure_wins(ctest_t *test) {
    bench_entry entry = bench_cash(LEDGER_SHARED_IN, 0, LEDGER_SHARED_NIGHT_MAX + 1);
    CHECK(test, ledger_bench_open_direct());
    entry.add.reserved[0] = 1;
    CHECK_EQ_U64(test, bench_entry_refusal(&entry), LEDGER_REASON_BAD_FIELD);
    entry.add.reserved[0] = 0;
    CHECK_EQ_U64(test, bench_entry_refusal(&entry), LEDGER_REASON_BAD_NIGHT);
    entry.add.night = NIGHT;
    entry.add.replaces = 5;
    CHECK_EQ_U64(test, bench_entry_refusal(&entry), LEDGER_REASON_BAD_AMOUNT);
    entry.add.amount_cents = 100;
    entry.add.kind = LEDGER_SHARED_KIND_OPENING;
    ledger_bench_at(bench_time_of(NIGHT + 1));
    CHECK_EQ_U64(test, bench_record_cash(NIGHT + 1, 0, false), 1);
    CHECK_EQ_U64(test, bench_entry_refusal(&entry), LEDGER_REASON_UNKNOWN);
    entry.add.replaces = 0;
    CHECK_EQ_U64(test, bench_entry_refusal(&entry), LEDGER_REASON_NOT_EMPTY);
    entry.add.kind = LEDGER_SHARED_KIND_INCOME;
    CHECK_EQ_U64(test, bench_entry_refusal(&entry), LEDGER_REASON_BEFORE_COUNT);
}

static void t_other_types_versions_and_null_arguments_produce_nothing(ctest_t *test) {
    bench_entry entry = bench_cash(LEDGER_SHARED_IN, 1000, NIGHT);
    static bench_record record;
    CHECK(test, bench_open());
    bench_entry_record(&entry, &record);
    record.kind = MONEY_LEDGER_ENTRY_ADDED;
    CHECK(test, ledger_bench_send(&record) != EVTEST_OK);
    CHECK_EQ_U64(test, bench_ledger()->n_entries + bench_ledger()->n_rejected, 0);
    CHECK(test, ledger_bench_open_direct());
    entry.add.call.ticket.tool = CALL_TOOL_MAX + 1;
    CHECK_EQ_I64(test, bench_send_entry(&entry), EVTEST_OK);
    CHECK_EQ_U64(test, ledger_bench_outputs(), 0);
    entry.add.call.ticket.tool = MONEY_TOOL_ADD_CASH_ENTRY;
    entry.add.call.address.system = 0;
    CHECK_EQ_I64(test, bench_send_entry(&entry), EVTEST_OK);
    CHECK_EQ_U64(test, ledger_bench_outputs(), 0);
    entry.add.call.address.system = BENCH_SYSTEM;
    CHECK_EQ_U64(test, bench_add(&entry), 1);
}

CTEST_SUITE("ledger_entry",
    {"an_entry_is_added_with_the_next_id_and_its_fields_unchanged",
     t_an_entry_is_added_with_the_next_id_and_its_fields_unchanged},
    {"every_bad_field_is_refused_bad_field", t_every_bad_field_is_refused_bad_field},
    {"a_rejection_carries_the_command_and_what_it_named", t_a_rejection_carries_the_command_and_what_it_named},
    {"nights_out_of_range_or_in_the_future_are_refused", t_nights_out_of_range_or_in_the_future_are_refused},
    {"amounts_outside_one_cent_to_twenty_thousand_euro_are_refused",
     t_amounts_outside_one_cent_to_twenty_thousand_euro_are_refused},
    {"a_replacement_needs_a_voided_entry_not_yet_replaced", t_a_replacement_needs_a_voided_entry_not_yet_replaced},
    {"an_opening_goes_only_into_an_empty_ledger", t_an_opening_goes_only_into_an_empty_ledger},
    {"the_first_failure_wins", t_the_first_failure_wins},
    {"other_types_versions_and_null_arguments_produce_nothing",
     t_other_types_versions_and_null_arguments_produce_nothing})
