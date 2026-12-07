#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ledger/tests/ledger_bench.h"

enum { NIGHT = BENCH_NIGHT };

static void t_an_added_entry_answers_changed_with_its_id(ctest_t *test) {
    bench_entry entry = bench_cash(LEDGER_SHARED_IN, 2500, NIGHT);
    money_answered_cash_write answered;
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 100, NIGHT), 1);
    CHECK_EQ_U64(test, bench_void_entry(1, 0), 1);
    entry.add.replaces = 1;
    CHECK_EQ_I64(test, bench_send_entry(&entry), EVTEST_OK);
    CHECK_EQ_U64(test, ledger_bench_outputs(), 2);
    answered = ledger_bench_answered();
    CHECK_EQ_U64(test, answered.outcome, MONEY_WRITE_CHANGED);
    CHECK_EQ_U64(test, answered.subject, 2);
    CHECK_EQ_U64(test, answered.replaces, 1);
    CHECK_EQ_I64(test, answered.night, NIGHT);
    CHECK_EQ_I64(test, answered.counted_cents, 0);
    CHECK_EQ_U64(test, answered.reason, 0);
    CHECK_EQ_U64(test, answered.text_bytes, 0);
    CHECK_EQ_U64(test, bench_added_at(0).replaces, 1);
}

static void t_a_refused_add_answers_refused_with_its_reason(ctest_t *test) {
    bench_entry entry = bench_cash(LEDGER_SHARED_IN, 2500, NIGHT);
    money_answered_cash_write answered;
    money_ledger_rejected rejected;
    CHECK(test, bench_open());
    entry.add.replaces = 4;
    CHECK_EQ_U64(test, bench_entry_refusal(&entry), LEDGER_REASON_UNKNOWN);
    rejected = ledger_bench_rejected();
    CHECK_EQ_U64(test, rejected.subject, 4);
    CHECK_EQ_I64(test, rejected.night, NIGHT);
    CHECK_EQ_U64(test, rejected.command, MONEY_LEDGER_COMMAND_ADD_ENTRY);
    answered = ledger_bench_answered();
    CHECK_EQ_U64(test, answered.outcome, MONEY_WRITE_REFUSED);
    CHECK_EQ_U64(test, answered.subject, 0);
    CHECK_EQ_U64(test, answered.replaces, 4);
    CHECK_EQ_I64(test, answered.night, NIGHT);
}

static void t_a_void_answers_with_the_entry_and_no_night(ctest_t *test) {
    money_answered_cash_write answered;
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 100, NIGHT), 1);
    CHECK_EQ_U64(test, bench_void_entry(1, 0), 1);
    CHECK_EQ_U64(test, ledger_bench_outputs(), 2);
    CHECK_EQ_U64(test, bench_voided().entry, 1);
    CHECK_EQ_U64(test, bench_voided().voided_by, BENCH_PERSON);
    answered = ledger_bench_answered();
    CHECK_EQ_U64(test, answered.subject, 1);
    CHECK_EQ_I64(test, answered.night, 0);
    CHECK_EQ_U64(test, bench_void_entry(1, 0), 0);
    CHECK_EQ_U64(test, ledger_bench_rejected().subject, 1);
    CHECK_EQ_U64(test, ledger_bench_rejected().command, MONEY_LEDGER_COMMAND_VOID_ENTRY);
    CHECK_EQ_U64(test, ledger_bench_answered().subject, 1);
    CHECK_EQ_U64(test, ledger_bench_answered().reason, LEDGER_REASON_ALREADY_VOIDED);
}

static void t_a_settling_count_answers_after_its_correction(ctest_t *test) {
    money_answered_cash_write answered;
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 1000, NIGHT), 1);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, 1200, true), 1);
    CHECK_EQ_U64(test, ledger_bench_outputs(), 3);
    CHECK_EQ_U64(test, ledger_bench_kind(0), MONEY_LEDGER_COUNT_RECORDED);
    CHECK_EQ_U64(test, ledger_bench_kind(1), MONEY_LEDGER_ENTRY_ADDED);
    CHECK_EQ_U64(test, bench_counted().correction_entry, 2);
    CHECK_EQ_I64(test, bench_counted().book_cents, 1000);
    CHECK_EQ_U64(test, bench_added_at(1).entry, 2);
    CHECK_EQ_U64(test, bench_added_at(1).flags, LEDGER_SHARED_FLAG_FROM_COUNT);
    CHECK_EQ_I64(test, bench_added_at(1).amount_cents, 200);
    answered = ledger_bench_answered();
    CHECK_EQ_U64(test, answered.subject, 1);
    CHECK_EQ_I64(test, answered.counted_cents, 1200);
    CHECK_EQ_U64(test, answered.flags, LEDGER_SHARED_COUNT_SETTLE);
    CHECK(test, bench_caused_by_the_request());
}

