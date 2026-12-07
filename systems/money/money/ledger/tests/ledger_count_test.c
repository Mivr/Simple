#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ledger/tests/ledger_bench.h"

enum { NIGHT = BENCH_NIGHT, SECONDS = 1000000 };

typedef void (*count_mutate_fn)(bench_count *count);
typedef void (*void_mutate_fn)(bench_void *voiding);

static void set_reserved(bench_count *count) { count->count.reserved[0] = 1; }
static void set_reserved_last(bench_count *count) { count->count.reserved[6] = 1; }
static void set_provisional(bench_count *count) { count->count.flags |= LEDGER_SHARED_COUNT_PROVISIONAL; }
static void set_imported(bench_count *count) { count->count.flags |= LEDGER_SHARED_COUNT_IMPORTED; }
static void set_unknown_flag(bench_count *count) { count->count.flags |= 16; }
static void set_no_person(bench_count *count) { count->count.call.ticket.person = 0; }
static void set_long_note(bench_count *count) { count->note = bench_repeat("n", LEDGER_SHARED_NOTE_MAX + 1u); }
static void set_pieces_without_flag(bench_count *count) { count->count.pieces[2] = 1; }
static void set_coins_without_flag(bench_count *count) { count->count.coins_cents = 10; }

static const count_mutate_fn bad_counts[] = {
    set_reserved,  set_reserved_last, set_provisional,         set_imported,          set_unknown_flag,
    set_no_person, set_long_note,     set_pieces_without_flag, set_coins_without_flag,
};

static void set_void_entry(bench_void *voiding) { voiding->voiding.entry = 0; }
static void set_void_person(bench_void *voiding) { voiding->voiding.call.ticket.person = 0; }
static void set_void_reserved(bench_void *voiding) { voiding->voiding.reserved[1] = 1; }
static void set_void_flag(bench_void *voiding) { voiding->voiding.flags = LEDGER_SHARED_FLAG_PROVISIONAL; }
static void set_no_reason(bench_void *voiding) { voiding->reason = ""; }
static void set_long_reason(bench_void *voiding) { voiding->reason = bench_repeat("r", LEDGER_SHARED_REASON_MAX + 1u); }
static void set_reason_line(bench_void *voiding) { voiding->reason = "wrong\namount"; }
static void set_reason_tab(bench_void *voiding) { voiding->reason = "wr\tong amount"; }
static void set_reason_delete(bench_void *voiding) { voiding->reason = "wrong amount\x7F"; }

static const void_mutate_fn bad_voids[] = {
    set_void_entry, set_void_person, set_void_reserved, set_void_flag,   set_no_reason,
    set_long_reason, set_reason_line, set_reason_tab,   set_reason_delete,
};

static bench_count with_pieces(int32_t night, int32_t counted_cents, int32_t coins_cents) {
    bench_count count = bench_counting(night, counted_cents, true);
    count.count.flags |= LEDGER_SHARED_COUNT_HAS_PIECES;
    count.count.pieces[2] = 4;
    count.count.pieces[3] = 20;
    count.count.pieces[4] = 21;
    count.count.pieces[5] = 2;
    count.count.pieces[6] = 1;
    count.count.coins_cents = coins_cents;
    return count;
}

static void t_a_count_records_the_book_balance_and_books_a_shortfall_out(ctest_t *test) {
    bench_count pieces = with_pieces(NIGHT, 184930, 430);
    money_ledger_count_recorded counted;
    money_ledger_entry_added correction;
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 185380, NIGHT), 1);
    CHECK_EQ_U64(test, bench_record_count(&pieces), 1);
    CHECK_EQ_U64(test, ledger_bench_outputs(), 3);
    counted = bench_counted();
    correction = bench_added_at(1);
    CHECK_EQ_I64(test, counted.book_cents, 185380);
    CHECK_EQ_U64(test, counted.correction_entry, 2);
    CHECK_EQ_U64(test, counted.flags, LEDGER_SHARED_COUNT_HAS_PIECES | LEDGER_SHARED_COUNT_SETTLE);
    CHECK_EQ_U64(test, correction.entry, 2);
    CHECK_EQ_U64(test, correction.direction, LEDGER_SHARED_OUT);
    CHECK_EQ_I64(test, correction.amount_cents, 450);
    CHECK_EQ_U64(test, correction.kind, LEDGER_SHARED_KIND_CORRECTION);
    CHECK_EQ_U64(test, correction.category, LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION);
    CHECK_EQ_U64(test, correction.flags, LEDGER_SHARED_FLAG_FROM_COUNT);
    CHECK_EQ_U64(test, correction.recorded_by, BENCH_PERSON);
    CHECK_EQ_I64(test, money_ledger_shared_entry(bench_ledger(), 2)->recorded_utc,
                 money_ledger_shared_count_of(bench_ledger(), 1)->counted_utc);
    CHECK_EQ_U64(test, correction.counterparty_bytes + correction.note_bytes, 0);
    CHECK_EQ_U64(test, money_ledger_shared_corrected_count(bench_ledger(), 2), 1);
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), 184930);
}

