#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/ledger/tests/lgfx.h"

enum { NIGHT = LGFX_NIGHT };

static lgfx_store_t g_store;

typedef void (*count_mutate_fn)(ledger_count_t *count);
typedef void (*void_mutate_fn)(ledger_void_t *voiding);

static uint8_t count_refusal(const ledger_count_t *count) {
    return lgfx_refusal(&g_store, LEDGER_RECORD_COUNT, count, sizeof *count);
}

static uint8_t cash_count_refusal(int32_t night, int32_t counted_cents, bool settle) {
    ledger_count_t count = lgfx_count(night, counted_cents, settle);
    return count_refusal(&count);
}

static uint8_t void_refusal(const ledger_void_t *voiding) {
    return lgfx_refusal(&g_store, LEDGER_VOID_ENTRY, voiding, sizeof *voiding);
}

static uint8_t reason_refusal(uint32_t entry, const char *reason) {
    ledger_void_t voiding = lgfx_voiding(entry, reason);
    return void_refusal(&voiding);
}

static void set_count_id(ledger_count_t *count) { count->count = 1; }
static void set_book(ledger_count_t *count) { count->book_cents = 5; }
static void set_key(ledger_count_t *count) { count->import_key = 1; }
static void set_correction(ledger_count_t *count) { count->correction_entry = 1; }
static void set_reserved(ledger_count_t *count) { count->reserved = 1; }
static void set_reserved2(ledger_count_t *count) { count->reserved2[5] = 1; }
static void set_provisional(ledger_count_t *count) { count->flags |= LEDGER_COUNT_PROVISIONAL; }
static void set_imported(ledger_count_t *count) { count->flags |= LEDGER_COUNT_IMPORTED; }
static void set_unknown_flag(ledger_count_t *count) { count->flags |= 16; }
static void set_no_person(ledger_count_t *count) { count->recorded_by = 0; }
static void set_no_time(ledger_count_t *count) { count->counted_utc = 0; }
static void set_long_note(ledger_count_t *count) { count->note_len = LEDGER_NOTE_MAX + 1; }
static void set_pieces_without_flag(ledger_count_t *count) { count->pieces[2] = 1; }
static void set_coins_without_flag(ledger_count_t *count) { count->coins_cents = 10; }

static const count_mutate_fn k_bad_counts[] = {
    set_count_id,  set_book,       set_key,          set_correction, set_reserved,
    set_reserved2, set_provisional, set_imported,    set_unknown_flag, set_no_person,
    set_no_time,   set_long_note,  set_pieces_without_flag, set_coins_without_flag,
};

static void set_void_entry(ledger_void_t *voiding) { voiding->entry = 0; }
static void set_void_person(ledger_void_t *voiding) { voiding->voided_by = 0; }
static void set_void_time(ledger_void_t *voiding) { voiding->voided_utc = 0; }
static void set_void_number(ledger_void_t *voiding) { voiding->number = 1; }
static void set_void_flag(ledger_void_t *voiding) { voiding->flags = LEDGER_FLAG_PROVISIONAL; }
static void set_no_reason(ledger_void_t *voiding) { voiding->reason_len = 0; }
static void set_long_reason(ledger_void_t *voiding) { voiding->reason_len = LEDGER_REASON_MAX + 1; }
static void set_reason_tail(ledger_void_t *voiding) { voiding->reason[40] = 'x'; }
static void set_reason_tab(ledger_void_t *voiding) { voiding->reason[2] = '\t'; }
static void set_reason_nul(ledger_void_t *voiding) { voiding->reason[1] = 0; }

static const void_mutate_fn k_bad_voids[] = {
    set_void_entry, set_void_person, set_void_time,   set_void_number, set_void_flag,
    set_no_reason,  set_long_reason, set_reason_tail, set_reason_tab,  set_reason_nul,
};

