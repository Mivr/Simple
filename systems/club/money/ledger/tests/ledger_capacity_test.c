#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/ledger/tests/lgfx.h"

enum { NIGHT = LGFX_NIGHT, BIG_TEXT = LEDGER_COUNTERPARTY_MAX + LEDGER_NOTE_MAX };

static lgfx_store_t g_store;

static bool fill_entries(uint32_t entries, int32_t amount_cents) {
    uint32_t slot;
    for (slot = 0; slot < entries; slot++) {
        if (lgfx_add_cash(&g_store, LEDGER_IN, amount_cents, NIGHT) != slot + 1u) return false;
    }
    return true;
}

static bool fill_counts(uint32_t counts) {
    uint32_t slot;
    for (slot = 0; slot < counts; slot++) {
        if (lgfx_record_cash(&g_store, NIGHT, 0, false) != slot + 1u) return false;
    }
    return true;
}

static ledger_entry_t big_entry(void) {
    ledger_entry_t entry = lgfx_entry(LEDGER_OUT, 100, NIGHT);
    memset(entry.counterparty, 'K', sizeof entry.counterparty);
    entry.note_len = LEDGER_NOTE_MAX;
    return entry;
}

static void t_entry_6144_is_accepted_and_6145_refused_full(ctest_t *t) {
    ledger_space_t space;
    lgfx_reset(&g_store);
    CHECK(t, fill_entries(LEDGER_ENTRIES_CAP - 1u, 100));
    CHECK(t, ledger_space(&g_store.ledger, &g_store.texts, &space));
    CHECK_EQ_U64(t, space.entries_free, 1);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 100, NIGHT), LEDGER_ENTRIES_CAP);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 100, NIGHT), 0);
    CHECK_EQ_U64(t, lgfx_last_reason(), LEDGER_REJECT_FULL);
    CHECK_EQ_U64(t, g_store.ledger.n_entries, LEDGER_ENTRIES_CAP);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), (int64_t)LEDGER_ENTRIES_CAP * 100);
}

static void t_a_settled_count_needs_room_for_its_correction(ctest_t *t) {
    lgfx_reset(&g_store);
    CHECK(t, fill_entries(LEDGER_ENTRIES_CAP, 1));
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, 6000, true), 0);
    CHECK_EQ_U64(t, lgfx_last_reason(), LEDGER_REJECT_FULL);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, LEDGER_ENTRIES_CAP, true), 1);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, 6000, false), 2);
    CHECK_EQ_U64(t, g_store.ledger.n_entries, LEDGER_ENTRIES_CAP);
}

static void t_count_512_is_accepted_and_513_refused_full(ctest_t *t) {
    lgfx_reset(&g_store);
    CHECK(t, fill_counts(LEDGER_COUNTS_CAP));
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, 0, false), 0);
    CHECK_EQ_U64(t, lgfx_last_reason(), LEDGER_REJECT_FULL);
    CHECK_EQ_U64(t, g_store.ledger.n_counts, LEDGER_COUNTS_CAP);
    CHECK_EQ_U64(t, ledger_last_count(&g_store.ledger, NIGHT), LEDGER_COUNTS_CAP);
}

static void t_void_512_is_accepted_and_513_refused_full(ctest_t *t) {
    uint32_t slot;
    bool all = true;
    lgfx_reset(&g_store);
    CHECK(t, fill_entries(LEDGER_VOIDS_CAP + 1u, 100));
    for (slot = 1; slot <= LEDGER_VOIDS_CAP; slot++) all = all && lgfx_void(&g_store, slot, 0) == slot;
    CHECK(t, all);
    CHECK_EQ_U64(t, lgfx_void(&g_store, LEDGER_VOIDS_CAP + 1u, 0), 0);
    CHECK_EQ_U64(t, lgfx_last_reason(), LEDGER_REJECT_FULL);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), 100);
}

static uint32_t text_free(void) {
    ledger_space_t space;
    if (!ledger_space(&g_store.ledger, &g_store.texts, &space)) return 0;
    return space.text_free;
}

static bool fill_text_to(uint32_t free_bytes) {
    ledger_entry_t entry = big_entry();
    uint32_t next = 1;
    while (text_free() - free_bytes >= BIG_TEXT) {
        if (lgfx_add(&g_store, &entry) != next++) return false;
    }
    return true;
}

