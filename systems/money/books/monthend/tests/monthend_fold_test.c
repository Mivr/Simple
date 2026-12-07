#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthend/tests/monthend_world.h"

static monthend_months before;

static int32_t october(void) {
    return world_month("2026-10");
}

static void remember(void) {
    memcpy(&before, bench_months(), sizeof before);
}

static bool only_one_more_rejected(void) {
    before.n_rejected++;
    return memcmp(&before, bench_months(), sizeof before) == 0;
}

static bool fold_mark(const world_mark *mark) {
    books_monthend_marked fact = world_marked(mark);
    return monthend_bench_fold(BOOKS_MONTHEND_MARKED, &fact, sizeof fact, mark->seconds);
}

static bool fold_close(const world_close *closing) {
    return monthend_bench_fold(BOOKS_MONTHEND_CLOSED, &closing->fact, sizeof closing->fact, closing->seconds);
}

static bool fold_reopen(const world_reopen *reopen) {
    books_monthend_reopened fact = {.month_day = reopen->request.month_day,
                                    .person = reopen->request.call.ticket.person};
    memcpy(fact.note, reopen->request.reason, sizeof fact.note);
    return monthend_bench_fold(BOOKS_MONTHEND_REOPENED, &fact, sizeof fact, reopen->seconds);
}

static bool fold_class(const world_class *entry) {
    books_monthend_class_set fact = {.supplier_class = entry->request.supplier_class,
                                     .person = entry->request.call.ticket.person};
    memcpy(fact.eik, entry->request.eik, sizeof fact.eik);
    return monthend_bench_fold(BOOKS_MONTHEND_CLASS_SET, &fact, sizeof fact, entry->seconds);
}

static bool fold_three(const world_mark *mark, const world_class *entry, const world_close *closing) {
    return fold_mark(mark) && fold_class(entry) && fold_close(closing);
}

static void t_each_fact_folded_twice_gives_the_same_bytes(ctest_t *test) {
    world_mark mark = world_waiver(october(), BOOKS_ITEM_CASH, 0, "Counted twice");
    world_close closing = world_closing(october());
    world_reopen reopen = world_reopening(october(), "Late invoice");
    world_class entry = world_class_of(world_eik_short, BOOKS_CLASS_RENT);
    CHECK(test, monthend_bench_open());
    CHECK(test, fold_three(&mark, &entry, &closing));
    remember();
    CHECK(test, fold_three(&mark, &entry, &closing));
    CHECK(test, memcmp(&before, bench_months(), sizeof before) == 0);
    CHECK(test, fold_reopen(&reopen));
    remember();
    CHECK(test, fold_reopen(&reopen));
    CHECK(test, memcmp(&before, bench_months(), sizeof before) == 0);
    CHECK_EQ_U64(test, monthend_month_of(bench_months(), october())->closes, 1);
    CHECK_EQ_U64(test, monthend_month_of(bench_months(), october())->reopens, 1);
    CHECK_EQ_U64(test, bench_months()->n_rejected, 0);
}

static void t_a_second_close_with_other_figures_is_counted_and_ignored(ctest_t *test) {
    world_close closing = world_closing(october());
    CHECK(test, monthend_bench_open());
    CHECK(test, fold_close(&closing));
    remember();
    closing.fact.figures.bank_net_cents += 1;
    CHECK(test, fold_close(&closing));
    CHECK(test, only_one_more_rejected());
}

static void t_a_reopen_of_an_open_or_unknown_month_is_counted_and_ignored(ctest_t *test) {
    world_reopen reopen = world_reopening(october(), "Nothing to reopen");
    world_close closing = world_closing(october());
    CHECK(test, monthend_bench_open());
    remember();
    CHECK(test, fold_reopen(&reopen));
    CHECK(test, only_one_more_rejected());
    CHECK(test, fold_close(&closing) && fold_reopen(&reopen));
    remember();
    reopen.seconds += WORLD_DAY_S;
    CHECK(test, fold_reopen(&reopen));
    CHECK(test, only_one_more_rejected());
}

