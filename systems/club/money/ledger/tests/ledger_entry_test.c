#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/ledger/tests/lgfx.h"

enum { NIGHT = LGFX_NIGHT };

static lgfx_store_t g_store;

typedef void (*mutate_fn)(ledger_entry_t *entry);

static uint8_t refusal_of(const ledger_entry_t *entry) {
    return lgfx_refusal(&g_store, LEDGER_ADD_ENTRY, entry, sizeof *entry);
}

static uint8_t cash_refusal(uint8_t direction, int32_t amount_cents, int32_t night) {
    ledger_entry_t entry = lgfx_entry(direction, amount_cents, night);
    return refusal_of(&entry);
}

static void set_entry_id(ledger_entry_t *entry) { entry->entry = 3; }
static void set_import_key(ledger_entry_t *entry) { entry->import_key = 1; }
static void set_reserved(ledger_entry_t *entry) { entry->reserved = 1; }
static void set_provisional(ledger_entry_t *entry) { entry->flags = LEDGER_FLAG_PROVISIONAL; }
static void set_from_count(ledger_entry_t *entry) { entry->flags = LEDGER_FLAG_FROM_COUNT; }
static void set_imported_flag(ledger_entry_t *entry) { entry->flags = LEDGER_FLAG_IMPORTED; }
static void set_voided_flag(ledger_entry_t *entry) { entry->flags = LEDGER_FLAG_VOIDED; }
static void set_direction(ledger_entry_t *entry) { entry->direction = 3; }
static void set_kind(ledger_entry_t *entry) { entry->kind = 7; }
static void set_category(ledger_entry_t *entry) { entry->category = 11; }
static void set_till(ledger_entry_t *entry) { entry->till = 4; }
static void set_bad_pair(ledger_entry_t *entry) { entry->direction = LEDGER_OUT; }
static void set_no_person(ledger_entry_t *entry) { entry->recorded_by = 0; }
static void set_no_time(ledger_entry_t *entry) { entry->recorded_utc = 0; }
static void set_long_note(ledger_entry_t *entry) { entry->note_len = LEDGER_NOTE_MAX + 1; }
static void set_line_break(ledger_entry_t *entry) { entry->counterparty[3] = '\n'; }
static void set_delete_byte(ledger_entry_t *entry) { entry->counterparty[0] = 0x7F; }
static void set_text_after_nul(ledger_entry_t *entry) { entry->counterparty[31] = 'x'; }

static const mutate_fn k_bad_fields[] = {
    set_entry_id,    set_import_key, set_reserved,  set_provisional, set_from_count, set_imported_flag,
    set_voided_flag, set_direction,  set_kind,      set_category,    set_till,       set_bad_pair,
    set_no_person,   set_no_time,    set_long_note, set_line_break,  set_delete_byte, set_text_after_nul,
};

static void t_an_entry_is_added_with_the_next_id_and_its_fields_unchanged(ctest_t *t) {
    ledger_entry_t entry = lgfx_entry(LEDGER_IN, 39500, NIGHT), added;
    lgfx_reset(&g_store);
    entry.till = LEDGER_TILL_BAR;
    entry.note_len = 12;
    CHECK_EQ_U64(t, lgfx_send(&g_store, LEDGER_ADD_ENTRY, &entry, sizeof entry), 1);
    CHECK_EQ_U64(t, lgfx_fact(0)->h.type, LEDGER_ENTRY_ADDED);
    CHECK_EQ_U64(t, lgfx_fact(0)->h.corr, 77);
    CHECK_EQ_U64(t, lgfx_fact(0)->h.mono_ms, 5000);
    added = lgfx_added(lgfx_fact(0));
    CHECK_EQ_U64(t, added.entry, 1);
    added.entry = 0;
    CHECK_EQ_MEM(t, &added, sizeof added, &entry, sizeof entry);
    CHECK_EQ_U64(t, g_store.ledger.n_entries, 1);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), 39500);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_OUT, 1850, NIGHT), 2);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), 37650);
}

