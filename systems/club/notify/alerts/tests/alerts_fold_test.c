#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/notify/alerts/tests/nfx.h"

static nfx_store_t g_store;
static nfx_store_t g_before;
static nfx_store_t g_expected;

static ev_t opened_fact(uint16_t kind, uint32_t number) {
    notify_opened_t opened;
    memset(&opened, 0, sizeof opened);
    opened.raised_utc = NFX_NOW;
    opened.amount_cents = 2350;
    nfx_subject(opened.subject, number);
    memcpy(opened.title, "Card income above receipts", 26);
    opened.night = NFX_NIGHT;
    opened.kind = kind;
    return nfx_ev(NOTIFY_OPENED, &opened, sizeof opened);
}

static ev_t done_fact(uint32_t notification, uint16_t note_len) {
    notify_done_t done = nfx_done(notification, note_len);
    return nfx_ev(NOTIFY_DONE, &done, sizeof done);
}

static ev_t note_fact(uint32_t notification, const char *text, size_t part) {
    textparts_part_t made = nfx_part(notification, text, part);
    return nfx_ev(NOTIFY_NOTE_SET, &made, sizeof made);
}

static void fold(const ev_t *fact) {
    nfx_fold(&g_store, fact);
}

static bool only_ignored_grew(uint32_t records_ignored, uint32_t notes_ignored) {
    g_expected = g_before;
    g_expected.records.n_ignored += records_ignored;
    g_expected.notes.n_ignored += notes_ignored;
    return memcmp(&g_expected, &g_store, sizeof g_expected) == 0;
}

static void t_opened_numbers_records_in_log_order(ctest_t *t) {
    ev_t first = opened_fact(NOTIFY_KIND_CARD_GAP, 5);
    ev_t second = opened_fact(NOTIFY_KIND_CARD_GAP, 6);
    nfx_reset(&g_store);
    fold(&second);
    fold(&first);
    CHECK_EQ_U64(t, g_store.records.n_records, 2);
    CHECK_EQ_U64(t, g_store.records.n_open, 2);
    CHECK_EQ_U64(t, notify_get(&g_store.records, 1)->subject[0], 6);
    CHECK_EQ_U64(t, notify_get(&g_store.records, 2)->subject[0], 5);
    CHECK_EQ_I64(t, notify_get(&g_store.records, 2)->amount_cents, 2350);
    CHECK_EQ_U64(t, notify_get(&g_store.records, 2)->reserved, 0);
    CHECK(t, nfx_str_is(notify_title(notify_get(&g_store.records, 1)), "Card income above receipts"));
}

static void t_a_duplicated_opened_is_ignored_by_the_index(ctest_t *t) {
    ev_t fact = opened_fact(NOTIFY_KIND_CARD_GAP, 5);
    nfx_reset(&g_store);
    fold(&fact);
    g_before = g_store;
    fold(&fact);
    CHECK(t, only_ignored_grew(1, 0));
    CHECK_EQ_U64(t, g_store.records.n_ignored, 1);
}

static void t_an_opened_with_a_reserved_value_or_wrong_version_is_ignored(ctest_t *t) {
    ev_t fact = opened_fact(NOTIFY_KIND_CARD_GAP, 5);
    nfx_reset(&g_store);
    fact.p.b[offsetof(notify_opened_t, reserved)] = 1;
    g_before = g_store;
    fold(&fact);
    CHECK(t, only_ignored_grew(1, 0));
    fact = opened_fact(NOTIFY_KIND_CARD_GAP, 5);
    fact.h.ver = NOTIFY_TYPE_VERSION + 1;
    fold(&fact);
    CHECK(t, only_ignored_grew(2, 0));
}

static void t_done_marks_the_record_and_lowers_the_open_count(ctest_t *t) {
    ev_t opened = opened_fact(NOTIFY_KIND_CARD_GAP, 5);
    ev_t done = done_fact(1, 0);
    const notify_record_t *record;
    nfx_reset(&g_store);
    fold(&opened);
    fold(&done);
    record = notify_get(&g_store.records, 1);
    CHECK_EQ_U64(t, record->state, NOTIFY_STATE_DONE);
    CHECK_EQ_U64(t, record->done_by, NFX_PERSON);
    CHECK_EQ_I64(t, record->done_utc, NFX_NOW + 3600);
    CHECK_EQ_U64(t, g_store.records.n_open, 0);
    CHECK_EQ_U64(t, g_store.records.n_records, 1);
    g_before = g_store;
    fold(&done);
    CHECK(t, only_ignored_grew(1, 0));
}

static void t_done_for_no_record_is_ignored(ctest_t *t) {
    ev_t opened = opened_fact(NOTIFY_KIND_CARD_GAP, 5);
    ev_t zero = done_fact(0, 0);
    ev_t above = done_fact(2, 0);
    nfx_reset(&g_store);
    fold(&opened);
    g_before = g_store;
    fold(&zero);
    fold(&above);
    CHECK(t, only_ignored_grew(2, 0));
}

static void t_rejected_is_counted_and_unknown_types_change_nothing(ctest_t *t) {
    notify_rejected_t rejected = {1, NOTIFY_MARK_DONE, NOTIFY_REJECT_UNKNOWN, 0};
    ev_t fact = nfx_ev(NOTIFY_REJECTED, &rejected, sizeof rejected);
    ev_t foreign = fact;
    nfx_reset(&g_store);
    fold(&fact);
    fold(&fact);
    CHECK_EQ_U64(t, g_store.records.n_rejected, 2);
    foreign.h.type = NOTIFY_RAISE;
    g_before = g_store;
    notify_fold(&g_store.records, &foreign);
    notify_notes_fold(&g_store.notes, &foreign);
    notify_fold(NULL, &fact);
    notify_fold(&g_store.records, NULL);
    notify_notes_fold(NULL, &fact);
    notify_notes_fold(&g_store.notes, NULL);
    CHECK(t, only_ignored_grew(0, 0));
}