static void t_a_surplus_is_booked_in_and_an_exact_count_books_nothing(ctest_t *test) {
    bench_count exact = bench_counting(NIGHT, 123500, true);
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 121600, NIGHT), 1);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, 123500, true), 1);
    CHECK_EQ_U64(test, bench_added_at(1).direction, LEDGER_SHARED_IN);
    CHECK_EQ_I64(test, bench_added_at(1).amount_cents, 1900);
    CHECK_EQ_U64(test, bench_record_count(&exact), 2);
    CHECK_EQ_U64(test, ledger_bench_outputs(), 2);
    CHECK_EQ_U64(test, bench_counted().correction_entry, 0);
    CHECK_EQ_U64(test, bench_ledger()->n_entries, 2);
}

static void t_a_count_without_settle_leaves_the_book(ctest_t *test) {
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 1000, NIGHT), 1);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, 900, false), 1);
    CHECK_EQ_U64(test, bench_counted().correction_entry, 0);
    CHECK_EQ_I64(test, bench_counted().book_cents, 1000);
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), 1000);
}

static void t_every_bad_count_field_is_refused_bad_field(ctest_t *test) {
    uint32_t total = sizeof bad_counts / sizeof bad_counts[0];
    bench_count timeless = bench_counting(NIGHT, 1000, true);
    CHECK(test, ledger_bench_open_direct());
    for (uint32_t slot = 0; slot < total; slot++) {
        bench_count count = bench_counting(NIGHT, 1000, true);
        bad_counts[slot](&count);
        CHECK_EQ_U64(test, bench_count_refusal(&count), LEDGER_REASON_BAD_FIELD);
    }
    ledger_bench_at(0);
    CHECK_EQ_U64(test, bench_count_refusal(&timeless), LEDGER_REASON_BAD_FIELD);
    CHECK_EQ_U64(test, bench_ledger()->n_counts, 0);
    CHECK_EQ_U64(test, bench_ledger()->n_rejected, total + 1u);
}

static void t_count_nights_and_amounts_are_checked(ctest_t *test) {
    bench_count early = bench_counting(LEDGER_SHARED_NIGHT_MIN - 1, 0, false);
    bench_count late = bench_counting(LEDGER_SHARED_NIGHT_MAX + 1, 0, false);
    bench_count ahead = bench_counting(NIGHT + 1, 1000, false);
    bench_count below = bench_counting(NIGHT, -1, false);
    bench_count above = bench_counting(NIGHT, LEDGER_SHARED_COUNT_MAX_CENTS + 1, false);
    CHECK(test, bench_open());
    ledger_bench_at(bench_time_of(NIGHT));
    CHECK_EQ_U64(test, bench_count_refusal(&early), LEDGER_REASON_BAD_NIGHT);
    CHECK_EQ_U64(test, bench_count_refusal(&late), LEDGER_REASON_BAD_NIGHT);
    CHECK_EQ_U64(test, bench_count_refusal(&ahead), LEDGER_REASON_BAD_NIGHT);
    CHECK_EQ_U64(test, bench_count_refusal(&below), LEDGER_REASON_BAD_AMOUNT);
    CHECK_EQ_U64(test, bench_count_refusal(&above), LEDGER_REASON_BAD_AMOUNT);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, LEDGER_SHARED_COUNT_MAX_CENTS, false), 1);
}

static void t_pieces_and_coins_must_sum_to_the_counted_cash(ctest_t *test) {
    bench_count count = with_pieces(NIGHT, 184930, 430);
    CHECK(test, ledger_bench_open_direct());
    count.count.counted_cents = 184931;
    CHECK_EQ_U64(test, bench_count_refusal(&count), LEDGER_REASON_BAD_AMOUNT);
    count = with_pieces(NIGHT, 184930, 430);
    count.count.pieces[0] = LEDGER_PIECES_MAX + 1;
    CHECK_EQ_U64(test, bench_count_refusal(&count), LEDGER_REASON_BAD_AMOUNT);
    count = with_pieces(NIGHT, 184070, -430);
    CHECK_EQ_U64(test, bench_count_refusal(&count), LEDGER_REASON_BAD_AMOUNT);
    count = with_pieces(NIGHT, 184500, 0);
    count.count.flags = LEDGER_SHARED_COUNT_HAS_PIECES;
    CHECK_EQ_U64(test, bench_record_count(&count), 1);
    CHECK_EQ_U64(test, money_ledger_shared_count_of(bench_ledger(), 1)->pieces[3], 20);
}

static void t_a_difference_above_one_entry_cannot_be_settled(ctest_t *test) {
    bench_count above = bench_counting(NIGHT, LEDGER_SHARED_ENTRY_MAX_CENTS + 1, true);
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, bench_count_refusal(&above), LEDGER_REASON_BAD_AMOUNT);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, LEDGER_SHARED_ENTRY_MAX_CENTS + 1, false), 1);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, LEDGER_SHARED_ENTRY_MAX_CENTS, true), 2);
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), LEDGER_SHARED_ENTRY_MAX_CENTS);
}