static bool fold_two_bad_marks(void) {
    world_mark withdraw = world_confirm(october(), BOOKS_ITEM_CASH, BOOKS_MARK_WITHDRAW, NULL);
    world_mark nobody = world_waiver(october(), BOOKS_ITEM_CASH, 0, "No person");
    nobody.request.call.ticket.person = 0;
    return fold_mark(&withdraw) && fold_mark(&nobody);
}

static bool fold_a_class_and_a_bad_close(void) {
    world_class entry = world_class_of("301122331", BOOKS_CLASS_RENT);
    world_close closing = world_closing(october());
    closing.fact.month_day += 1;
    return fold_class(&entry) && fold_close(&closing);
}

static bool fold_a_close_of_no_time(void) {
    world_close unknown = world_closing(october());
    unknown.seconds = 0;
    return fold_close(&unknown);
}

static void t_a_withdraw_of_nothing_or_a_malformed_fact_is_counted(ctest_t *test) {
    CHECK(test, monthend_bench_open());
    remember();
    CHECK(test, fold_two_bad_marks() && fold_a_class_and_a_bad_close());
    CHECK(test, fold_a_close_of_no_time());
    before.n_rejected += 4;
    CHECK(test, only_one_more_rejected());
}

static void t_rejected_facts_are_counted_and_other_events_ignored(ctest_t *test) {
    books_monthend_rejected rejected = monthend_rejected_of(BOOKS_REQUEST_MONTHEND_CONFIRM, october(), 1, 0);
    world_mark command = world_waiver(october(), BOOKS_ITEM_CASH, 0, "A command, not a fact");
    CHECK(test, monthend_bench_open());
    CHECK(test, monthend_bench_fold(BOOKS_MONTHEND_REJECTED, &rejected, sizeof rejected, 1));
    CHECK(test, monthend_bench_fold(BOOKS_MONTHEND_REJECTED, &rejected, sizeof rejected, 1));
    CHECK_EQ_U64(test, bench_months()->n_rejected, 2);
    remember();
    (void)monthend_bench_fold(BOOKS_MONTHEND_CONFIRM, &command.request, sizeof command.request, command.seconds);
    CHECK(test, memcmp(&before, bench_months(), sizeof before) == 0);
}

static void t_a_class_removal_of_an_unknown_eik_leaves_the_slice(ctest_t *test) {
    world_class entry = world_class_of(world_eik_other, BOOKS_CLASS_NONE);
    CHECK(test, monthend_bench_open());
    remember();
    CHECK(test, fold_class(&entry));
    CHECK(test, memcmp(&before, bench_months(), sizeof before) == 0);
}

static void t_a_fold_stores_the_head_time_in_seconds(ctest_t *test) {
    world_mark mark = world_waiver(october(), BOOKS_ITEM_CASH, 0, "Timed");
    world_close closing = world_closing(october());
    CHECK(test, monthend_bench_open());
    CHECK(test, fold_mark(&mark) && fold_close(&closing));
    CHECK_EQ_I64(test, bench_months()->marks[0].decided_utc, mark.seconds);
    CHECK_EQ_I64(test, monthend_month_of(bench_months(), october())->closed_utc, closing.seconds);
}

CTEST_SUITE("monthend_fold",
    {"each_fact_folded_twice_gives_the_same_bytes", t_each_fact_folded_twice_gives_the_same_bytes},
    {"a_second_close_with_other_figures_is_counted_and_ignored",
     t_a_second_close_with_other_figures_is_counted_and_ignored},
    {"a_reopen_of_an_open_or_unknown_month_is_counted_and_ignored",
     t_a_reopen_of_an_open_or_unknown_month_is_counted_and_ignored},
    {"a_withdraw_of_nothing_or_a_malformed_fact_is_counted",
     t_a_withdraw_of_nothing_or_a_malformed_fact_is_counted},
    {"rejected_facts_are_counted_and_other_events_ignored", t_rejected_facts_are_counted_and_other_events_ignored},
    {"a_class_removal_of_an_unknown_eik_leaves_the_slice", t_a_class_removal_of_an_unknown_eik_leaves_the_slice},
    {"a_fold_stores_the_head_time_in_seconds", t_a_fold_stores_the_head_time_in_seconds})