static void fold_opened(uint32_t number) {
    ev_t fact = opened_fact(NOTIFY_KIND_CARD_GAP, number);
    fold(&fact);
}

static void fold_done(uint32_t notification, uint16_t note_len) {
    ev_t fact = done_fact(notification, note_len);
    fold(&fact);
}

static void t_done_with_a_note_reserves_pool_bytes_in_order(ctest_t *t) {
    nfx_reset(&g_store);
    fold_opened(1);
    fold_opened(2);
    fold_opened(3);
    fold_done(1, 0);
    CHECK_EQ_U64(t, g_store.notes.used, 0);
    CHECK_EQ_U64(t, g_store.notes.refs[0].assigned, 0);
    fold_done(2, 40);
    fold_done(3, 7);
    CHECK_EQ_U64(t, g_store.notes.used, 47);
    CHECK_EQ_U64(t, g_store.notes.refs[1].at, 0);
    CHECK_EQ_U64(t, g_store.notes.refs[1].note_len, 40);
    CHECK_EQ_U64(t, g_store.notes.refs[1].assigned, 1);
    CHECK_EQ_U64(t, g_store.notes.refs[2].at, 40);
    CHECK_EQ_U64(t, notify_note_room(&g_store.notes), NOTIFY_NOTE_POOL - 47);
}

static void t_a_note_reservation_that_cannot_be_kept_is_ignored(ctest_t *t) {
    ev_t done = done_fact(1, 10);
    ev_t zero = done_fact(0, 10);
    ev_t above = done_fact(NOTIFY_CAP + 1, 10);
    ev_t huge = done_fact(2, 10);
    nfx_reset(&g_store);
    notify_notes_fold(&g_store.notes, &done);
    g_before = g_store;
    notify_notes_fold(&g_store.notes, &done);
    notify_notes_fold(&g_store.notes, &zero);
    notify_notes_fold(&g_store.notes, &above);
    g_store.notes.used = NOTIFY_NOTE_POOL - 9;
    g_before.notes.used = NOTIFY_NOTE_POOL - 9;
    notify_notes_fold(&g_store.notes, &huge);
    CHECK(t, only_ignored_grew(0, 4));
}

static void t_note_parts_fill_the_reserved_bytes(ctest_t *t) {
    const char *note = nfx_cyrillic(30);
    ev_t done = done_fact(1, 60);
    ev_t part_zero = note_fact(1, note, 0);
    ev_t part_one = note_fact(1, note, 1);
    nfx_reset(&g_store);
    notify_notes_fold(&g_store.notes, &done);
    notify_notes_fold(&g_store.notes, &part_zero);
    notify_notes_fold(&g_store.notes, &part_zero);
    CHECK_EQ_U64(t, g_store.notes.n_ignored, 0);
    notify_notes_fold(&g_store.notes, &part_one);
    CHECK(t, nfx_str_is(notify_note(&g_store.notes, 1), note));
    g_before = g_store;
    notify_notes_fold(&g_store.notes, &part_one);
    notify_notes_fold(&g_store.notes, &part_zero);
    CHECK(t, only_ignored_grew(0, 2));
}

static void fold_note(uint32_t notification, const char *text, bool clear_owner, bool wrong_version) {
    ev_t fact = note_fact(notification, text, 0);
    if (clear_owner) memset(fact.p.b, 0, TEXTPARTS_OWNER_BYTES);
    if (wrong_version) fact.h.ver = NOTIFY_TYPE_VERSION + 1;
    notify_notes_fold(&g_store.notes, &fact);
}

static void t_a_note_part_without_a_reservation_is_ignored(ctest_t *t) {
    ev_t done = done_fact(4, 3);
    nfx_reset(&g_store);
    notify_notes_fold(&g_store.notes, &done);
    g_before = g_store;
    fold_note(3, "checked", false, false);
    fold_note(NOTIFY_CAP + 1, "checked", false, false);
    fold_note(3, "checked", true, false);
    fold_note(4, "checked", false, false);
    fold_note(4, "abc", false, true);
    CHECK(t, only_ignored_grew(0, 5));
}

CTEST_SUITE("alerts_fold",
    {"opened_numbers_records_in_log_order", t_opened_numbers_records_in_log_order},
    {"a_duplicated_opened_is_ignored_by_the_index", t_a_duplicated_opened_is_ignored_by_the_index},
    {"an_opened_with_a_reserved_value_or_wrong_version_is_ignored",
     t_an_opened_with_a_reserved_value_or_wrong_version_is_ignored},
    {"done_marks_the_record_and_lowers_the_open_count", t_done_marks_the_record_and_lowers_the_open_count},
    {"done_for_no_record_is_ignored", t_done_for_no_record_is_ignored},
    {"rejected_is_counted_and_unknown_types_change_nothing", t_rejected_is_counted_and_unknown_types_change_nothing},
    {"done_with_a_note_reserves_pool_bytes_in_order", t_done_with_a_note_reserves_pool_bytes_in_order},
    {"a_note_reservation_that_cannot_be_kept_is_ignored", t_a_note_reservation_that_cannot_be_kept_is_ignored},
    {"note_parts_fill_the_reserved_bytes", t_note_parts_fill_the_reserved_bytes},
    {"a_note_part_without_a_reservation_is_ignored", t_a_note_part_without_a_reservation_is_ignored})
