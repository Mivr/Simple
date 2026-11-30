#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/ledger/tests/lgfx.h"

enum { NIGHT = LGFX_NIGHT, REASONS = 15 };

static lgfx_store_t g_store;

typedef uint8_t (*scenario_fn)(void);

static const char k_note[] = "a note long enough to need a second part of text, here";

static uint8_t bad_field_on_add(void) {
    ledger_entry_t entry = lgfx_entry(LEDGER_IN, 100, NIGHT);
    entry.reserved = 1;
    return lgfx_refusal(&g_store, LEDGER_ADD_ENTRY, &entry, sizeof entry);
}

static uint8_t bad_night_on_count(void) {
    ledger_count_t count = lgfx_count(LEDGER_NIGHT_MAX + 1, 0, false);
    return lgfx_refusal(&g_store, LEDGER_RECORD_COUNT, &count, sizeof count);
}

static uint8_t bad_amount_on_import(void) {
    ledger_entry_t entry = lgfx_imported(LEDGER_IN, -1, NIGHT, 1);
    return lgfx_refusal(&g_store, LEDGER_PUT_IMPORTED_ENTRY, &entry, sizeof entry);
}

static uint8_t unknown_on_void(void) {
    ledger_void_t voiding = lgfx_voiding(1, "typo");
    return lgfx_refusal(&g_store, LEDGER_VOID_ENTRY, &voiding, sizeof voiding);
}

static uint8_t already_voided_on_void(void) {
    (void)lgfx_add_cash(&g_store, LEDGER_IN, 100, NIGHT);
    (void)lgfx_void(&g_store, 1, 0);
    (void)lgfx_void(&g_store, 1, 0);
    return lgfx_last_reason();
}

static uint8_t not_voided_on_add(void) {
    ledger_entry_t entry = lgfx_entry(LEDGER_IN, 100, NIGHT);
    (void)lgfx_add_cash(&g_store, LEDGER_IN, 100, NIGHT);
    entry.replaces = 1;
    return lgfx_refusal(&g_store, LEDGER_ADD_ENTRY, &entry, sizeof entry);
}

static uint8_t already_replaced_on_add(void) {
    ledger_entry_t entry = lgfx_entry(LEDGER_IN, 100, NIGHT);
    (void)lgfx_add_cash(&g_store, LEDGER_IN, 100, NIGHT);
    (void)lgfx_void(&g_store, 1, 0);
    entry.replaces = 1;
    (void)lgfx_add(&g_store, &entry);
    return lgfx_refusal(&g_store, LEDGER_ADD_ENTRY, &entry, sizeof entry);
}

static uint8_t before_count_on_import(void) {
    ledger_entry_t entry = lgfx_imported(LEDGER_IN, 100, NIGHT - 1, 1);
    (void)lgfx_record_cash(&g_store, NIGHT, 0, false);
    return lgfx_refusal(&g_store, LEDGER_PUT_IMPORTED_ENTRY, &entry, sizeof entry);
}

static uint8_t count_not_last_on_imported_count(void) {
    ledger_count_t count = lgfx_imported_count(NIGHT - 1, 1, 0);
    (void)lgfx_add_cash(&g_store, LEDGER_IN, 100, NIGHT);
    return lgfx_refusal(&g_store, LEDGER_PUT_IMPORTED_COUNT, &count, sizeof count);
}

static uint8_t not_empty_on_import(void) {
    ledger_entry_t entry = lgfx_imported(LEDGER_IN, 100, NIGHT, 0);
    entry.kind = LEDGER_KIND_OPENING;
    (void)lgfx_add_cash(&g_store, LEDGER_IN, 100, NIGHT);
    return lgfx_refusal(&g_store, LEDGER_PUT_IMPORTED_ENTRY, &entry, sizeof entry);
}

static uint8_t import_changed_on_imported_count(void) {
    ledger_count_t count = lgfx_imported_count(NIGHT, 1, 0);
    (void)lgfx_record(&g_store, &count);
    count.counted_cents = 1;
    return lgfx_refusal(&g_store, LEDGER_PUT_IMPORTED_COUNT, &count, sizeof count);
}