static void t_the_last_pool_byte_is_used_and_one_more_is_refused(ctest_t *t) {
    ledger_entry_t entry = big_entry(), empty = lgfx_entry(LEDGER_IN, 100, NIGHT);
    ledger_count_t count = lgfx_count(NIGHT, 0, false);
    ledger_void_t voiding = lgfx_voiding(1, "x");
    lgfx_reset(&g_store);
    CHECK(t, fill_text_to(0));
    CHECK(t, text_free() < BIG_TEXT);
    entry.note_len = (uint16_t)(text_free() - LEDGER_COUNTERPARTY_MAX);
    CHECK(t, lgfx_add(&g_store, &entry) != 0);
    CHECK_EQ_U64(t, g_store.texts.used, LEDGER_TEXT_POOL);
    CHECK_EQ_U64(t, text_free(), 0);
    lgfx_set_text(empty.counterparty, sizeof empty.counterparty, "A");
    CHECK_EQ_U64(t, lgfx_add(&g_store, &empty), 0);
    CHECK_EQ_U64(t, lgfx_last_reason(), LEDGER_REJECT_TEXTS_FULL);
    count.note_len = 1;
    CHECK_EQ_U64(t, lgfx_record(&g_store, &count), 0);
    CHECK_EQ_U64(t, lgfx_last_reason(), LEDGER_REJECT_TEXTS_FULL);
    CHECK_EQ_U64(t, lgfx_send(&g_store, LEDGER_VOID_ENTRY, &voiding, sizeof voiding), 1);
    CHECK_EQ_U64(t, lgfx_last_reason(), LEDGER_REJECT_TEXTS_FULL);
    lgfx_set_text(empty.counterparty, sizeof empty.counterparty, "");
    CHECK(t, lgfx_add(&g_store, &empty) != 0);
    CHECK_EQ_U64(t, g_store.texts.n_refused, 0);
}

static void t_space_reports_what_is_left(ctest_t *t) {
    ledger_space_t space;
    lgfx_reset(&g_store);
    CHECK(t, ledger_space(&g_store.ledger, &g_store.texts, &space));
    CHECK_EQ_U64(t, space.entries_free, LEDGER_ENTRIES_CAP);
    CHECK_EQ_U64(t, space.counts_free, LEDGER_COUNTS_CAP);
    CHECK_EQ_U64(t, space.voids_free, LEDGER_VOIDS_CAP);
    CHECK_EQ_U64(t, space.text_free, LEDGER_TEXT_POOL);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 100, NIGHT), 1);
    CHECK_EQ_U64(t, lgfx_void(&g_store, 1, 0), 1);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, 0, false), 1);
    CHECK(t, ledger_space(&g_store.ledger, &g_store.texts, &space));
    CHECK_EQ_U64(t, space.entries_free, LEDGER_ENTRIES_CAP - 1);
    CHECK_EQ_U64(t, space.counts_free, LEDGER_COUNTS_CAP - 1);
    CHECK_EQ_U64(t, space.voids_free, LEDGER_VOIDS_CAP - 1);
    CHECK_EQ_U64(t, space.text_free, LEDGER_TEXT_POOL - strlen("Lemon Stall") - strlen("wrong amount"));
    CHECK(t, !ledger_space(NULL, &g_store.texts, &space));
    CHECK(t, !ledger_space(&g_store.ledger, NULL, &space));
    CHECK(t, !ledger_space(&g_store.ledger, &g_store.texts, NULL));
}

CTEST_SUITE("ledger_capacity",
    {"entry_6144_is_accepted_and_6145_refused_full", t_entry_6144_is_accepted_and_6145_refused_full},
    {"a_settled_count_needs_room_for_its_correction", t_a_settled_count_needs_room_for_its_correction},
    {"count_512_is_accepted_and_513_refused_full", t_count_512_is_accepted_and_513_refused_full},
    {"void_512_is_accepted_and_513_refused_full", t_void_512_is_accepted_and_513_refused_full},
    {"the_last_pool_byte_is_used_and_one_more_is_refused", t_the_last_pool_byte_is_used_and_one_more_is_refused},
    {"space_reports_what_is_left", t_space_reports_what_is_left})
