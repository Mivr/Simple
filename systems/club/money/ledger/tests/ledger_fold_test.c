#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/ledger/tests/lgfx.h"

enum { NIGHT = LGFX_NIGHT };

static lgfx_store_t g_store, g_once;

static void fold_fact(uint16_t type, const void *payload, size_t bytes) {
    ev_t fact = lgfx_ev(type, payload, bytes);
    lgfx_fold(&g_store, &fact);
}

static void fold_entry(uint32_t number, uint8_t direction, int32_t amount_cents) {
    ledger_entry_t entry = lgfx_entry(direction, amount_cents, NIGHT);
    entry.entry = number;
    fold_fact(LEDGER_ENTRY_ADDED, &entry, sizeof entry);
}

static void fold_void(uint32_t entry, uint16_t number) {
    ledger_void_t voiding = lgfx_voiding(entry, "typo");
    voiding.number = number;
    fold_fact(LEDGER_ENTRY_VOIDED, &voiding, sizeof voiding);
}

static void fold_count(uint32_t number, int32_t counted_cents, uint16_t note_len) {
    ledger_count_t count = lgfx_count(NIGHT, counted_cents, false);
    count.count = number;
    count.note_len = note_len;
    fold_fact(LEDGER_COUNT_RECORDED, &count, sizeof count);
}

static bool twice_equals_once(uint16_t type, const void *payload, size_t bytes) {
    fold_fact(type, payload, bytes);
    g_once = g_store;
    fold_fact(type, payload, bytes);
    return memcmp(&g_once, &g_store, sizeof g_store) == 0;
}

static void t_an_added_entry_is_appended_and_applied_twice_equals_once(ctest_t *t) {
    ledger_entry_t entry = lgfx_entry(LEDGER_IN, 2500, NIGHT);
    lgfx_reset(&g_store);
    entry.entry = 1;
    CHECK(t, twice_equals_once(LEDGER_ENTRY_ADDED, &entry, sizeof entry));
    CHECK_EQ_U64(t, g_store.ledger.n_entries, 1);
    CHECK_EQ_U64(t, g_store.ledger.order[0], 0);
    CHECK_EQ_I64(t, ledger_entry(&g_store.ledger, 1)->amount_cents, 2500);
    CHECK_EQ_U64(t, ledger_entry(&g_store.ledger, 1)->recorded_by, LGFX_PERSON);
    CHECK_EQ_U64(t, g_store.ledger.n_rejected, 0);
    CHECK(t, lgfx_str_is(ledger_counterparty(&g_store.texts, 1), "Lemon Stall"));
    CHECK_EQ_U64(t, g_store.texts.used, strlen("Lemon Stall"));
}

static void t_an_entry_id_gap_or_a_malformed_entry_is_counted_not_applied(ctest_t *t) {
    ledger_entry_t entry = lgfx_entry(LEDGER_IN, 2500, NIGHT);
    lgfx_reset(&g_store);
    fold_entry(2, LEDGER_IN, 100);
    CHECK_EQ_U64(t, g_store.ledger.n_entries, 0);
    CHECK_EQ_U64(t, g_store.ledger.n_rejected, 1);
    fold_entry(0, LEDGER_IN, 100);
    CHECK_EQ_U64(t, g_store.ledger.n_rejected, 1);
    entry.entry = 1;
    entry.till = LEDGER_TILL_DOOR;
    entry.kind = LEDGER_KIND_EXPENSE;
    fold_fact(LEDGER_ENTRY_ADDED, &entry, sizeof entry);
    CHECK_EQ_U64(t, g_store.ledger.n_entries, 0);
    CHECK_EQ_U64(t, g_store.ledger.n_rejected, 2);
}

static void t_an_entry_into_a_full_table_is_counted_not_applied(ctest_t *t) {
    uint32_t number;
    lgfx_reset(&g_store);
    for (number = 1; number <= LEDGER_ENTRIES_CAP; number++) fold_entry(number, LEDGER_IN, 1);
    CHECK_EQ_U64(t, g_store.ledger.n_entries, LEDGER_ENTRIES_CAP);
    fold_entry(LEDGER_ENTRIES_CAP + 1u, LEDGER_IN, 1);
    CHECK_EQ_U64(t, g_store.ledger.n_entries, LEDGER_ENTRIES_CAP);
    CHECK_EQ_U64(t, g_store.ledger.n_rejected, 1);
    CHECK_EQ_U64(t, g_store.texts.n_refused, 1);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), LEDGER_ENTRIES_CAP);
}

static void t_a_void_marks_its_entry_and_applied_twice_equals_once(ctest_t *t) {
    ledger_void_t voiding = lgfx_voiding(1, "typo");
    lgfx_reset(&g_store);
    fold_entry(1, LEDGER_IN, 100);
    voiding.number = 1;
    CHECK(t, twice_equals_once(LEDGER_ENTRY_VOIDED, &voiding, sizeof voiding));
    CHECK_EQ_U64(t, g_store.ledger.n_voids, 1);
    CHECK(t, (ledger_entry(&g_store.ledger, 1)->flags & LEDGER_FLAG_VOIDED) != 0);
    CHECK(t, lgfx_str_is(ledger_void_reason(&g_store.ledger, &g_store.texts, 1), "typo"));
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), 0);
}