static ledger_count_t with_pieces(int32_t night, int32_t counted_cents, int32_t coins_cents) {
    ledger_count_t count = lgfx_count(night, counted_cents, true);
    count.flags |= LEDGER_COUNT_HAS_PIECES;
    count.pieces[2] = 4;
    count.pieces[3] = 20;
    count.pieces[4] = 21;
    count.pieces[5] = 2;
    count.pieces[6] = 1;
    count.coins_cents = coins_cents;
    return count;
}

static void t_a_count_records_the_book_balance_and_books_a_shortfall_out(ctest_t *t) {
    ledger_count_t pieces = with_pieces(NIGHT, 184930, 430), counted;
    ledger_entry_t correction;
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 185380, NIGHT), 1);
    CHECK_EQ_U64(t, lgfx_record(&g_store, &pieces), 1);
    counted = lgfx_counted(lgfx_fact(0));
    correction = lgfx_added(lgfx_fact(1));
    CHECK_EQ_I64(t, counted.book_cents, 185380);
    CHECK_EQ_U64(t, counted.correction_entry, 2);
    CHECK_EQ_U64(t, counted.flags, LEDGER_COUNT_HAS_PIECES | LEDGER_COUNT_SETTLE);
    CHECK_EQ_U64(t, correction.entry, 2);
    CHECK_EQ_U64(t, correction.direction, LEDGER_OUT);
    CHECK_EQ_I64(t, correction.amount_cents, 450);
    CHECK_EQ_U64(t, correction.kind, LEDGER_KIND_CORRECTION);
    CHECK_EQ_U64(t, correction.category, LEDGER_CATEGORY_COUNT_RECONCILIATION);
    CHECK_EQ_U64(t, correction.flags, LEDGER_FLAG_FROM_COUNT);
    CHECK_EQ_U64(t, correction.recorded_by, LGFX_PERSON);
    CHECK_EQ_I64(t, correction.recorded_utc, counted.counted_utc);
    CHECK_EQ_U64(t, correction.counterparty[0], 0);
    CHECK_EQ_U64(t, ledger_corrected_count(&g_store.ledger, 2), 1);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), 184930);
}

static void t_a_surplus_is_booked_in_and_an_exact_count_books_nothing(ctest_t *t) {
    ledger_count_t exact = lgfx_count(NIGHT, 123500, true);
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 121600, NIGHT), 1);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, 123500, true), 1);
    CHECK_EQ_U64(t, lgfx_added(lgfx_fact(1)).direction, LEDGER_IN);
    CHECK_EQ_I64(t, lgfx_added(lgfx_fact(1)).amount_cents, 1900);
    CHECK_EQ_U64(t, lgfx_send(&g_store, LEDGER_RECORD_COUNT, &exact, sizeof exact), 1);
    CHECK_EQ_U64(t, lgfx_counted(lgfx_fact(0)).correction_entry, 0);
    CHECK_EQ_U64(t, g_store.ledger.n_entries, 2);
}

static void t_a_count_without_settle_leaves_the_book(ctest_t *t) {
    ledger_count_t count = lgfx_count(NIGHT, 900, false);
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 1000, NIGHT), 1);
    CHECK_EQ_U64(t, lgfx_send(&g_store, LEDGER_RECORD_COUNT, &count, sizeof count), 1);
    CHECK_EQ_U64(t, lgfx_counted(lgfx_fact(0)).correction_entry, 0);
    CHECK_EQ_I64(t, lgfx_counted(lgfx_fact(0)).book_cents, 1000);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), 1000);
}

static void t_every_bad_count_field_is_refused_bad_field(ctest_t *t) {
    size_t slot;
    lgfx_reset(&g_store);
    for (slot = 0; slot < sizeof k_bad_counts / sizeof k_bad_counts[0]; slot++) {
        ledger_count_t count = lgfx_count(NIGHT, 1000, true);
        k_bad_counts[slot](&count);
        CHECK_EQ_U64(t, count_refusal(&count), LEDGER_REJECT_BAD_FIELD);
    }
    CHECK_EQ_U64(t, g_store.ledger.n_counts, 0);
}

