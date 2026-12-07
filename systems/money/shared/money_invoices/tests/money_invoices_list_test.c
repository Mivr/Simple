#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_invoices/tests/money_invoices_bench.h"

enum { LIST_CAP = 16 };

static uint32_t listed[LIST_CAP];

static void t_waiting_files_page_in_order(ctest_t *test) {
    money_invoices_page page = {.ids = listed, .capacity = LIST_CAP, .skip = 0, .matched = 99};
    CHECK(test, money_invoices_bench_open());
    for (uint32_t seed = 1; seed <= 6; seed++) CHECK_EQ_I64(test, bench_add_file(seed, seed), EVTEST_OK);
    CHECK_EQ_I64(test, money_invoices_bench_outcome(2, INVOICES_UNREADABLE, "bad"), EVTEST_OK);
    CHECK_EQ_I64(test, money_invoices_bench_outcome(3, INVOICES_SKIPPED, "pay"), EVTEST_OK);
    CHECK_EQ_I64(test, money_invoices_bench_mark(4, "twice"), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_waiting(bench_slice(), false, &page), 3);
    CHECK_EQ_U64(test, page.matched, 3);
    CHECK_EQ_U64(test, listed[0] * 100 + listed[1] * 10 + listed[2], 156);
    page = (money_invoices_page){.ids = listed, .capacity = 2, .skip = 1, .matched = 0};
    CHECK_EQ_U64(test, money_invoices_waiting(bench_slice(), true, &page), 2);
    CHECK_EQ_U64(test, page.matched, 4);
    CHECK_EQ_U64(test, listed[0] * 10 + listed[1], 25);
    page.skip = 4;
    CHECK_EQ_U64(test, money_invoices_waiting(bench_slice(), true, &page), 0);
    CHECK_EQ_U64(test, page.matched, 4);
}

static void t_waiting_files_refuse_a_missing_part_or_buffer(ctest_t *test) {
    money_invoices_page page = {.ids = listed, .capacity = 2, .skip = 0, .matched = 5};
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_I64(test, bench_add_file(1, 1), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_waiting(NULL, true, &page), 0);
    CHECK_EQ_U64(test, page.matched, 0);
    page = (money_invoices_page){.ids = NULL, .capacity = 2, .skip = 0, .matched = 5};
    CHECK_EQ_U64(test, money_invoices_waiting(bench_slice(), true, &page), 0);
    CHECK_EQ_U64(test, page.matched, 0);
    page = (money_invoices_page){.ids = listed, .capacity = 0, .skip = 0, .matched = 5};
    CHECK_EQ_U64(test, money_invoices_waiting(bench_slice(), true, &page), 0);
    CHECK_EQ_U64(test, page.matched, 1);
    CHECK_EQ_U64(test, money_invoices_waiting(bench_slice(), true, NULL), 0);
}

static void t_invoices_of_a_request_or_cash_entry(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    for (uint32_t seed = 1; seed <= 3; seed++) CHECK_EQ_U64(test, bench_invoice(seed, bench_today(), 0), seed);
    CHECK_EQ_I64(test, bench_pay(1, INVOICES_PAID_BY_REQUEST, 5, NULL), EVTEST_OK);
    CHECK_EQ_I64(test, bench_pay(3, INVOICES_PAID_BY_REQUEST, 5, NULL), EVTEST_OK);
    CHECK_EQ_I64(test, bench_pay(2, INVOICES_PAID_BY_LEDGER, 5, NULL), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_of_request(bench_slice(), 5, listed, LIST_CAP), 2);
    CHECK_EQ_U64(test, listed[0] * 10 + listed[1], 13);
    CHECK_EQ_U64(test, money_invoices_of_request(bench_slice(), 5, listed, 1), 2);
    CHECK_EQ_U64(test, money_invoices_of_ledger_entry(bench_slice(), 5, listed, LIST_CAP), 1);
    CHECK_EQ_U64(test, listed[0], 2);
    CHECK_EQ_U64(test, money_invoices_of_request(bench_slice(), 0, listed, LIST_CAP), 0);
    CHECK_EQ_U64(test, money_invoices_of_request(bench_slice(), 6, listed, LIST_CAP), 0);
    CHECK_EQ_U64(test, money_invoices_of_request(NULL, 5, listed, LIST_CAP), 0);
    CHECK_EQ_U64(test, money_invoices_of_request(bench_slice(), 5, NULL, LIST_CAP), 0);
}

static void t_texts_and_space(ctest_t *test) {
    money_invoices_space space;
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_today(), 0), 1);
    CHECK(test, bench_is(money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_SUPPLIER), bench_supplier));
    CHECK_EQ_U64(test, money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_EIK).len, 0);
    CHECK_EQ_U64(test, money_invoices_text_of(bench_slice(), 1, INVOICES_FIELD_READER_NOTE).len, 0);
    CHECK_EQ_U64(test, money_invoices_text_of(NULL, 1, INVOICES_FIELD_SUPPLIER).len, 0);
    CHECK_EQ_U64(test, money_invoices_text_of(bench_slice(), 0, INVOICES_FIELD_SUPPLIER).len, 0);
    CHECK(test, money_invoices_space_of(bench_slice(), &space));
    CHECK_EQ_U64(test, space.records_free, MONEY_INVOICES_CAP - 1);
    CHECK_EQ_U64(test, space.ibans_free, MONEY_INVOICES_IBANS_CAP - 1);
    CHECK_EQ_U64(test, space.text_free, MONEY_INVOICES_POOL_BYTES - bench_slice()->text_used);
    CHECK(test, !money_invoices_space_of(NULL, &space));
    CHECK(test, !money_invoices_space_of(bench_slice(), NULL));
}

static void t_the_room_of_a_text_is_what_the_pool_gave_it(ctest_t *test) {
    CHECK(test, money_invoices_bench_open());
    CHECK_EQ_U64(test, bench_invoice(1, bench_today(), 0), 1);
    CHECK_EQ_U64(test, money_invoices_text_capacity(bench_slice(), 1, INVOICES_FIELD_SUPPLIER), strlen(bench_supplier));
    CHECK_EQ_I64(test, money_invoices_bench_text(1, INVOICES_FIELD_SUPPLIER, "Short"), EVTEST_OK);
    CHECK_EQ_U64(test, money_invoices_text_capacity(bench_slice(), 1, INVOICES_FIELD_SUPPLIER), strlen(bench_supplier));
    CHECK_EQ_U64(test, money_invoices_text_capacity(bench_slice(), 1, INVOICES_FIELD_READER_NOTE), 0);
    CHECK_EQ_U64(test, money_invoices_text_capacity(bench_slice(), 1, INVOICES_FIELD_EIK), 0);
    CHECK_EQ_U64(test, money_invoices_text_capacity(bench_slice(), 2, INVOICES_FIELD_SUPPLIER), 0);
    CHECK_EQ_U64(test, money_invoices_text_capacity(NULL, 1, INVOICES_FIELD_SUPPLIER), 0);
}

CTEST_SUITE("money_invoices_list",
    {"waiting_files_page_in_order", t_waiting_files_page_in_order},
    {"waiting_files_refuse_a_missing_part_or_buffer", t_waiting_files_refuse_a_missing_part_or_buffer},
    {"invoices_of_a_request_or_cash_entry", t_invoices_of_a_request_or_cash_entry},
    {"texts_and_space", t_texts_and_space},
    {"the_room_of_a_text_is_what_the_pool_gave_it", t_the_room_of_a_text_is_what_the_pool_gave_it})
