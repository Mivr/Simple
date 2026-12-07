#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ledger/tests/ledger_bench.h"

enum { NIGHT = BENCH_NIGHT, TILL_CENTS = 48250 };

static const char pos_cash[] = "POS cash";
static const char till_note[] =
    "Cash of 37 POS receipts of night 2026-12-03, refunds subtracted, tips recorded at the POS included.";

static bench_record output;

static bench_entry till_booking(int32_t night) {
    bench_entry entry = bench_typed(LEDGER_SHARED_IN, LEDGER_SHARED_KIND_INCOME, LEDGER_SHARED_CATEGORY_OPERATIONS,
                                    TILL_CENTS);
    entry.add.call = ledger_bench_call(MONEY_TOOL_BOOK_TILL_CASH);
    entry.add.night = night;
    entry.add.till = LEDGER_SHARED_TILL_BOTH;
    entry.counterparty = pos_cash;
    entry.note = till_note;
    return entry;
}

static bool tail_is(const bench_record *record, const char *first, const char *second) {
    size_t fixed = sizeof(money_ledger_entry_added);
    size_t first_bytes = strlen(first);
    size_t second_bytes = strlen(second);
    if (record->length != fixed + first_bytes + second_bytes) return false;
    if (memcmp(record->bytes + fixed, first, first_bytes) != 0) return false;
    return memcmp(record->bytes + fixed + first_bytes, second, second_bytes) == 0;
}

static void t_book_till_in_one_request(ctest_t *test) {
    bench_entry entry = till_booking(NIGHT);
    money_answered_cash_write answered;
    CHECK(test, bench_open());
    CHECK_EQ_I64(test, bench_send_entry(&entry), EVTEST_OK);
    CHECK_EQ_U64(test, ledger_bench_outputs(), 2);
    CHECK(test, bench_caused_by_the_request());
    CHECK_EQ_U64(test, ledger_bench_kind(0), MONEY_LEDGER_ENTRY_ADDED);
    CHECK(test, bench_output_at(0, &output));
    CHECK(test, tail_is(&output, pos_cash, till_note));
    CHECK_EQ_U64(test, bench_added_at(0).till, LEDGER_SHARED_TILL_BOTH);
    CHECK_EQ_U64(test, bench_added_at(0).text_missing, 0);
    answered = ledger_bench_answered();
    CHECK_EQ_U64(test, answered.outcome, MONEY_WRITE_CHANGED);
    CHECK_EQ_U64(test, answered.subject, 1);
    CHECK_EQ_U64(test, answered.call.ticket.tool, MONEY_TOOL_BOOK_TILL_CASH);
    CHECK_EQ_U64(test, money_ledger_shared_till_entry(bench_ledger(), NIGHT), 1);
    CHECK_EQ_I64(test, money_ledger_shared_till_cash(bench_ledger(), NIGHT), TILL_CENTS);
    CHECK(test, ledger_bench_text_is(money_ledger_shared_counterparty(bench_ledger(), 1), pos_cash));
    CHECK(test, ledger_bench_text_is(money_ledger_shared_note(bench_ledger(), 1), till_note));
    CHECK(test, money_ledger_shared_note_complete(bench_ledger(), 1));
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), TILL_CENTS);
}

static void t_a_till_booking_before_a_count_needs_before_count(ctest_t *test) {
    bench_entry entry = till_booking(NIGHT - 1);
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, 0, false), 1);
    CHECK_EQ_U64(test, bench_entry_refusal(&entry), LEDGER_REASON_BEFORE_COUNT);
    CHECK_EQ_U64(test, money_ledger_shared_till_entry(bench_ledger(), NIGHT - 1), 0);
    entry.add.flags = LEDGER_SHARED_FLAG_BEFORE_COUNT;
    CHECK_EQ_U64(test, bench_add(&entry), 1);
    CHECK_EQ_U64(test, ledger_bench_answered().flags, LEDGER_SHARED_FLAG_BEFORE_COUNT);
    CHECK_EQ_U64(test, money_ledger_shared_till_entry(bench_ledger(), NIGHT - 1), 1);
    CHECK(test, strcmp(bench_order(), "e1 c1") == 0);
}

static void t_a_till_booking_whose_note_does_not_fit_is_refused_whole(ctest_t *test) {
    static money_ledger_shared_ledger preset;
    bench_entry entry = till_booking(NIGHT);
    uint32_t texts = (uint32_t)(sizeof pos_cash - 1u + sizeof till_note - 1u);
    CHECK(test, bench_open());
    bench_fill(&preset, 0, 0);
    preset.pool_used = LEDGER_SHARED_TEXT_POOL - texts + 1u;
    CHECK(test, ledger_bench_preset(&preset));
    CHECK_EQ_U64(test, bench_entry_refusal(&entry), LEDGER_REASON_TEXTS_FULL);
    CHECK_EQ_U64(test, ledger_bench_outputs(), 2);
    CHECK_EQ_U64(test, ledger_bench_kind(0), MONEY_LEDGER_REJECTED);
    CHECK_EQ_U64(test, bench_ledger()->n_entries, 0);
    CHECK_EQ_U64(test, money_ledger_shared_till_entry(bench_ledger(), NIGHT), 0);
    preset.pool_used = LEDGER_SHARED_TEXT_POOL - texts;
    CHECK(test, ledger_bench_preset(&preset));
    CHECK_EQ_U64(test, bench_add(&entry), 1);
    CHECK_EQ_U64(test, bench_ledger()->pool_used, LEDGER_SHARED_TEXT_POOL);
    CHECK(test, ledger_bench_text_is(money_ledger_shared_note(bench_ledger(), 1), till_note));
}

static void t_a_second_till_booking_of_a_night_is_kept_apart(ctest_t *test) {
    bench_entry entry = till_booking(NIGHT);
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, bench_add(&entry), 1);
    CHECK_EQ_U64(test, bench_void_entry(1, 0), 1);
    CHECK_EQ_U64(test, money_ledger_shared_till_entry(bench_ledger(), NIGHT), 0);
    entry.add.replaces = 1;
    CHECK_EQ_U64(test, bench_add(&entry), 2);
    CHECK_EQ_U64(test, ledger_bench_answered().replaces, 1);
    CHECK_EQ_U64(test, money_ledger_shared_till_entry(bench_ledger(), NIGHT), 2);
    CHECK_EQ_I64(test, money_ledger_shared_till_cash(bench_ledger(), NIGHT), TILL_CENTS);
}

CTEST_SUITE("ledger_till",
    {"book_till_in_one_request", t_book_till_in_one_request},
    {"a_till_booking_before_a_count_needs_before_count", t_a_till_booking_before_a_count_needs_before_count},
    {"a_till_booking_whose_note_does_not_fit_is_refused_whole",
     t_a_till_booking_whose_note_does_not_fit_is_refused_whole},
    {"a_second_till_booking_of_a_night_is_kept_apart", t_a_second_till_booking_of_a_night_is_kept_apart})
