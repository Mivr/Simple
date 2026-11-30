#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/ledger/tests/lgfx.h"

enum { NIGHT = LGFX_NIGHT };

static lgfx_store_t g_store, g_replayed;

static const char k_cyrillic_note[] =
    "\xd0\x91\xd0\xb0\xd0\xbd\xd0\xb0\xd0\xbd\xd0\xb8 \xd0\xb8 \xd0\xbb\xd0\xb8\xd0\xbc\xd0\xbe\xd0\xbd\xd0\xb8 "
    "for the bar, \xd0\xbf\xd0\xbb\xd0\xb0\xd1\x82\xd0\xb5\xd0\xbd\xd0\xbe \xd0\xb2 \xd0\xb1\xd1\x80\xd0\xbe\xd0\xb9";

static bool seed_imports(void) {
    ledger_entry_t opening = lgfx_imported(LEDGER_IN, 120000, NIGHT - 2, 0);
    ledger_entry_t row = lgfx_imported(LEDGER_OUT, 1200, NIGHT - 2, 1);
    ledger_count_t count = lgfx_imported_count(NIGHT - 1, 1, 118500);
    uint8_t owner[TEXTPARTS_OWNER_BYTES];
    opening.kind = LEDGER_KIND_OPENING;
    row.note_len = (uint16_t)strlen(k_cyrillic_note);
    row.flags = LEDGER_FLAG_PROVISIONAL;
    if (lgfx_import(&g_store, &opening) != 1 || lgfx_import(&g_store, &row) != 2) return false;
    lgfx_owner_import(owner, NIGHT - 2, 1);
    if (lgfx_send_note(&g_store, owner, LEDGER_TEXT_IMPORTED_ENTRY_NOTE, k_cyrillic_note) == 0) return false;
    return lgfx_record(&g_store, &count) == 1;
}

static bool seed_live(void) {
    ledger_entry_t noted = lgfx_entry(LEDGER_OUT, 1850, NIGHT);
    ledger_entry_t again = lgfx_entry(LEDGER_OUT, 7000, NIGHT);
    ledger_entry_t half = lgfx_entry(LEDGER_IN, 300, NIGHT);
    uint8_t owner[TEXTPARTS_OWNER_BYTES];
    textparts_part_t part;
    if (lgfx_add_noted(&g_store, &noted, k_cyrillic_note) == 0) return false;
    if (lgfx_add_cash(&g_store, LEDGER_OUT, 6000, NIGHT) == 0 || lgfx_void(&g_store, 5, 0) != 1) return false;
    again.replaces = 5;
    if (lgfx_add(&g_store, &again) == 0) return false;
    half.note_len = (uint16_t)strlen(k_cyrillic_note);
    if (lgfx_add(&g_store, &half) != 7) return false;
    lgfx_owner_id(owner, 7);
    part = lgfx_part(owner, LEDGER_TEXT_ENTRY_NOTE, k_cyrillic_note, 0);
    return lgfx_send(&g_store, LEDGER_PUT_TEXT, &part, sizeof part) == 1;
}

static bool seed_counts_and_refusals(void) {
    ledger_count_t noted = lgfx_count(NIGHT, 0, true);
    uint8_t owner[TEXTPARTS_OWNER_BYTES];
    if (lgfx_add_cash(&g_store, LEDGER_IN, 0, NIGHT) != 0) return false;
    if (lgfx_record_cash(&g_store, NIGHT - 1, 100, true) != 0) return false;
    if (lgfx_void(&g_store, 2, 0) != 0) return false;
    noted.counted_cents = 103000;
    noted.note_len = 9;
    if (lgfx_record(&g_store, &noted) != 2) return false;
    lgfx_owner_id(owner, 2);
    if (lgfx_send_note(&g_store, owner, LEDGER_TEXT_COUNT_NOTE, "recounted") != 1) return false;
    if (lgfx_record_cash(&g_store, NIGHT, 103000, false) != 3) return false;
    return lgfx_void(&g_store, 3, LEDGER_FLAG_BEFORE_COUNT) == 2;
}

static bool seed_history(void) {
    lgfx_reset(&g_store);
    lgfx_log_reset();
    return seed_imports() && seed_live() && seed_counts_and_refusals();
}

static void t_a_mixed_history_replays_into_zeroed_slices_byte_for_byte(ctest_t *t) {
    CHECK(t, seed_history());
    CHECK(t, g_store.ledger.n_rejected >= 3);
    CHECK(t, g_store.ledger.n_counts == 3 && g_store.ledger.n_voids == 2);
    CHECK(t, !ledger_note_complete(&g_store.texts, 7));
    CHECK(t, lgfx_str_is(ledger_note(&g_store.texts, 2), k_cyrillic_note));
    lgfx_replay(&g_replayed);
    CHECK_EQ_MEM(t, &g_replayed.ledger, sizeof g_replayed.ledger, &g_store.ledger, sizeof g_store.ledger);
    CHECK_EQ_MEM(t, &g_replayed.texts, sizeof g_replayed.texts, &g_store.texts, sizeof g_store.texts);
}

static void t_every_fact_applied_twice_in_a_row_equals_once(ctest_t *t) {
    size_t slot;
    CHECK(t, seed_history());
    lgfx_reset(&g_replayed);
    for (slot = 0; slot < lgfx_log_size(); slot++) {
        const ev_t *fact = lgfx_log_at(slot);
        ledger_fold(&g_replayed.ledger, fact);
        ledger_texts_fold(&g_replayed.texts, fact);
        if (fact->h.type == LEDGER_REJECTED) continue;
        ledger_fold(&g_replayed.ledger, fact);
        ledger_texts_fold(&g_replayed.texts, fact);
    }
    CHECK_EQ_MEM(t, &g_replayed.ledger, sizeof g_replayed.ledger, &g_store.ledger, sizeof g_store.ledger);
    CHECK_EQ_MEM(t, &g_replayed.texts, sizeof g_replayed.texts, &g_store.texts, sizeof g_store.texts);
}

static void t_the_whole_log_folded_again_changes_only_the_rejection_count(ctest_t *t) {
    size_t slot, rejections = 0;
    CHECK(t, seed_history());
    lgfx_replay(&g_replayed);
    for (slot = 0; slot < lgfx_log_size(); slot++) {
        const ev_t *fact = lgfx_log_at(slot);
        if (fact->h.type == LEDGER_REJECTED) rejections++;
        ledger_fold(&g_replayed.ledger, fact);
        ledger_texts_fold(&g_replayed.texts, fact);
    }
    CHECK_EQ_U64(t, g_replayed.ledger.n_rejected, g_store.ledger.n_rejected + rejections);
    g_replayed.ledger.n_rejected = g_store.ledger.n_rejected;
    CHECK_EQ_MEM(t, &g_replayed.ledger, sizeof g_replayed.ledger, &g_store.ledger, sizeof g_store.ledger);
    CHECK_EQ_MEM(t, &g_replayed.texts, sizeof g_replayed.texts, &g_store.texts, sizeof g_store.texts);
}

CTEST_SUITE("ledger_replay",
    {"a_mixed_history_replays_into_zeroed_slices_byte_for_byte",
     t_a_mixed_history_replays_into_zeroed_slices_byte_for_byte},
    {"every_fact_applied_twice_in_a_row_equals_once", t_every_fact_applied_twice_in_a_row_equals_once},
    {"the_whole_log_folded_again_changes_only_the_rejection_count",
     t_the_whole_log_folded_again_changes_only_the_rejection_count})
