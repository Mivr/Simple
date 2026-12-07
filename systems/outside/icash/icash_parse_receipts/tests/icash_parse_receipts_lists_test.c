#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_receipts/tests/icash_parse_receipts_bench.h"

static bool is_listed(uint32_t index, bench_chunk chunk, uint32_t first, uint8_t count) {
    icash_listed expected = receipts_bench_listed(chunk, first, count);
    return receipts_bench_command_is(index, ICASH_LISTED, &expected, sizeof expected);
}

static uint32_t listed_index(uint32_t nth) {
    for (uint32_t index = 0; index < receipts_bench_count(); index++) {
        if (bench_command_kind(index) == ICASH_LISTED && nth-- == 0) return index;
    }
    return BENCH_NO_INDEX;
}

static bool is_receipt(uint32_t index, const money_sales_receipt *expected) {
    return receipts_bench_command_is(index, OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, expected, sizeof *expected);
}

static void t_the_mark_goes_first_then_the_listed_ids(ctest_t *test) {
    icash_arg arg = receipts_bench_arg();
    bench_row row = bench_normal_row();
    money_sales_mark mark = {1764900000};
    bench_parsed parsed;
    arg.mark_utc = mark.up_to_utc;
    arg.from_utc = 1764360000;
    bench_list_begin();
    bench_list_add(5021, &row);
    row.complete = "'2025-12-05 22:00:00'";
    bench_list_add(5022, &row);
    parsed = bench_list_finish(ICASH_OP_COMPLETED, &arg, "2");
    CHECK_EQ_U64(test, parsed.commands, 2);
    CHECK(test, receipts_bench_command_is(0, OUTSIDE_FOREIGN_MONEY_SALES_PUT_TAKEN_UP_TO, &mark, sizeof mark));
    CHECK(test, is_listed(1, (bench_chunk){ICASH_LISTING_COMPLETED, 0, 0}, 5021, 2));
    CHECK_EQ_I64(test, parsed.done.newest_utc, BENCH_LATER);
    CHECK_EQ_U64(test, parsed.done.flags, ICASH_DONE_END);
    CHECK_EQ_U64(test, parsed.done.total, 2);
    CHECK_EQ_U64(test, parsed.done.last_id, 5022);
}

static void t_completed_ids_go_in_chunks_of_sixteen(ctest_t *test) {
    icash_arg arg = receipts_bench_arg();
    bench_row row = bench_normal_row();
    bench_list_begin();
    bench_list_many(100, 16, &row);
    CHECK_EQ_U64(test, bench_list_finish(ICASH_OP_COMPLETED, &arg, NULL).commands, 1);
    CHECK(test, is_listed(0, (bench_chunk){ICASH_LISTING_COMPLETED, 0, 0}, 100, 16));
    bench_list_begin();
    bench_list_many(100, 17, &row);
    CHECK_EQ_U64(test, bench_list_finish(ICASH_OP_COMPLETED, &arg, NULL).commands, 2);
    CHECK(test, is_listed(1, (bench_chunk){ICASH_LISTING_COMPLETED, 0, 0}, 116, 1));
    bench_list_begin();
    bench_list_many(100, 33, &row);
    CHECK_EQ_U64(test, bench_list_finish(ICASH_OP_COMPLETED, &arg, NULL).commands, 3);
    CHECK(test, is_listed(0, (bench_chunk){ICASH_LISTING_COMPLETED, 0, 0}, 100, 16));
    CHECK(test, is_listed(1, (bench_chunk){ICASH_LISTING_COMPLETED, 0, 0}, 116, 16));
    CHECK(test, is_listed(2, (bench_chunk){ICASH_LISTING_COMPLETED, 0, 0}, 132, 1));
}

static void t_completed_rows_of_another_status_type_or_time_are_skipped(ctest_t *test) {
    icash_arg arg = receipts_bench_arg();
    bench_row open = bench_normal_row(), revision = bench_normal_row(), timeless = bench_normal_row();
    bench_parsed parsed;
    open.status = "'POS_OPEN'";
    revision.type = "'Revision'";
    timeless.complete = "'0000-00-00 00:00:00'";
    bench_list_begin();
    bench_list_add(1, &open);
    bench_list_add(2, &revision);
    bench_list_add(3, &timeless);
    parsed = bench_list_finish(ICASH_OP_COMPLETED, &arg, NULL);
    CHECK_EQ_U64(test, parsed.commands, 0);
    CHECK_EQ_U64(test, parsed.done.skipped, 3);
    CHECK_EQ_U64(test, parsed.done.rows, 3);
    CHECK_EQ_I64(test, parsed.done.newest_utc, 0);
    CHECK_EQ_U64(test, parsed.done.last_id, 3);
}

