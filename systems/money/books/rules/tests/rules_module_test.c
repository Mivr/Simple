#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/rules/tests/rules_bench.h"

static books_suggest bank_main_request(void) {
    rules_range range = rules_world_month("2026-11-01", 1, BOOKS_FROM_BANK);
    return rules_bench_request(&range, 0);
}

static void t_suggest_answers_the_tally_of_the_range(ctest_t *test) {
    books_suggest request = bank_main_request();
    books_answered answered;
    CHECK(test, world_old_month());
    CHECK(test, rules_bench_open());
    CHECK_EQ_U64(test, bench_suggest(&request), EVTEST_OK);
    answered = rules_bench_answer();
    CHECK_EQ_U64(test, answered.outcome, BOOKS_OUTCOME_READ);
    CHECK_EQ_U64(test, answered.count, 13);
    CHECK_EQ_U64(test, answered.item, 4);
    CHECK_EQ_I64(test, answered.from_day, rules_world_day("2026-11-01"));
    CHECK_EQ_I64(test, answered.to_day, rules_world_day("2026-11-30"));
    CHECK_EQ_I64(test, answered.month_day, rules_world_day("2026-11-01"));
    CHECK_EQ_U64(test, answered.account, 1);
    CHECK_EQ_U64(test, answered.source, BOOKS_FROM_BANK);
    CHECK(test, memcmp(&answered.call, &request.call, sizeof request.call) == 0);
}

static void t_the_answer_is_the_only_output(ctest_t *test) {
    books_suggest request = bank_main_request();
    CHECK(test, world_old_month());
    CHECK(test, rules_bench_open());
    CHECK_EQ_U64(test, bench_suggest(&request), EVTEST_OK);
    CHECK_EQ_U64(test, rules_bench_outputs(), 1);
    CHECK_EQ_U64(test, rules_bench_kind(0), BOOKS_ANSWERED_MATCH);
}

static void t_the_kit_and_the_direct_call_agree(ctest_t *test) {
    rules_range cash = rules_world_month("2026-11-01", 0, BOOKS_FROM_CASH);
    books_suggest request = rules_bench_request(&cash, 3);
    books_answered direct;
    books_answered kit;
    CHECK(test, world_old_month());
    CHECK(test, rules_bench_open());
    CHECK_EQ_U64(test, bench_suggest(&request), EVTEST_OK);
    kit = rules_bench_answer();
    CHECK(test, rules_bench_direct(&request, 5, &direct));
    CHECK(test, memcmp(&kit, &direct, sizeof kit) == 0);
    CHECK_EQ_U64(test, direct.count, 5);
    CHECK_EQ_U64(test, direct.item, 2);
    CHECK_EQ_U64(test, direct.offset, 3);
}

static void t_a_request_with_a_bad_call_is_dropped(ctest_t *test) {
    books_suggest request = bank_main_request();
    books_answered answered;
    CHECK(test, world_old_month());
    request.call.ticket.reserved = 1;
    CHECK(test, !rules_bench_direct(&request, 5, &answered));
    request = bank_main_request();
    request.call.address.slot = 0;
    CHECK(test, !rules_bench_direct(&request, 5, &answered));
    request = bank_main_request();
    request.call.ticket.caller = 0;
    CHECK(test, !rules_bench_direct(&request, 5, &answered));
    request = bank_main_request();
    request.reserved = 1;
    CHECK(test, !rules_bench_direct(&request, 5, &answered));
    request = bank_main_request();
    CHECK(test, rules_bench_direct(&request, 5, &answered));
}

static void t_a_missing_read_answers_broken(ctest_t *test) {
    books_suggest request = bank_main_request();
    books_answered answered;
    CHECK(test, world_old_month());
    for (uint32_t reads = 0; reads < 5; reads++) {
        CHECK(test, rules_bench_direct(&request, reads, &answered));
        CHECK_EQ_U64(test, answered.outcome, BOOKS_OUTCOME_BROKEN);
        CHECK_EQ_U64(test, answered.count, 0);
        CHECK_EQ_I64(test, answered.from_day, 0);
        CHECK(test, memcmp(&answered.call, &request.call, sizeof request.call) == 0);
    }
}

static void t_fields_outside_their_ranges_are_answered_as_zero(ctest_t *test) {
    books_suggest request = bank_main_request();
    books_answered answered;
    CHECK(test, world_old_month());
    request.from_day = -1;
    request.to_day = BOOKS_DAY_MAX + 1;
    request.account = BOOKS_ACCOUNTS_MAX + 1;
    request.source = BOOKS_FROM_CASH + 1;
    request.month_given = 2;
    CHECK(test, rules_bench_direct(&request, 5, &answered));
    CHECK_EQ_U64(test, answered.outcome, BOOKS_OUTCOME_READ);
    CHECK_EQ_I64(test, answered.from_day, 0);
    CHECK_EQ_I64(test, answered.to_day, 0);
    CHECK_EQ_U64(test, answered.account, 0);
    CHECK_EQ_U64(test, answered.source, 0);
    CHECK_EQ_U64(test, answered.month_given, 0);
    CHECK_EQ_I64(test, answered.month_day, 0);
    CHECK_EQ_U64(test, answered.count, 0);
}

static void t_an_empty_world_answers_no_items(ctest_t *test) {
    books_suggest request = bank_main_request();
    books_answered answered;
    rules_world_reset();
    CHECK(test, rules_bench_direct(&request, 5, &answered));
    CHECK_EQ_U64(test, answered.outcome, BOOKS_OUTCOME_READ);
    CHECK_EQ_U64(test, answered.count, 0);
    CHECK_EQ_U64(test, answered.item, 0);
}

static void t_the_descriptor_reads_five_selectors_and_holds_none(ctest_t *test) {
    static const char *const names[] = {"books.book", "books.matches", "money.ledger_shared", "money.invoices",
                                        "money.bank"};
    CHECK_EQ_STR(test, rules_module.name, "books.rules");
    CHECK_EQ_U64(test, rules_module.state_bytes, 0);
    CHECK_EQ_U64(test, rules_module.selector_count, 0);
    CHECK_EQ_U64(test, rules_module.handler_count, 1);
    CHECK_EQ_U64(test, rules_module.handlers[0].kind, BOOKS_SUGGEST);
    CHECK_EQ_U64(test, rules_module.read_count, 5);
    for (uint32_t read = 0; read < 5 && read < rules_module.read_count; read++) {
        CHECK_EQ_STR(test, rules_module.reads[read].selector, names[read]);
    }
}

CTEST_SUITE("rules_module", {"suggest_answers_the_tally_of_the_range", t_suggest_answers_the_tally_of_the_range},
            {"the_answer_is_the_only_output", t_the_answer_is_the_only_output},
            {"the_kit_and_the_direct_call_agree", t_the_kit_and_the_direct_call_agree},
            {"a_request_with_a_bad_call_is_dropped", t_a_request_with_a_bad_call_is_dropped},
            {"a_missing_read_answers_broken", t_a_missing_read_answers_broken},
            {"fields_outside_their_ranges_are_answered_as_zero", t_fields_outside_their_ranges_are_answered_as_zero},
            {"an_empty_world_answers_no_items", t_an_empty_world_answers_no_items},
            {"the_descriptor_reads_five_selectors_and_holds_none",
             t_the_descriptor_reads_five_selectors_and_holds_none})