static void t_count_checks_run_in_order(ctest_t *test) {
    bench_count count = bench_counting(LEDGER_SHARED_NIGHT_MAX + 1, -1, true);
    CHECK(test, ledger_bench_open_direct());
    ledger_bench_at(bench_time_of(NIGHT + 2));
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 1000, NIGHT + 2), 1);
    ledger_bench_at(bench_time_of(NIGHT));
    count.count.reserved[3] = 1;
    CHECK_EQ_U64(test, bench_count_refusal(&count), LEDGER_REASON_BAD_FIELD);
    count.count.reserved[3] = 0;
    CHECK_EQ_U64(test, bench_count_refusal(&count), LEDGER_REASON_BAD_NIGHT);
    count.count.night = NIGHT;
    CHECK_EQ_U64(test, bench_count_refusal(&count), LEDGER_REASON_BAD_AMOUNT);
    count.count.counted_cents = LEDGER_SHARED_COUNT_MAX_CENTS;
    CHECK_EQ_U64(test, bench_count_refusal(&count), LEDGER_REASON_COUNT_NOT_LAST);
    count.count.night = NIGHT + 2;
    ledger_bench_at(bench_time_of(NIGHT + 2));
    CHECK_EQ_U64(test, bench_count_refusal(&count), LEDGER_REASON_BAD_AMOUNT);
}

static void t_every_bad_void_field_is_refused_bad_field(ctest_t *test) {
    uint32_t total = sizeof bad_voids / sizeof bad_voids[0];
    bench_void timeless = bench_voiding(1, "wrong amount");
    CHECK(test, ledger_bench_open_direct());
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 1000, NIGHT), 1);
    for (uint32_t slot = 0; slot < total; slot++) {
        bench_void voiding = bench_voiding(1, "wrong amount");
        bad_voids[slot](&voiding);
        CHECK_EQ_U64(test, bench_void_refusal(&voiding), LEDGER_REASON_BAD_FIELD);
    }
    ledger_bench_at(-SECONDS);
    CHECK_EQ_U64(test, bench_void_refusal(&timeless), LEDGER_REASON_BAD_FIELD);
    CHECK_EQ_U64(test, bench_ledger()->n_voids, 0);
}

static void t_a_void_needs_a_known_entry_not_voided_yet(ctest_t *test) {
    bench_void unknown = bench_voiding(2, "typo");
    bench_void again = bench_voiding(1, "typo");
    money_ledger_rejected rejected;
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 1000, NIGHT), 1);
    CHECK_EQ_U64(test, bench_void_refusal(&unknown), LEDGER_REASON_UNKNOWN);
    rejected = ledger_bench_rejected();
    CHECK_EQ_U64(test, rejected.subject, 2);
    CHECK_EQ_I64(test, rejected.night, 0);
    CHECK_EQ_U64(test, rejected.command, MONEY_LEDGER_COMMAND_VOID_ENTRY);
    CHECK_EQ_U64(test, ledger_bench_answered().subject, 2);
    CHECK_EQ_U64(test, bench_void_entry(1, 0), 1);
    CHECK_EQ_U64(test, bench_void_refusal(&again), LEDGER_REASON_ALREADY_VOIDED);
    CHECK_EQ_U64(test, bench_ledger()->n_voids, 1);
}

static void t_a_void_keeps_the_entry_and_takes_it_out_of_the_balance(ctest_t *test) {
    bench_void voiding = bench_voiding(2, "wrong amount");
    const money_ledger_shared_void *record;
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 10000, NIGHT), 1);
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_OUT, 6000, NIGHT), 2);
    ledger_bench_person(BENCH_OTHER_PERSON);
    ledger_bench_at(bench_time_of(NIGHT + 1));
    voiding.voiding.call = ledger_bench_call(MONEY_TOOL_VOID_CASH_ENTRY);
    CHECK_EQ_I64(test, bench_send_void(&voiding), EVTEST_OK);
    CHECK_EQ_U64(test, bench_voided().number, 1);
    CHECK_EQ_U64(test, bench_ledger()->n_entries, 2);
    CHECK_EQ_I64(test, money_ledger_shared_entry(bench_ledger(), 2)->amount_cents, 6000);
    CHECK(test, (money_ledger_shared_entry(bench_ledger(), 2)->flags & LEDGER_SHARED_FLAG_VOIDED) != 0);
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), 10000);
    record = money_ledger_shared_void_of(bench_ledger(), 2);
    CHECK(test, record != NULL);
    CHECK_EQ_U64(test, record == NULL ? 0 : record->voided_by, BENCH_OTHER_PERSON);
    CHECK_EQ_I64(test, record == NULL ? 0 : record->voided_utc, bench_time_of(NIGHT + 1) / SECONDS);
    CHECK(test, ledger_bench_text_is(money_ledger_shared_void_reason(bench_ledger(), 2), "wrong amount"));
    CHECK(test, money_ledger_shared_void_of(bench_ledger(), 1) == NULL);
    CHECK_EQ_STR(test, bench_order(), "e1 e2");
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