static void t_a_void_with_a_gap_or_for_a_bad_entry_is_counted(ctest_t *t) {
    lgfx_reset(&g_store);
    fold_entry(1, LEDGER_IN, 100);
    fold_void(1, 2);
    fold_void(2, 1);
    CHECK_EQ_U64(t, g_store.ledger.n_voids, 0);
    CHECK_EQ_U64(t, g_store.ledger.n_rejected, 2);
    fold_void(1, 1);
    fold_void(1, 2);
    CHECK_EQ_U64(t, g_store.ledger.n_voids, 1);
    CHECK_EQ_U64(t, g_store.ledger.n_rejected, 3);
    fold_void(1, 0);
    CHECK_EQ_U64(t, g_store.ledger.n_rejected, 3);
}

static void t_a_replacement_sets_replaced_by_once(ctest_t *t) {
    ledger_entry_t entry = lgfx_entry(LEDGER_OUT, 700, NIGHT);
    lgfx_reset(&g_store);
    fold_entry(1, LEDGER_OUT, 600);
    fold_void(1, 1);
    entry.entry = 2;
    entry.replaces = 1;
    fold_fact(LEDGER_ENTRY_ADDED, &entry, sizeof entry);
    CHECK_EQ_U64(t, ledger_void(&g_store.ledger, 1)->replaced_by, 2);
    entry.entry = 3;
    fold_fact(LEDGER_ENTRY_ADDED, &entry, sizeof entry);
    CHECK_EQ_U64(t, ledger_void(&g_store.ledger, 1)->replaced_by, 2);
    CHECK_EQ_U64(t, g_store.ledger.n_entries, 3);
}

static void t_a_count_is_appended_and_applied_twice_equals_once(ctest_t *t) {
    ledger_count_t count = lgfx_count(NIGHT, 900, false);
    lgfx_reset(&g_store);
    fold_entry(1, LEDGER_IN, 1000);
    count.count = 1;
    count.book_cents = 1000;
    count.note_len = 40;
    CHECK(t, twice_equals_once(LEDGER_COUNT_RECORDED, &count, sizeof count));
    CHECK_EQ_U64(t, g_store.ledger.n_counts, 1);
    CHECK_EQ_STR(t, lgfx_order(&g_store.ledger), "e1 c1");
    CHECK_EQ_U64(t, g_store.texts.counts[0].note_len, 40);
    CHECK_EQ_U64(t, g_store.texts.used, strlen("Lemon Stall") + 40);
    fold_count(3, 900, 0);
    fold_count(2, -1, 0);
    CHECK_EQ_U64(t, g_store.ledger.n_counts, 1);
    CHECK_EQ_U64(t, g_store.ledger.n_rejected, 2);
}

static void t_a_rejection_is_counted_and_the_counter_saturates(ctest_t *t) {
    ledger_rejected_t rejected;
    lgfx_reset(&g_store);
    memset(&rejected, 0, sizeof rejected);
    rejected.reason = LEDGER_REJECT_BAD_FIELD;
    fold_fact(LEDGER_REJECTED, &rejected, sizeof rejected);
    CHECK_EQ_U64(t, g_store.ledger.n_rejected, 1);
    g_store.ledger.n_rejected = UINT32_MAX;
    fold_fact(LEDGER_REJECTED, &rejected, sizeof rejected);
    CHECK_EQ_U64(t, g_store.ledger.n_rejected, UINT32_MAX);
}

static void t_other_types_versions_and_null_change_nothing(ctest_t *t) {
    ledger_entry_t entry = lgfx_entry(LEDGER_IN, 100, NIGHT);
    ev_t fact;
    lgfx_reset(&g_store);
    entry.entry = 1;
    fact = lgfx_ev(LEDGER_ENTRY_ADDED, &entry, sizeof entry);
    fact.h.ver = 2;
    g_once = g_store;
    lgfx_fold(&g_store, &fact);
    fact = lgfx_ev(LEDGER_ADD_ENTRY, &entry, sizeof entry);
    lgfx_fold(&g_store, &fact);
    ledger_fold(NULL, &fact);
    ledger_fold(&g_store.ledger, NULL);
    ledger_texts_fold(NULL, &fact);
    ledger_texts_fold(&g_store.texts, NULL);
    CHECK_EQ_MEM(t, &g_store, sizeof g_store, &g_once, sizeof g_once);
}

