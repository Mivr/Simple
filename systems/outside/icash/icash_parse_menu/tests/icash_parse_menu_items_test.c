#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_menu/tests/icash_parse_menu_bench.h"

static bench_parsed one(const bench_item *row) {
    icash_arg arg = menu_bench_arg();
    bench_items_begin("1");
    bench_items_add(row);
    return bench_items_finish(&arg);
}

static pos_put_item item(uint32_t pos_id, uint32_t prev, int32_t price, uint32_t group) {
    pos_put_item expected = menu_bench_put_item(pos_id, prev, price, "1041");
    expected.groups[0] = group;
    expected.n_groups = group == 0 ? 0 : 1;
    return expected;
}

static bool is_item(uint32_t index, const pos_put_item *expected) {
    return bench_command_is(index, OUTSIDE_FOREIGN_POS_PUT_ITEM, expected, sizeof *expected);
}

static bool is_item_at(uint32_t index, uint32_t pos_id, uint32_t prev) {
    pos_put_item expected = item(pos_id, prev, 650, 9);
    return is_item(index, &expected);
}

static bool is_name(uint32_t index, uint32_t pos_id, const char *name, uint8_t flags) {
    pos_put_name expected = menu_bench_put_name(pos_id, name, flags);
    return bench_command_is(index, OUTSIDE_FOREIGN_POS_PUT_ITEM_NAME, &expected, sizeof expected);
}

static bool is_group(uint32_t index, uint32_t group, const char *name, uint8_t flags) {
    pos_group expected = menu_bench_put_group(group, name, flags);
    return bench_command_is(index, OUTSIDE_FOREIGN_POS_PUT_GROUP, &expected, sizeof expected);
}

static bool is_complete(uint32_t index, uint32_t last, uint32_t count) {
    pos_pull_complete expected = {last, count};
    return bench_command_is(index, OUTSIDE_FOREIGN_POS_PULL_COMPLETE, &expected, sizeof expected);
}

static void t_one_item_puts_its_group_item_name_and_the_pull_end(ctest_t *test) {
    bench_item row = bench_item_row("41");
    pos_put_item expected = item(41, 0, 650, 9);
    bench_parsed parsed;
    CHECK(test, menu_bench_reset());
    parsed = one(&row);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.done.answer, ICASH_ANSWER_DATA);
    CHECK_EQ_U64(test, parsed.done.rows, 1);
    CHECK_EQ_U64(test, parsed.done.put, 1);
    CHECK_EQ_U64(test, parsed.done.last_id, 41);
    CHECK_EQ_U64(test, parsed.done.flags, ICASH_DONE_END);
    CHECK_EQ_U64(test, parsed.commands, 4);
    CHECK_EQ_U64(test, menu_bench_count(), 4);
    CHECK(test, is_group(0, 9, "Напитки", 0));
    CHECK(test, is_item(1, &expected));
    CHECK(test, is_name(2, 41, "Лимонада", 0));
    CHECK(test, is_complete(3, 41, 1));
}

static void t_one_group_id_takes_the_whole_name_even_with_a_comma(ctest_t *test) {
    bench_item row = bench_item_row("41");
    CHECK(test, menu_bench_reset());
    row.names = "'Сокове, натурални'";
    (void)one(&row);
    CHECK(test, is_group(0, 9, "Сокове, натурални", 0));
}

static void t_several_ids_take_names_split_at_commas_when_counts_match(ctest_t *test) {
    bench_item row = bench_item_row("41");
    pos_put_item expected = item(41, 0, 650, 3);
    CHECK(test, menu_bench_reset());
    row.groups = "' 3 , 7'";
    row.names = "'Бира,  Наливна'";
    expected.groups[1] = 7;
    expected.n_groups = 2;
    (void)one(&row);
    CHECK(test, is_group(0, 3, "Бира", 0));
    CHECK(test, is_group(1, 7, "Наливна", 0));
    CHECK(test, is_item(2, &expected));
}

static void t_a_name_count_mismatch_puts_no_group(ctest_t *test) {
    bench_item row = bench_item_row("41");
    pos_put_item expected = item(41, 0, 650, 3);
    bench_parsed parsed;
    CHECK(test, menu_bench_reset());
    row.groups = "'3,7'";
    row.names = "'Бира'";
    expected.groups[1] = 7;
    expected.n_groups = 2;
    parsed = one(&row);
    CHECK_EQ_U64(test, parsed.commands, 3);
    CHECK(test, is_item(0, &expected));
}