static void t_a_full_completed_page_is_not_the_end(ctest_t *test) {
    icash_arg arg = receipts_bench_arg();
    bench_row row = bench_normal_row();
    bench_parsed parsed;
    bench_list_begin();
    bench_list_many(1, 100, &row);
    parsed = bench_list_finish(ICASH_OP_COMPLETED, &arg, "180");
    CHECK_EQ_U64(test, parsed.done.flags, 0);
    CHECK_EQ_U64(test, parsed.commands, 7);
    CHECK(test, is_listed(6, (bench_chunk){ICASH_LISTING_COMPLETED, 0, 0}, 97, 4));
    CHECK_EQ_U64(test, parsed.done.rows, 100);
    CHECK_EQ_U64(test, parsed.done.total, 180);
    CHECK_EQ_U64(test, parsed.steps, 1);
}

static void t_deleted_rows_are_voids_by_completion_or_creation_night(ctest_t *test) {
    icash_arg arg = receipts_bench_arg();
    bench_row created = bench_normal_row(), completed = bench_normal_row(), neither = bench_normal_row();
    money_sales_receipt first = receipts_bench_receipt(8, BENCH_EVENING - 1200,
                                              (bench_sort){MONEY_RECEIPT_VOID, MONEY_RECEIPT_SALE, MONEY_REG_BAR});
    money_sales_receipt second = receipts_bench_receipt(9, BENCH_EVENING,
                                               (bench_sort){MONEY_RECEIPT_VOID, MONEY_RECEIPT_REFUND, MONEY_REG_DOOR});
    bench_parsed parsed;
    created.status = completed.status = neither.status = "'DELETED'";
    created.complete = "null";
    completed.type = "'ReturnClient'";
    completed.reg = "'5'";
    completed.create = "'2025-12-04 20:00:00'";
    neither.complete = neither.create = "''";
    bench_list_begin();
    bench_list_add(8, &created);
    bench_list_add(9, &completed);
    bench_list_add(10, &neither);
    parsed = bench_list_finish(ICASH_OP_DELETED, &arg, NULL);
    CHECK_EQ_U64(test, parsed.commands, 2);
    CHECK(test, is_receipt(0, &first));
    CHECK(test, is_receipt(1, &second));
    CHECK_EQ_U64(test, parsed.done.put, 2);
    CHECK_EQ_U64(test, parsed.done.skipped, 1);
    CHECK_EQ_U64(test, parsed.done.flags, ICASH_DONE_END);
}

static void t_registers_map_to_door_bar_and_other(ctest_t *test) {
    icash_arg arg = receipts_bench_arg();
    bench_row row = bench_normal_row();
    money_sales_receipt door = receipts_bench_receipt(1, BENCH_EVENING,
                                             (bench_sort){MONEY_RECEIPT_VOID, MONEY_RECEIPT_SALE, MONEY_REG_DOOR});
    money_sales_receipt other = receipts_bench_receipt(2, BENCH_EVENING,
                                              (bench_sort){MONEY_RECEIPT_VOID, MONEY_RECEIPT_SALE, MONEY_REG_OTHER});
    money_sales_receipt none = receipts_bench_receipt(3, BENCH_EVENING,
                                             (bench_sort){MONEY_RECEIPT_VOID, MONEY_RECEIPT_SALE, MONEY_REG_OTHER});
    row.status = "'DELETED'";
    bench_list_begin();
    row.reg = "1";
    bench_list_add(1, &row);
    row.reg = "2";
    bench_list_add(2, &row);
    row.reg = "null";
    bench_list_add(3, &row);
    (void)bench_list_finish(ICASH_OP_DELETED, &arg, NULL);
    CHECK(test, is_receipt(0, &door));
    CHECK(test, is_receipt(1, &other));
    CHECK(test, is_receipt(2, &none));
}

static void t_open_rows_put_the_paid_sum_and_list_their_ids(ctest_t *test) {
    icash_arg arg = receipts_bench_arg();
    bench_row row = bench_normal_row();
    money_sales_receipt open = receipts_bench_receipt(519, BENCH_EVENING - 1200,
                                             (bench_sort){MONEY_RECEIPT_OPEN, MONEY_RECEIPT_SALE, MONEY_REG_BAR});
    bench_parsed parsed;
    row.status = "'POS_OPEN'";
    row.complete = "'0000-00-00 00:00:00'";
    row.payed = "'-12.50000'";
    open.other_cents = 1250;
    bench_list_begin();
    bench_list_add(519, &row);
    bench_list_add(520, &row);
    parsed = bench_list_finish(ICASH_OP_OPEN, &arg, NULL);
    CHECK_EQ_U64(test, parsed.commands, 3);
    CHECK(test, is_receipt(0, &open));
    CHECK(test, is_listed(2, (bench_chunk){ICASH_LISTING_OPEN, 0, ICASH_LISTED_END}, 519, 2));
    CHECK_EQ_U64(test, parsed.done.put, 2);
    CHECK_EQ_U64(test, parsed.done.last_id, 520);
}