static void t_the_text_fold_reserves_once_and_refuses_what_has_no_room(ctest_t *t) {
    ledger_entry_t entry = lgfx_entry(LEDGER_IN, 100, NIGHT);
    lgfx_reset(&g_store);
    entry.entry = 1;
    entry.note_len = 30;
    fold_fact(LEDGER_ENTRY_ADDED, &entry, sizeof entry);
    fold_fact(LEDGER_ENTRY_ADDED, &entry, sizeof entry);
    CHECK_EQ_U64(t, g_store.texts.used, strlen("Lemon Stall") + 30);
    CHECK_EQ_U64(t, g_store.texts.entries[0].note_len, 30);
    CHECK_EQ_U64(t, g_store.texts.entries[0].counterparty_len, strlen("Lemon Stall"));
    g_store.texts.used = LEDGER_TEXT_POOL - 5;
    entry.entry = 2;
    fold_fact(LEDGER_ENTRY_ADDED, &entry, sizeof entry);
    CHECK_EQ_U64(t, g_store.texts.n_refused, 1);
    CHECK_EQ_U64(t, g_store.texts.entries[1].assigned, 0);
    fold_void(1, 1);
    CHECK_EQ_U64(t, g_store.texts.voids[0].assigned, 1);
    CHECK_EQ_U64(t, g_store.texts.used, LEDGER_TEXT_POOL - 1);
    fold_count(1, 100, 2);
    CHECK_EQ_U64(t, g_store.texts.n_refused, 2);
}

static void fold_noted_entry(uint32_t number, size_t note_len) {
    ledger_entry_t entry = lgfx_entry(LEDGER_IN, 100, NIGHT);
    entry.entry = number;
    entry.note_len = (uint16_t)note_len;
    fold_fact(LEDGER_ENTRY_ADDED, &entry, sizeof entry);
}

static void fold_part(uint32_t number, const char *text, size_t slot) {
    uint8_t owner[TEXTPARTS_OWNER_BYTES];
    textparts_part_t part;
    lgfx_owner_id(owner, number);
    part = lgfx_part(owner, LEDGER_TEXT_ENTRY_NOTE, text, slot);
    fold_fact(LEDGER_TEXT_SET, &part, sizeof part);
}

static bool part_twice_equals_once(uint32_t number, const char *text, size_t slot) {
    fold_part(number, text, slot);
    g_once = g_store;
    fold_part(number, text, slot);
    return memcmp(&g_once, &g_store, sizeof g_store) == 0;
}

static void t_the_text_fold_applies_parts_once_and_refuses_strays(ctest_t *t) {
    static const char note[] = "a note that is long enough to fill one part of text..";
    static const char longer[] = "a note that is long enough to need two parts of text, x";
    lgfx_reset(&g_store);
    fold_noted_entry(1, strlen(longer));
    fold_part(1, longer, 1);
    CHECK_EQ_U64(t, g_store.texts.n_refused, 1);
    CHECK(t, part_twice_equals_once(1, longer, 0));
    CHECK(t, !ledger_note_complete(&g_store.texts, 1));
    CHECK(t, part_twice_equals_once(1, longer, 1));
    CHECK(t, lgfx_str_is(ledger_note(&g_store.texts, 1), longer));
    fold_part(1, note, 0);
    CHECK_EQ_U64(t, g_store.texts.n_refused, 2);
    CHECK(t, lgfx_str_is(ledger_note(&g_store.texts, 1), longer));
    fold_part(2, note, 0);
    CHECK_EQ_U64(t, g_store.texts.n_refused, 3);
}

CTEST_SUITE("ledger_fold",
    {"an_added_entry_is_appended_and_applied_twice_equals_once",
     t_an_added_entry_is_appended_and_applied_twice_equals_once},
    {"an_entry_id_gap_or_a_malformed_entry_is_counted_not_applied",
     t_an_entry_id_gap_or_a_malformed_entry_is_counted_not_applied},
    {"an_entry_into_a_full_table_is_counted_not_applied", t_an_entry_into_a_full_table_is_counted_not_applied},
    {"a_void_marks_its_entry_and_applied_twice_equals_once", t_a_void_marks_its_entry_and_applied_twice_equals_once},
    {"a_void_with_a_gap_or_for_a_bad_entry_is_counted", t_a_void_with_a_gap_or_for_a_bad_entry_is_counted},
    {"a_replacement_sets_replaced_by_once", t_a_replacement_sets_replaced_by_once},
    {"a_count_is_appended_and_applied_twice_equals_once", t_a_count_is_appended_and_applied_twice_equals_once},
    {"a_rejection_is_counted_and_the_counter_saturates", t_a_rejection_is_counted_and_the_counter_saturates},
    {"other_types_versions_and_null_change_nothing", t_other_types_versions_and_null_change_nothing},
    {"the_text_fold_reserves_once_and_refuses_what_has_no_room",
     t_the_text_fold_reserves_once_and_refuses_what_has_no_room},
    {"the_text_fold_applies_parts_once_and_refuses_strays", t_the_text_fold_applies_parts_once_and_refuses_strays})