static void t_five_groups_are_cut_to_four(ctest_t *test) {
    bench_item row = bench_item_row("41");
    pos_put_item expected = item(41, 0, 650, 1);
    CHECK(test, menu_bench_reset());
    row.groups = "'1,2,3,4,5'";
    row.names = "'А,Б,В,Г,Д'";
    expected.groups[1] = 2;
    expected.groups[2] = 3;
    expected.groups[3] = 4;
    expected.n_groups = 4;
    expected.flags = POS_FLAG_GROUPS_CUT;
    (void)one(&row);
    CHECK(test, is_group(3, 4, "Г", 0));
    CHECK(test, is_item(4, &expected));
}

static void t_a_group_is_put_once_per_answer(ctest_t *test) {
    icash_arg arg = menu_bench_arg();
    bench_item first_row = bench_item_row("41"), second_row = bench_item_row("52");
    bench_parsed parsed;
    CHECK(test, menu_bench_reset());
    bench_items_begin(NULL);
    bench_items_add(&first_row);
    bench_items_add(&second_row);
    parsed = bench_items_finish(&arg);
    CHECK_EQ_U64(test, parsed.commands, 6);
    CHECK(test, is_group(0, 9, "Напитки", 0));
    CHECK_EQ_U64(test, menu_bench_command_kind(3), OUTSIDE_FOREIGN_POS_PUT_ITEM);
}

static void t_name_and_inventory_are_cut_on_a_character_boundary(ctest_t *test) {
    bench_item row = bench_item_row("41");
    pos_put_item expected = item(41, 0, 650, 9);
    CHECK(test, menu_bench_reset());
    row.name = "'Голяма лимонада с мента и джинджифил'";
    row.inv = "'1234567890123456789Ж'";
    row.names = "'Безалкохолни напитки и сокове от плодове'";
    memcpy(expected.inv, "1234567890123456789", 19);
    expected.inv[19] = 0;
    expected.flags = POS_FLAG_INV_CUT;
    (void)one(&row);
    CHECK(test, is_group(0, 9, "Безалкохолни напитки и сокове ", POS_FLAG_NAME_CUT));
    CHECK(test, is_item(1, &expected));
    CHECK(test, is_name(2, 41, "Голяма лимонада с мента и джин", POS_FLAG_NAME_CUT));
}

static int32_t price_of(const char *price) {
    bench_item row = bench_item_row("41");
    pos_put_item put;
    row.price = price;
    (void)one(&row);
    if (menu_bench_count() < 2 || !bench_command(1, OUTSIDE_FOREIGN_POS_PUT_ITEM, &put, sizeof put)) return -999999;
    return put.price_cents;
}

static void t_prices_are_cents_rounded_half_away_from_zero(ctest_t *test) {
    CHECK(test, menu_bench_reset());
    CHECK_EQ_I64(test, price_of("'9.000000'"), 900);
    CHECK_EQ_I64(test, price_of("'0.005'"), 1);
    CHECK_EQ_I64(test, price_of("-0.005"), -1);
    CHECK_EQ_I64(test, price_of("12.34"), 1234);
    CHECK_EQ_I64(test, price_of("'99999999.99'"), INT32_MAX);
    CHECK_EQ_I64(test, price_of("'1e3'"), -999999);
}

static void t_a_deleted_item_is_put_with_status_one(ctest_t *test) {
    bench_item row = bench_item_row("41");
    pos_put_item expected = item(41, 0, 650, 0);
    CHECK(test, menu_bench_reset());
    row.status = "'Deleted'";
    row.groups = "null";
    row.forbid = "'1'";
    expected.status = POS_STATUS_DELETED;
    expected.forbid = 1;
    (void)one(&row);
    CHECK(test, is_item(0, &expected));
}

static void t_ids_and_flags_may_be_strings_and_null_ids_are_zero(ctest_t *test) {
    bench_item row = bench_item_row("'41'");
    pos_put_item expected = item(41, 0, 650, 9);
    CHECK(test, menu_bench_reset());
    row.tax = "null";
    row.unit = "'3'";
    expected.tax_group = 0;
    expected.unit = 3;
    (void)one(&row);
    CHECK(test, is_item(1, &expected));
}

static void add_three_rows_the_middle_archived(void) {
    bench_item first_row = bench_item_row("41"), second_row = bench_item_row("45"), third_row = bench_item_row("52");
    second_row.status = "'Archived'";
    bench_items_begin("3");
    bench_items_add(&first_row);
    bench_items_add(&second_row);
    bench_items_add(&third_row);
}