static void t_every_bad_field_is_refused_bad_field(ctest_t *t) {
    size_t slot;
    lgfx_reset(&g_store);
    for (slot = 0; slot < sizeof k_bad_fields / sizeof k_bad_fields[0]; slot++) {
        ledger_entry_t entry = lgfx_entry(LEDGER_IN, 1000, NIGHT);
        k_bad_fields[slot](&entry);
        CHECK_EQ_U64(t, refusal_of(&entry), LEDGER_REJECT_BAD_FIELD);
    }
    CHECK_EQ_U64(t, g_store.ledger.n_entries, 0);
    CHECK_EQ_U64(t, g_store.ledger.n_rejected, sizeof k_bad_fields / sizeof k_bad_fields[0]);
}

static void t_a_rejection_carries_the_command_and_what_it_named(ctest_t *t) {
    ledger_entry_t entry = lgfx_entry(LEDGER_IN, 0, NIGHT);
    ledger_rejected_t rejected;
    lgfx_reset(&g_store);
    entry.replaces = 9;
    CHECK_EQ_U64(t, lgfx_send(&g_store, LEDGER_ADD_ENTRY, &entry, sizeof entry), 1);
    rejected = lgfx_rejected(lgfx_fact(0));
    CHECK_EQ_U64(t, rejected.reason, LEDGER_REJECT_BAD_AMOUNT);
    CHECK_EQ_U64(t, rejected.command, LEDGER_ADD_ENTRY);
    CHECK_EQ_U64(t, rejected.id, 9);
    CHECK_EQ_I64(t, rejected.night, NIGHT);
    CHECK_EQ_U64(t, rejected.field, 0);
    CHECK_EQ_U64(t, rejected.import_key, 0);
    CHECK_EQ_U64(t, lgfx_fact(0)->h.corr, 77);
}

static void t_nights_out_of_range_or_in_the_future_are_refused(ctest_t *t) {
    ledger_entry_t early = lgfx_entry(LEDGER_IN, 1000, LEDGER_NIGHT_MIN - 1);
    ledger_entry_t late = lgfx_entry(LEDGER_IN, 1000, LEDGER_NIGHT_MAX + 1);
    ledger_entry_t ahead = lgfx_entry(LEDGER_IN, 1000, NIGHT + 1);
    ledger_entry_t first = lgfx_entry(LEDGER_IN, 1000, LEDGER_NIGHT_MIN);
    lgfx_reset(&g_store);
    ahead.recorded_utc = lgfx_time(NIGHT);
    CHECK_EQ_U64(t, refusal_of(&early), LEDGER_REJECT_BAD_NIGHT);
    CHECK_EQ_U64(t, refusal_of(&late), LEDGER_REJECT_BAD_NIGHT);
    CHECK_EQ_U64(t, refusal_of(&ahead), LEDGER_REJECT_BAD_NIGHT);
    CHECK_EQ_U64(t, lgfx_add(&g_store, &first), 1);
    ahead.night = NIGHT;
    CHECK_EQ_U64(t, lgfx_add(&g_store, &ahead), 2);
}

static void t_amounts_outside_one_cent_to_twenty_thousand_euro_are_refused(ctest_t *t) {
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, cash_refusal(LEDGER_IN, 0, NIGHT), LEDGER_REJECT_BAD_AMOUNT);
    CHECK_EQ_U64(t, cash_refusal(LEDGER_IN, -1, NIGHT), LEDGER_REJECT_BAD_AMOUNT);
    CHECK_EQ_U64(t, cash_refusal(LEDGER_OUT, LEDGER_ENTRY_MAX_CENTS + 1, NIGHT), LEDGER_REJECT_BAD_AMOUNT);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 1, NIGHT), 1);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, LEDGER_ENTRY_MAX_CENTS, NIGHT), 2);
}

static void t_a_replacement_needs_a_voided_entry_not_yet_replaced(ctest_t *t) {
    ledger_entry_t again = lgfx_entry(LEDGER_OUT, 7000, NIGHT);
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_OUT, 6000, NIGHT), 1);
    again.replaces = 2;
    CHECK_EQ_U64(t, refusal_of(&again), LEDGER_REJECT_UNKNOWN);
    again.replaces = 1;
    CHECK_EQ_U64(t, refusal_of(&again), LEDGER_REJECT_NOT_VOIDED);
    CHECK_EQ_U64(t, lgfx_void(&g_store, 1, 0), 1);
    CHECK_EQ_U64(t, ledger_void(&g_store.ledger, 1)->replaced_by, 0);
    CHECK_EQ_U64(t, lgfx_add(&g_store, &again), 2);
    CHECK_EQ_U64(t, ledger_void(&g_store.ledger, 1)->replaced_by, 2);
    CHECK_EQ_U64(t, ledger_replaced_entry(&g_store.ledger, 2), 1);
    CHECK_EQ_U64(t, ledger_replaced_entry(&g_store.ledger, 1), 0);
    CHECK_EQ_U64(t, refusal_of(&again), LEDGER_REJECT_ALREADY_REPLACED);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), -7000);
}