static void t_count_nights_and_amounts_are_checked(ctest_t *t) {
    ledger_count_t ahead = lgfx_count(NIGHT + 1, 1000, false);
    lgfx_reset(&g_store);
    ahead.counted_utc = lgfx_time(NIGHT);
    CHECK_EQ_U64(t, cash_count_refusal(LEDGER_NIGHT_MIN - 1, 0, false), LEDGER_REJECT_BAD_NIGHT);
    CHECK_EQ_U64(t, cash_count_refusal(LEDGER_NIGHT_MAX + 1, 0, false), LEDGER_REJECT_BAD_NIGHT);
    CHECK_EQ_U64(t, count_refusal(&ahead), LEDGER_REJECT_BAD_NIGHT);
    CHECK_EQ_U64(t, cash_count_refusal(NIGHT, -1, false), LEDGER_REJECT_BAD_AMOUNT);
    CHECK_EQ_U64(t, cash_count_refusal(NIGHT, LEDGER_COUNT_MAX_CENTS + 1, false), LEDGER_REJECT_BAD_AMOUNT);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, LEDGER_COUNT_MAX_CENTS, false), 1);
}

static void t_pieces_and_coins_must_sum_to_the_counted_cash(ctest_t *t) {
    ledger_count_t count = with_pieces(NIGHT, 184930, 430);
    lgfx_reset(&g_store);
    count.counted_cents = 184931;
    CHECK_EQ_U64(t, count_refusal(&count), LEDGER_REJECT_BAD_AMOUNT);
    count = with_pieces(NIGHT, 184930, 430);
    count.pieces[0] = LEDGER_PIECES_MAX + 1;
    CHECK_EQ_U64(t, count_refusal(&count), LEDGER_REJECT_BAD_AMOUNT);
    count = with_pieces(NIGHT, 184070, -430);
    CHECK_EQ_U64(t, count_refusal(&count), LEDGER_REJECT_BAD_AMOUNT);
    count = with_pieces(NIGHT, 184500, 0);
    count.flags = LEDGER_COUNT_HAS_PIECES;
    CHECK_EQ_U64(t, lgfx_record(&g_store, &count), 1);
    CHECK_EQ_U64(t, ledger_count(&g_store.ledger, 1)->pieces[3], 20);
}

static void t_a_difference_above_one_entry_cannot_be_settled(ctest_t *t) {
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, cash_count_refusal(NIGHT, LEDGER_ENTRY_MAX_CENTS + 1, true), LEDGER_REJECT_BAD_AMOUNT);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, LEDGER_ENTRY_MAX_CENTS + 1, false), 1);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, LEDGER_ENTRY_MAX_CENTS, true), 2);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), LEDGER_ENTRY_MAX_CENTS);
}

static void t_count_checks_run_in_order(ctest_t *t) {
    ledger_count_t count = lgfx_count(LEDGER_NIGHT_MAX + 1, -1, true);
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 1000, NIGHT + 2), 1);
    count.reserved = 1;
    CHECK_EQ_U64(t, count_refusal(&count), LEDGER_REJECT_BAD_FIELD);
    count.reserved = 0;
    CHECK_EQ_U64(t, count_refusal(&count), LEDGER_REJECT_BAD_NIGHT);
    count.night = NIGHT;
    CHECK_EQ_U64(t, count_refusal(&count), LEDGER_REJECT_BAD_AMOUNT);
    count.counted_cents = LEDGER_COUNT_MAX_CENTS;
    CHECK_EQ_U64(t, count_refusal(&count), LEDGER_REJECT_COUNT_NOT_LAST);
    count.night = NIGHT + 2;
    count.counted_utc = lgfx_time(NIGHT + 2);
    CHECK_EQ_U64(t, count_refusal(&count), LEDGER_REJECT_BAD_AMOUNT);
}