static void t_an_invalid_row_is_skipped_but_is_the_prev_of_the_next(ctest_t *test) {
    icash_arg arg = menu_bench_arg();
    pos_put_item expected = item(52, 45, 650, 9);
    bench_parsed parsed;
    CHECK(test, menu_bench_reset());
    add_three_rows_the_middle_archived();
    parsed = bench_items_finish(&arg);
    CHECK_EQ_U64(test, parsed.done.skipped, 1);
    CHECK_EQ_U64(test, parsed.done.put, 2);
    CHECK_EQ_U64(test, parsed.done.rows, 3);
    CHECK(test, is_item(3, &expected));
    CHECK(test, is_complete(5, 52, 2));
}

static void t_rows_missing_a_field_repeating_a_key_or_not_objects_are_skipped(ctest_t *test) {
    icash_arg arg = menu_bench_arg();
    bench_item first_row = bench_item_row("41"), second_row = bench_item_row("42"), third_row = bench_item_row("43");
    bench_parsed parsed;
    CHECK(test, menu_bench_reset());
    first_row.price = NULL;
    second_row.inv = "17";
    third_row.name = "'X','SaleItemName':'Y'";
    bench_items_begin(NULL);
    bench_items_add(&first_row);
    bench_items_add(&second_row);
    bench_items_add(&third_row);
    menu_bench_doc_put(",7,null,[1]");
    parsed = bench_items_finish(&arg);
    CHECK_EQ_U64(test, parsed.done.rows, 6);
    CHECK_EQ_U64(test, parsed.done.skipped, 6);
    CHECK_EQ_U64(test, parsed.done.put, 0);
    CHECK_EQ_U64(test, parsed.done.last_id, 43);
    CHECK_EQ_U64(test, parsed.commands, 1);
    CHECK(test, is_complete(0, 43, 0));
}

static void t_a_name_that_is_not_valid_text_is_skipped_alone(ctest_t *test) {
    bench_item row = bench_item_row("41");
    bench_parsed parsed;
    CHECK(test, menu_bench_reset());
    row.name = "'Лимо\\u0000нада'";
    parsed = one(&row);
    CHECK_EQ_U64(test, parsed.done.put, 1);
    CHECK_EQ_U64(test, parsed.done.skipped, 1);
    CHECK_EQ_U64(test, parsed.commands, 3);
    CHECK_EQ_U64(test, menu_bench_command_kind(2), OUTSIDE_FOREIGN_POS_PULL_COMPLETE);
}

static void t_unsorted_rows_switch_gone_detection_off(ctest_t *test) {
    icash_arg arg = menu_bench_arg();
    bench_item first_row = bench_item_row("52"), second_row = bench_item_row("41"), third_row = bench_item_row("60");
    bench_parsed parsed;
    CHECK(test, menu_bench_reset());
    bench_items_begin(NULL);
    bench_items_add(&first_row);
    bench_items_add(&second_row);
    bench_items_add(&third_row);
    parsed = bench_items_finish(&arg);
    CHECK_EQ_U64(test, parsed.done.flags, ICASH_DONE_END | ICASH_DONE_UNSORTED);
    CHECK(test, is_item_at(1, 52, 0));
    CHECK(test, is_item_at(3, 41, 41));
    CHECK(test, is_item_at(5, 60, 60));
    CHECK(test, is_complete(7, 60, 0));
}

static void t_a_later_page_after_a_break_stays_unsorted(ctest_t *test) {
    icash_arg arg = menu_bench_arg();
    bench_item first_row = bench_item_row("120");
    pos_put_item expected = item(120, 120, 650, 9);
    bench_parsed parsed;
    CHECK(test, menu_bench_reset());
    arg.offset = 100;
    arg.prev_id = 110;
    arg.count = 100;
    arg.flags = ICASH_ARG_UNSORTED;
    bench_items_begin("101");
    bench_items_add(&first_row);
    parsed = bench_items_finish(&arg);
    CHECK(test, is_item(1, &expected));
    CHECK(test, is_complete(3, 120, 0));
    CHECK_EQ_U64(test, parsed.done.flags, ICASH_DONE_END | ICASH_DONE_UNSORTED);
}

static void hundred_rows(uint32_t first_id) {
    char pos_id[16];
    for (uint32_t index = 0; index < ICASH_PARSE_MENU_PAGE_ROWS; index++) {
        bench_item row = bench_item_row(pos_id);
        snprintf(pos_id, sizeof pos_id, "%u", (unsigned)(first_id + index));
        row.groups = "null";
        bench_items_add(&row);
    }
}