static uint8_t full_on_count(void) {
    uint32_t slot;
    for (slot = 0; slot < LEDGER_COUNTS_CAP; slot++) (void)lgfx_record_cash(&g_store, NIGHT, 0, false);
    return lgfx_record_cash(&g_store, NIGHT, 0, false) == 0 ? lgfx_last_reason() : LGFX_NO_FACT;
}

static uint8_t texts_full_on_void(void) {
    ledger_entry_t entry = lgfx_entry(LEDGER_OUT, 100, NIGHT);
    ledger_space_t space;
    entry.note_len = LEDGER_NOTE_MAX;
    while (lgfx_add(&g_store, &entry) != 0) continue;
    if (!ledger_space(&g_store.ledger, &g_store.texts, &space)) return LGFX_NO_FACT;
    entry.note_len = (uint16_t)(space.text_free - strlen("Lemon Stall"));
    if (lgfx_add(&g_store, &entry) == 0) return LGFX_NO_FACT;
    (void)lgfx_void(&g_store, 1, 0);
    return lgfx_last_reason();
}

static uint8_t text_order_on_put_text(void) {
    ledger_entry_t entry = lgfx_entry(LEDGER_OUT, 100, NIGHT);
    uint8_t owner[TEXTPARTS_OWNER_BYTES];
    textparts_part_t part;
    entry.note_len = (uint16_t)strlen(k_note);
    (void)lgfx_add(&g_store, &entry);
    lgfx_owner_id(owner, 1);
    part = lgfx_part(owner, LEDGER_TEXT_ENTRY_NOTE, k_note, 1);
    return lgfx_refusal(&g_store, LEDGER_PUT_TEXT, &part, sizeof part);
}

static uint8_t text_done_on_put_text(void) {
    ledger_entry_t entry = lgfx_entry(LEDGER_OUT, 100, NIGHT);
    uint8_t owner[TEXTPARTS_OWNER_BYTES];
    textparts_part_t part;
    (void)lgfx_add_noted(&g_store, &entry, k_note);
    lgfx_owner_id(owner, 1);
    part = lgfx_part(owner, LEDGER_TEXT_ENTRY_NOTE, k_note, 1);
    part.text[0] = 'X';
    return lgfx_refusal(&g_store, LEDGER_PUT_TEXT, &part, sizeof part);
}

static const scenario_fn k_scenarios[REASONS] = {
    bad_field_on_add,       bad_night_on_count,      bad_amount_on_import,
    unknown_on_void,        already_voided_on_void,  not_voided_on_add,
    already_replaced_on_add, before_count_on_import, count_not_last_on_imported_count,
    not_empty_on_import,    import_changed_on_imported_count, full_on_count,
    texts_full_on_void,     text_order_on_put_text,  text_done_on_put_text,
};

static void t_each_of_the_fifteen_reasons_is_given_where_the_contract_says(ctest_t *t) {
    uint8_t reason;
    for (reason = 1; reason <= REASONS; reason++) {
        lgfx_reset(&g_store);
        CHECK_EQ_U64(t, k_scenarios[reason - 1u](), reason);
    }
    CHECK_EQ_U64(t, LEDGER_REJECT_TEXT_DONE, REASONS);
}

static void t_a_refusal_changes_nothing_but_the_rejection_count(ctest_t *t) {
    static lgfx_store_t before;
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 100, NIGHT), 1);
    before = g_store;
    CHECK_EQ_U64(t, bad_field_on_add(), LEDGER_REJECT_BAD_FIELD);
    CHECK_EQ_U64(t, g_store.ledger.n_rejected, 1);
    g_store.ledger.n_rejected = 0;
    CHECK_EQ_MEM(t, &g_store, sizeof g_store, &before, sizeof before);
}

CTEST_SUITE("ledger_reasons",
    {"each_of_the_fifteen_reasons_is_given_where_the_contract_says",
     t_each_of_the_fifteen_reasons_is_given_where_the_contract_says},
    {"a_refusal_changes_nothing_but_the_rejection_count", t_a_refusal_changes_nothing_but_the_rejection_count})