static void t_an_opening_goes_only_into_an_empty_ledger(ctest_t *t) {
    ledger_entry_t opening = lgfx_typed(LEDGER_IN, LEDGER_KIND_OPENING, LEDGER_CATEGORY_OPERATIONS, 120000, NIGHT);
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_add(&g_store, &opening), 1);
    CHECK_EQ_U64(t, refusal_of(&opening), LEDGER_REJECT_NOT_EMPTY);
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, 0, true), 1);
    CHECK_EQ_U64(t, refusal_of(&opening), LEDGER_REJECT_NOT_EMPTY);
}

static void t_the_first_failure_wins(ctest_t *t) {
    ledger_entry_t entry = lgfx_entry(LEDGER_IN, 0, LEDGER_NIGHT_MAX + 1);
    lgfx_reset(&g_store);
    entry.reserved = 1;
    CHECK_EQ_U64(t, refusal_of(&entry), LEDGER_REJECT_BAD_FIELD);
    entry.reserved = 0;
    CHECK_EQ_U64(t, refusal_of(&entry), LEDGER_REJECT_BAD_NIGHT);
    entry.night = NIGHT;
    entry.replaces = 5;
    CHECK_EQ_U64(t, refusal_of(&entry), LEDGER_REJECT_BAD_AMOUNT);
    entry.amount_cents = 100;
    entry.kind = LEDGER_KIND_OPENING;
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT + 1, 0, false), 1);
    CHECK_EQ_U64(t, refusal_of(&entry), LEDGER_REJECT_UNKNOWN);
    entry.replaces = 0;
    CHECK_EQ_U64(t, refusal_of(&entry), LEDGER_REJECT_NOT_EMPTY);
    entry.kind = LEDGER_KIND_INCOME;
    CHECK_EQ_U64(t, refusal_of(&entry), LEDGER_REJECT_BEFORE_COUNT);
}

static void t_other_types_versions_and_null_arguments_produce_nothing(ctest_t *t) {
    ledger_entry_t entry = lgfx_entry(LEDGER_IN, 1000, NIGHT);
    static ev_t out[2];
    ev_t command = lgfx_ev(LEDGER_ADD_ENTRY, &entry, sizeof entry);
    const void *slices[2] = {&g_store.ledger, &g_store.texts};
    const void *missing[2] = {&g_store.ledger, NULL};
    rx_emit_t emit = {out, 0, 2};
    lgfx_reset(&g_store);
    command.h.ver = 2;
    CHECK_EQ_U64(t, lgfx_react(&g_store, &command, out, 2), 0);
    command = lgfx_ev(LEDGER_ENTRY_ADDED, &entry, sizeof entry);
    CHECK_EQ_U64(t, lgfx_react(&g_store, &command, out, 2), 0);
    command = lgfx_ev(LEDGER_ADD_ENTRY, &entry, sizeof entry);
    ledger_react(NULL, &command, &emit);
    ledger_react(missing, &command, &emit);
    ledger_react(slices, NULL, &emit);
    ledger_react(slices, &command, NULL);
    CHECK_EQ_U64(t, emit.n, 0);
    CHECK_EQ_U64(t, lgfx_react(&g_store, &command, out, 2), 1);
}

static void t_an_emit_buffer_too_small_is_marked_overfull(ctest_t *t) {
    ledger_entry_t entry = lgfx_entry(LEDGER_IN, 1000, NIGHT);
    ev_t command = lgfx_ev(LEDGER_ADD_ENTRY, &entry, sizeof entry), out[1];
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_react(&g_store, &command, out, 0), 1);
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
     t_other_types_versions_and_null_arguments_produce_nothing},
    {"an_emit_buffer_too_small_is_marked_overfull", t_an_emit_buffer_too_small_is_marked_overfull})