static void t_a_full_page_is_not_the_end_unless_the_total_says_so(ctest_t *test) {
    icash_arg arg = menu_bench_arg();
    bench_parsed parsed;
    pos_put_item first = item(1, 0, 650, 0);
    CHECK(test, menu_bench_reset());
    bench_items_begin("250");
    hundred_rows(1);
    parsed = bench_items_finish(&arg);
    CHECK_EQ_U64(test, parsed.done.flags, 0);
    CHECK_EQ_U64(test, parsed.done.rows, 100);
    CHECK_EQ_U64(test, parsed.done.total, 250);
    CHECK_EQ_U64(test, parsed.done.put, 100);
    CHECK_EQ_U64(test, parsed.done.last_id, 100);
    CHECK_EQ_U64(test, parsed.commands, 200);
    CHECK_EQ_U64(test, menu_bench_count(), 200);
    CHECK(test, is_item(0, &first));
}

static void t_the_total_ends_a_full_last_page(ctest_t *test) {
    icash_arg arg = menu_bench_arg();
    bench_parsed parsed;
    pos_put_item first = item(201, 200, 650, 0);
    CHECK(test, menu_bench_reset());
    arg.offset = 200;
    arg.prev_id = 200;
    arg.count = 200;
    bench_items_begin("'300'");
    hundred_rows(201);
    parsed = bench_items_finish(&arg);
    CHECK_EQ_U64(test, parsed.done.flags, ICASH_DONE_END);
    CHECK(test, is_item(0, &first));
    CHECK(test, is_complete(200, 300, 300));
}

static void t_a_short_page_without_a_total_ends_the_pull_concluding_nothing(ctest_t *test) {
    icash_arg arg = menu_bench_arg();
    bench_item first_row = bench_item_row("205");
    bench_parsed parsed;
    CHECK(test, menu_bench_reset());
    arg.offset = 200;
    arg.prev_id = 200;
    arg.count = 200;
    bench_items_begin(NULL);
    bench_items_add(&first_row);
    parsed = bench_items_finish(&arg);
    CHECK_EQ_U64(test, parsed.done.flags, ICASH_DONE_END);
    CHECK(test, is_complete(3, 205, 0));
    bench_items_begin(NULL);
    parsed = bench_items_finish(&arg);
    CHECK_EQ_U64(test, parsed.done.last_id, 200);
    CHECK(test, is_complete(0, 200, 0));
}

CTEST_SUITE("icash_parse_menu_items",
            {"one_item_puts_its_group_item_name_and_the_pull_end", t_one_item_puts_its_group_item_name_and_the_pull_end},
            {"one_group_id_takes_the_whole_name_even_with_a_comma", t_one_group_id_takes_the_whole_name_even_with_a_comma},
            {"several_ids_take_names_split_at_commas_when_counts_match",
             t_several_ids_take_names_split_at_commas_when_counts_match},
            {"a_name_count_mismatch_puts_no_group", t_a_name_count_mismatch_puts_no_group},
            {"five_groups_are_cut_to_four", t_five_groups_are_cut_to_four},
            {"a_group_is_put_once_per_answer", t_a_group_is_put_once_per_answer},
            {"name_and_inventory_are_cut_on_a_character_boundary", t_name_and_inventory_are_cut_on_a_character_boundary},
            {"prices_are_cents_rounded_half_away_from_zero", t_prices_are_cents_rounded_half_away_from_zero},
            {"a_deleted_item_is_put_with_status_one", t_a_deleted_item_is_put_with_status_one},
            {"ids_and_flags_may_be_strings_and_null_ids_are_zero", t_ids_and_flags_may_be_strings_and_null_ids_are_zero},
            {"an_invalid_row_is_skipped_but_is_the_prev_of_the_next", t_an_invalid_row_is_skipped_but_is_the_prev_of_the_next},
            {"rows_missing_a_field_repeating_a_key_or_not_objects_are_skipped",
             t_rows_missing_a_field_repeating_a_key_or_not_objects_are_skipped},
            {"a_name_that_is_not_valid_text_is_skipped_alone", t_a_name_that_is_not_valid_text_is_skipped_alone},
            {"unsorted_rows_switch_gone_detection_off", t_unsorted_rows_switch_gone_detection_off},
            {"a_later_page_after_a_break_stays_unsorted", t_a_later_page_after_a_break_stays_unsorted},
            {"a_full_page_is_not_the_end_unless_the_total_says_so", t_a_full_page_is_not_the_end_unless_the_total_says_so},
            {"the_total_ends_a_full_last_page", t_the_total_ends_a_full_last_page},
            {"a_short_page_without_a_total_ends_the_pull_concluding_nothing",
             t_a_short_page_without_a_total_ends_the_pull_concluding_nothing})
