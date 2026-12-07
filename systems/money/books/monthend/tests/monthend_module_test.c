#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthend/tests/monthend_world.h"

static void t_the_rows_and_the_selector_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(monthend_mark_row), 72);
    CHECK_EQ_U64(test, sizeof(monthend_month_row), 96);
    CHECK_EQ_U64(test, sizeof(monthend_class_row), 24);
    CHECK_EQ_U64(test, sizeof(monthend_months), 182800);
    CHECK_EQ_U64(test, offsetof(monthend_months, n_months), 182784);
    CHECK_EQ_U64(test, sizeof(monthend_state), 182800);
    CHECK_EQ_U64(test, MONTHEND_MONTHS_CAP, 240);
    CHECK_EQ_U64(test, MONTHEND_MARKS_CAP, 2048);
    CHECK_EQ_U64(test, MONTHEND_CLASSES_CAP, 512);
}

static void t_the_limits_follow_the_catalog(ctest_t *test) {
    CHECK_EQ_U64(test, MONTHEND_NOTE_BYTES, 48);
    CHECK_EQ_U64(test, MONTHEND_REOPEN_NOTE_BYTES, 56);
    CHECK_EQ_U64(test, MONTHEND_EIK_BYTES, 13);
    CHECK_EQ_U64(test, MONTHEND_ITEMS, BOOKS_ITEM_PACKAGE_SENT);
    CHECK_EQ_U64(test, MONTHEND_CLASSES, BOOKS_CLASS_MAX);
    CHECK_EQ_I64(test, BOOKS_DAY_MIN, 10957);
    CHECK_EQ_I64(test, BOOKS_DAY_MAX, 47481);
    CHECK_EQ_U64(test, MONTHEND_UTC_OFFSET_S, 7200);
}

static void t_the_module_wires_into_its_subsystem(ctest_t *test) {
    CHECK(test, monthend_bench_open());
    CHECK(test, bench_months() != NULL);
    CHECK_EQ_U64(test, monthend_months_stored(bench_months()), 0);
}

static void t_the_descriptor_names_what_it_handles_and_reads(ctest_t *test) {
    CHECK_EQ_STR(test, monthend_module.name, "books.monthend");
    CHECK_EQ_U64(test, monthend_module.handler_count, 3);
    CHECK_EQ_U64(test, monthend_module.handlers[0].kind, BOOKS_MONTHEND_CONFIRM);
    CHECK_EQ_U64(test, monthend_module.handlers[1].kind, BOOKS_MONTHEND_SET_SUPPLIER_CLASS);
    CHECK_EQ_U64(test, monthend_module.handlers[2].kind, BOOKS_MONTHEND_REOPEN);
    CHECK_EQ_U64(test, monthend_module.read_count, 1);
    CHECK_EQ_STR(test, monthend_module.reads[0].selector, "books.months");
    CHECK_EQ_U64(test, monthend_module.reads[0].bytes, MONTHEND_MONTHS_BYTES);
    CHECK_EQ_U64(test, monthend_module.state_bytes, sizeof(monthend_state));
}

static void t_the_module_folds_five_facts_into_one_selector(ctest_t *test) {
    const ev_selector *selector = &monthend_module.selectors[0];
    CHECK_EQ_U64(test, monthend_module.selector_count, 1);
    CHECK_EQ_STR(test, selector->name, "books.months");
    CHECK_EQ_U64(test, selector->fold_count, 5);
    CHECK_EQ_U64(test, selector->folds[0].kind, BOOKS_MONTHEND_MARKED);
    CHECK_EQ_U64(test, selector->folds[1].kind, BOOKS_MONTHEND_CLOSED);
    CHECK_EQ_U64(test, selector->folds[2].kind, BOOKS_MONTHEND_REOPENED);
    CHECK_EQ_U64(test, selector->folds[3].kind, BOOKS_MONTHEND_CLASS_SET);
    CHECK_EQ_U64(test, selector->folds[4].kind, BOOKS_MONTHEND_REJECTED);
}

static void t_each_handler_emits_its_fact_a_rejection_and_one_answer(ctest_t *test) {
    static const uint16_t facts[] = {BOOKS_MONTHEND_MARKED, BOOKS_MONTHEND_CLASS_SET, BOOKS_MONTHEND_REOPENED};
    static const uint16_t answers[] = {BOOKS_ANSWERED_STATUS, BOOKS_ANSWERED_PNL, BOOKS_ANSWERED_STATUS};
    for (uint32_t index = 0; index < 3u; index++) {
        const ev_handler *handler = &monthend_module.handlers[index];
        CHECK_EQ_U64(test, handler->emit_count, 3);
        for (uint32_t emit = 0; emit < handler->emit_count; emit++) CHECK_EQ_U64(test, handler->emits[emit].most, 1);
        CHECK_EQ_U64(test, handler->emits[0].kind, facts[index]);
        CHECK_EQ_U64(test, handler->emits[1].kind, BOOKS_MONTHEND_REJECTED);
        CHECK_EQ_U64(test, handler->emits[2].kind, answers[index]);
    }
}

static void t_the_kit_refuses_a_request_with_a_reserved_byte(ctest_t *test) {
    world_mark mark = world_waiver(world_month("2026-10"), BOOKS_ITEM_CASH, 0, "Reserved");
    bench_request request = {.kind = BOOKS_MONTHEND_CONFIRM, .length = sizeof mark.request, .payload = &mark.request,
                             .seconds = mark.seconds};
    CHECK(test, monthend_bench_open());
    mark.request.reserved[3] = 1;
    CHECK_EQ_I64(test, monthend_bench_deliver(&request), EVTEST_INVALID);
    CHECK_EQ_U64(test, monthend_bench_count(), 0);
}

static void t_a_short_fact_is_refused_by_the_kit(ctest_t *test) {
    books_monthend_marked fact = world_key(world_month("2026-10"), BOOKS_ITEM_CASH, 0, 0);
    CHECK(test, monthend_bench_open());
    CHECK(test, !monthend_bench_fold(BOOKS_MONTHEND_MARKED, &fact, sizeof fact - 8u, 1));
    CHECK_EQ_U64(test, bench_months()->n_rejected, 0);
}

CTEST_SUITE("monthend_module",
    {"the_rows_and_the_selector_are_pinned", t_the_rows_and_the_selector_are_pinned},
    {"the_limits_follow_the_catalog", t_the_limits_follow_the_catalog},
    {"the_module_wires_into_its_subsystem", t_the_module_wires_into_its_subsystem},
    {"the_descriptor_names_what_it_handles_and_reads", t_the_descriptor_names_what_it_handles_and_reads},
    {"the_module_folds_five_facts_into_one_selector", t_the_module_folds_five_facts_into_one_selector},
    {"each_handler_emits_its_fact_a_rejection_and_one_answer",
     t_each_handler_emits_its_fact_a_rejection_and_one_answer},
    {"the_kit_refuses_a_request_with_a_reserved_byte", t_the_kit_refuses_a_request_with_a_reserved_byte},
    {"a_short_fact_is_refused_by_the_kit", t_a_short_fact_is_refused_by_the_kit})