static void t_the_answer_copies_the_call_whole(ctest_t *test) {
    bench_entry entry = bench_cash(LEDGER_SHARED_IN, 2500, NIGHT);
    money_answered_cash_write answered;
    CHECK(test, bench_open());
    entry.add.call.ticket.conn = UINT64_MAX;
    entry.add.call.starts = 0x0102030405060708u;
    entry.add.call.args_bytes = CALL_ARGS_MAX;
    entry.add.call.address.system = CALL_SYSTEM_MAX;
    entry.add.call.address.slot = CALL_SLOT_MAX;
    CHECK_EQ_U64(test, bench_add(&entry), 1);
    answered = ledger_bench_answered();
    CHECK_EQ_MEM(test, &answered.call, sizeof answered.call, &entry.add.call, sizeof entry.add.call);
    entry.add.amount_cents = 0;
    CHECK_EQ_U64(test, bench_entry_refusal(&entry), LEDGER_REASON_BAD_AMOUNT);
    answered = ledger_bench_answered();
    CHECK_EQ_MEM(test, &answered.call, sizeof answered.call, &entry.add.call, sizeof entry.add.call);
}

static void t_every_request_ends_with_exactly_one_answer(ctest_t *test) {
    bench_void voiding = bench_voiding(9, "missing");
    bench_count count = bench_counting(NIGHT, -1, false);
    uint32_t answers = 0;
    CHECK(test, bench_open());
    CHECK_EQ_I64(test, bench_send_void(&voiding), EVTEST_OK);
    for (uint32_t index = 0; index < ledger_bench_outputs(); index++) answers += ledger_bench_kind(index) == MONEY_ANSWERED_CASH_WRITE;
    CHECK_EQ_I64(test, bench_send_count(&count), EVTEST_OK);
    for (uint32_t index = 0; index < ledger_bench_outputs(); index++) answers += ledger_bench_kind(index) == MONEY_ANSWERED_CASH_WRITE;
    CHECK_EQ_U64(test, ledger_bench_kind(ledger_bench_outputs() - 1u), MONEY_ANSWERED_CASH_WRITE);
    CHECK_EQ_U64(test, answers, 2);
    CHECK(test, bench_caused_by_the_request());
}

static void expect_dropped(ctest_t *test, const bench_entry *entry) {
    CHECK_EQ_I64(test, bench_send_entry(entry), EVTEST_OK);
    CHECK_EQ_U64(test, ledger_bench_outputs(), 0);
}

static void t_a_call_outside_its_ranges_is_dropped_without_an_answer(ctest_t *test) {
    bench_entry entry = bench_cash(LEDGER_SHARED_IN, 2500, NIGHT);
    CHECK(test, bench_open());
    entry.add.call.ticket.tool = CALL_TOOL_MAX + 1;
    expect_dropped(test, &entry);
    entry = bench_cash(LEDGER_SHARED_IN, 2500, NIGHT);
    entry.add.call.ticket.caller = 0;
    expect_dropped(test, &entry);
    entry = bench_cash(LEDGER_SHARED_IN, 2500, NIGHT);
    entry.add.call.address.system = 0;
    expect_dropped(test, &entry);
    entry.add.call.address.system = CALL_SYSTEM_MAX + 1;
    expect_dropped(test, &entry);
    entry = bench_cash(LEDGER_SHARED_IN, 2500, NIGHT);
    entry.add.call.address.slot = CALL_SLOT_MAX + 1;
    expect_dropped(test, &entry);
    CHECK_EQ_U64(test, bench_ledger()->n_rejected, 0);
}

CTEST_SUITE("ledger_answer",
    {"an_added_entry_answers_changed_with_its_id", t_an_added_entry_answers_changed_with_its_id},
    {"a_refused_add_answers_refused_with_its_reason", t_a_refused_add_answers_refused_with_its_reason},
    {"a_void_answers_with_the_entry_and_no_night", t_a_void_answers_with_the_entry_and_no_night},
    {"a_settling_count_answers_after_its_correction", t_a_settling_count_answers_after_its_correction},
    {"the_answer_copies_the_call_whole", t_the_answer_copies_the_call_whole},
    {"every_request_ends_with_exactly_one_answer", t_every_request_ends_with_exactly_one_answer},
    {"a_call_outside_its_ranges_is_dropped_without_an_answer", t_a_call_outside_its_ranges_is_dropped_without_an_answer})