static void t_every_bad_void_field_is_refused_bad_field(ctest_t *t) {
    size_t slot;
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 1000, NIGHT), 1);
    for (slot = 0; slot < sizeof k_bad_voids / sizeof k_bad_voids[0]; slot++) {
        ledger_void_t voiding = lgfx_voiding(1, "wrong amount");
        k_bad_voids[slot](&voiding);
        CHECK_EQ_U64(t, void_refusal(&voiding), LEDGER_REJECT_BAD_FIELD);
    }
    CHECK_EQ_U64(t, g_store.ledger.n_voids, 0);
}

static void t_a_void_needs_a_known_entry_not_voided_yet(ctest_t *t) {
    ledger_rejected_t rejected;
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 1000, NIGHT), 1);
    CHECK_EQ_U64(t, reason_refusal(2, "typo"), LEDGER_REJECT_UNKNOWN);
    rejected = lgfx_rejected(lgfx_fact(0));
    CHECK_EQ_U64(t, rejected.id, 2);
    CHECK_EQ_I64(t, rejected.night, 0);
    CHECK_EQ_U64(t, rejected.command, LEDGER_VOID_ENTRY);
    CHECK_EQ_U64(t, lgfx_void(&g_store, 1, 0), 1);
    CHECK_EQ_U64(t, reason_refusal(1, "typo"), LEDGER_REJECT_ALREADY_VOIDED);
    CHECK_EQ_U64(t, g_store.ledger.n_voids, 1);
}

static void t_a_void_keeps_the_entry_and_takes_it_out_of_the_balance(ctest_t *t) {
    const ledger_void_record_t *record;
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 10000, NIGHT), 1);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_OUT, 6000, NIGHT), 2);
    CHECK_EQ_U64(t, lgfx_void(&g_store, 2, 0), 1);
    CHECK_EQ_U64(t, lgfx_voided(lgfx_fact(0)).number, 1);
    CHECK_EQ_U64(t, g_store.ledger.n_entries, 2);
    CHECK_EQ_I64(t, ledger_entry(&g_store.ledger, 2)->amount_cents, 6000);
    CHECK(t, (ledger_entry(&g_store.ledger, 2)->flags & LEDGER_FLAG_VOIDED) != 0);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), 10000);
    record = ledger_void(&g_store.ledger, 2);
    CHECK(t, record != NULL);
    CHECK_EQ_U64(t, record->voided_by, LGFX_OTHER_PERSON);
    CHECK_EQ_I64(t, record->voided_utc, lgfx_time(NIGHT + 1));
    CHECK(t, lgfx_str_is(ledger_void_reason(&g_store.ledger, &g_store.texts, 2), "wrong amount"));
    CHECK(t, ledger_void(&g_store.ledger, 1) == NULL);
    CHECK_EQ_STR(t, lgfx_order(&g_store.ledger), "e1 e2");
}

CTEST_SUITE("ledger_count",
    {"a_count_records_the_book_balance_and_books_a_shortfall_out",
     t_a_count_records_the_book_balance_and_books_a_shortfall_out},
    {"a_surplus_is_booked_in_and_an_exact_count_books_nothing",
     t_a_surplus_is_booked_in_and_an_exact_count_books_nothing},
    {"a_count_without_settle_leaves_the_book", t_a_count_without_settle_leaves_the_book},
    {"every_bad_count_field_is_refused_bad_field", t_every_bad_count_field_is_refused_bad_field},
    {"count_nights_and_amounts_are_checked", t_count_nights_and_amounts_are_checked},
    {"pieces_and_coins_must_sum_to_the_counted_cash", t_pieces_and_coins_must_sum_to_the_counted_cash},
    {"a_difference_above_one_entry_cannot_be_settled", t_a_difference_above_one_entry_cannot_be_settled},
    {"count_checks_run_in_order", t_count_checks_run_in_order},
    {"every_bad_void_field_is_refused_bad_field", t_every_bad_void_field_is_refused_bad_field},
    {"a_void_needs_a_known_entry_not_voided_yet", t_a_void_needs_a_known_entry_not_voided_yet},
    {"a_void_keeps_the_entry_and_takes_it_out_of_the_balance",
     t_a_void_keeps_the_entry_and_takes_it_out_of_the_balance})