static void t_open_chunks_chain_prev_across_pages(ctest_t *test) {
    icash_arg arg = receipts_bench_arg();
    bench_parsed parsed = receipts_bench_parse(ICASH_OP_OPEN, &arg, bench_open_page(201, 100, "120"));
    CHECK_EQ_U64(test, parsed.done.flags, 0);
    CHECK_EQ_U64(test, parsed.done.last_id, 300);
    CHECK_EQ_U64(test, parsed.commands, 107);
    CHECK_EQ_U64(test, receipts_bench_count(), 107);
    CHECK_EQ_U64(test, listed_index(0), 17);
    CHECK(test, is_listed(listed_index(0), (bench_chunk){ICASH_LISTING_OPEN, 0, 0}, 201, 16));
    CHECK(test, is_listed(listed_index(1), (bench_chunk){ICASH_LISTING_OPEN, 216, 0}, 217, 16));
    CHECK(test, is_listed(listed_index(6), (bench_chunk){ICASH_LISTING_OPEN, 296, 0}, 297, 4));
    CHECK_EQ_U64(test, listed_index(6), 106);
    arg.offset = 100;
    arg.prev_id = 300;
    parsed = receipts_bench_parse(ICASH_OP_OPEN, &arg, bench_open_page(301, 17, "117"));
    CHECK_EQ_U64(test, parsed.done.flags, ICASH_DONE_END);
    CHECK(test, is_listed(listed_index(0), (bench_chunk){ICASH_LISTING_OPEN, 300, 0}, 301, 16));
    CHECK(test, is_listed(listed_index(1), (bench_chunk){ICASH_LISTING_OPEN, 316, ICASH_LISTED_END}, 317, 1));
    CHECK_EQ_U64(test, listed_index(1), 18);
}

static void t_an_empty_last_open_page_sends_one_end_chunk(ctest_t *test) {
    icash_arg arg = receipts_bench_arg();
    bench_parsed parsed;
    arg.offset = 100;
    arg.prev_id = 300;
    bench_list_begin();
    parsed = bench_list_finish(ICASH_OP_OPEN, &arg, "100");
    CHECK_EQ_U64(test, parsed.commands, 1);
    CHECK(test, is_listed(0, (bench_chunk){ICASH_LISTING_OPEN, 300, ICASH_LISTED_END}, 0, 0));
    CHECK_EQ_U64(test, parsed.done.last_id, 300);
}

static void t_open_ids_out_of_order_mark_the_chunk_unsorted(ctest_t *test) {
    icash_arg arg = receipts_bench_arg();
    bench_row row = bench_normal_row();
    icash_listed expected = receipts_bench_listed((bench_chunk){ICASH_LISTING_OPEN, 0, ICASH_LISTED_END | ICASH_LISTED_UNSORTED}, 0, 3);
    bench_parsed parsed;
    expected.ids[0] = 40;
    expected.ids[1] = 30;
    expected.ids[2] = 50;
    row.status = "'TEMP'";
    bench_list_begin();
    bench_list_add(60, &row);
    row.status = "'POS_OPEN'";
    bench_list_add(40, &row);
    bench_list_add(30, &row);
    bench_list_add(50, &row);
    parsed = bench_list_finish(ICASH_OP_OPEN, &arg, NULL);
    CHECK_EQ_U64(test, parsed.done.flags, ICASH_DONE_END | ICASH_DONE_UNSORTED);
    CHECK_EQ_U64(test, parsed.done.skipped, 1);
    CHECK(test, receipts_bench_command_is(3, ICASH_LISTED, &expected, sizeof expected));
    arg.flags = ICASH_ARG_UNSORTED;
    bench_list_begin();
    bench_list_add(70, &row);
    (void)bench_list_finish(ICASH_OP_OPEN, &arg, NULL);
    CHECK(test, is_listed(1, (bench_chunk){ICASH_LISTING_OPEN, 0, ICASH_LISTED_END | ICASH_LISTED_UNSORTED}, 70, 1));
}

CTEST_SUITE("icash_parse_receipts_lists",
            {"the_mark_goes_first_then_the_listed_ids", t_the_mark_goes_first_then_the_listed_ids},
            {"completed_ids_go_in_chunks_of_sixteen", t_completed_ids_go_in_chunks_of_sixteen},
            {"completed_rows_of_another_status_type_or_time_are_skipped",
             t_completed_rows_of_another_status_type_or_time_are_skipped},
            {"a_full_completed_page_is_not_the_end", t_a_full_completed_page_is_not_the_end},
            {"deleted_rows_are_voids_by_completion_or_creation_night",
             t_deleted_rows_are_voids_by_completion_or_creation_night},
            {"registers_map_to_door_bar_and_other", t_registers_map_to_door_bar_and_other},
            {"open_rows_put_the_paid_sum_and_list_their_ids", t_open_rows_put_the_paid_sum_and_list_their_ids},
            {"open_chunks_chain_prev_across_pages", t_open_chunks_chain_prev_across_pages},
            {"an_empty_last_open_page_sends_one_end_chunk", t_an_empty_last_open_page_sends_one_end_chunk},
            {"open_ids_out_of_order_mark_the_chunk_unsorted", t_open_ids_out_of_order_mark_the_chunk_unsorted})
