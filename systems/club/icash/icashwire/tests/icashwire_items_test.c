#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashwire/tests/icashfx.h"

typedef struct {
    const char *pos_id;
    const char *status;
    const char *forbid;
    const char *price;
    const char *tax;
    const char *unit;
    const char *inv;
    const char *groups;
    const char *names;
    const char *name;
} row_t;

static icash_session_t g_session;
static char g_doc[ICASHFX_JSON_BYTES];
static bool g_first;

static row_t row(const char *pos_id) {
    row_t spec = {pos_id, "'Normal'", "0", "'6.500000'", "2", "1", "'1041'", "'9'", "'Напитки'", "'Лимонада'"};
    return spec;
}

static void put(const char *text) {
    strncat(g_doc, text, sizeof g_doc - strlen(g_doc) - 1u);
}

static void field(const char *key, const char *value) {
    if (value == NULL) return;
    put(g_first ? "" : ",");
    g_first = false;
    put("'");
    put(key);
    put("':");
    put(value);
}

static void begin(const char *total) {
    g_doc[0] = 0;
    put("{'status':1,'data':{");
    if (total != NULL) {
        put("'TotalRecords':");
        put(total);
        put(",");
    }
    put("'Data':[");
    g_first = true;
}

static void add(const row_t *spec) {
    if (!g_first) put(",");
    put("{");
    g_first = true;
    field("SaleItemID", spec->pos_id);
    field("SaleItemStatus", spec->status);
    field("SaleItemForbidSales", spec->forbid);
    field("SaleItemSellPrice", spec->price);
    field("SaleItemTaxGroupID", spec->tax);
    field("SaleItemPrimaryMeasureUnitID", spec->unit);
    field("SaleItemInventoryID", spec->inv);
    field("SaleItemGroupID", spec->groups);
    field("SaleItemGroupName", spec->names);
    field("SaleItemName", spec->name);
    put("}");
    g_first = false;
}

static icashfx_parsed_t finish(const icash_arg_t *arg) {
    put("]}}");
    return icashfx_parse(&g_session, ICASH_OP_ITEMS, arg, g_doc);
}

static icashfx_parsed_t one(const row_t *spec) {
    icash_arg_t arg = icashfx_arg();
    begin("1");
    add(spec);
    return finish(&arg);
}

static pos_put_item_t item(uint32_t pos_id, uint32_t prev, int32_t price, uint32_t group) {
    pos_put_item_t expected_put = icashfx_put_item(pos_id, prev, price, "1041");
    expected_put.groups[0] = group;
    expected_put.n_groups = group == 0 ? 0 : 1;
    return expected_put;
}

static bool is_item(size_t index, const pos_put_item_t *expected) {
    return icashfx_command_is(index, POS_PUT_ITEM, expected, sizeof *expected);
}

static bool is_item_at(size_t index, uint32_t pos_id, uint32_t prev) {
    pos_put_item_t expected = item(pos_id, prev, 650, 9);
    return is_item(index, &expected);
}

static bool is_name(size_t index, uint32_t pos_id, const char *name, uint8_t flags) {
    pos_put_name_t expected = icashfx_put_name(pos_id, name, flags);
    return icashfx_command_is(index, POS_PUT_ITEM_NAME, &expected, sizeof expected);
}

static bool is_group(size_t index, uint32_t group, const char *name, uint8_t flags) {
    pos_group_t expected = icashfx_put_group(group, name, flags);
    return icashfx_command_is(index, POS_PUT_GROUP, &expected, sizeof expected);
}

static bool is_complete(size_t index, uint32_t last, uint32_t count) {
    pos_pull_complete_t expected = {last, count};
    return icashfx_command_is(index, POS_PULL_COMPLETE, &expected, sizeof expected);
}

static void t_one_item_puts_its_group_item_name_and_the_pull_end(ctest_t *t) {
    row_t spec = row("41");
    pos_put_item_t expected = item(41, 0, 650, 9);
    icashfx_parsed_t parsed;
    icashfx_session_open(&g_session);
    parsed = one(&spec);
    CHECK_EQ_U64(t, parsed.outcome, CLUB_NET_OK);
    CHECK_EQ_U64(t, parsed.done.answer, ICASH_ANSWER_DATA);
    CHECK_EQ_U64(t, parsed.done.rows, 1);
    CHECK_EQ_U64(t, parsed.done.put, 1);
    CHECK_EQ_U64(t, parsed.done.last_id, 41);
    CHECK_EQ_U64(t, parsed.done.flags, ICASH_DONE_END);
    CHECK_EQ_U64(t, parsed.commands, 4);
    CHECK(t, is_group(0, 9, "Напитки", 0));
    CHECK(t, is_item(1, &expected));
    CHECK(t, is_name(2, 41, "Лимонада", 0));
    CHECK(t, is_complete(3, 41, 1));
}

static void t_one_group_id_takes_the_whole_name_even_with_a_comma(ctest_t *t) {
    row_t spec = row("41");
    icashfx_session_open(&g_session);
    spec.names = "'Сокове, натурални'";
    (void)one(&spec);
    CHECK(t, is_group(0, 9, "Сокове, натурални", 0));
}

static void t_several_ids_take_names_split_at_commas_when_counts_match(ctest_t *t) {
    row_t spec = row("41");
    pos_put_item_t expected = item(41, 0, 650, 3);
    icashfx_session_open(&g_session);
    spec.groups = "' 3 , 7'";
    spec.names = "'Бира,  Наливна'";
    expected.groups[1] = 7;
    expected.n_groups = 2;
    (void)one(&spec);
    CHECK(t, is_group(0, 3, "Бира", 0));
    CHECK(t, is_group(1, 7, "Наливна", 0));
    CHECK(t, is_item(2, &expected));
}

static void t_a_name_count_mismatch_puts_no_group(ctest_t *t) {
    row_t spec = row("41");
    pos_put_item_t expected = item(41, 0, 650, 3);
    icashfx_parsed_t parsed;
    icashfx_session_open(&g_session);
    spec.groups = "'3,7'";
    spec.names = "'Бира'";
    expected.groups[1] = 7;
    expected.n_groups = 2;
    parsed = one(&spec);
    CHECK_EQ_U64(t, parsed.commands, 3);
    CHECK(t, is_item(0, &expected));
}

static void t_five_groups_are_cut_to_four(ctest_t *t) {
    row_t spec = row("41");
    pos_put_item_t expected = item(41, 0, 650, 1);
    icashfx_session_open(&g_session);
    spec.groups = "'1,2,3,4,5'";
    spec.names = "'А,Б,В,Г,Д'";
    expected.groups[1] = 2;
    expected.groups[2] = 3;
    expected.groups[3] = 4;
    expected.n_groups = 4;
    expected.flags = POS_FLAG_GROUPS_CUT;
    (void)one(&spec);
    CHECK(t, is_group(3, 4, "Г", 0));
    CHECK(t, is_item(4, &expected));
}

static void t_a_group_is_put_once_per_answer(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    row_t first_row = row("41"), second_row = row("52");
    icashfx_parsed_t parsed;
    icashfx_session_open(&g_session);
    begin(NULL);
    add(&first_row);
    add(&second_row);
    parsed = finish(&arg);
    CHECK_EQ_U64(t, parsed.commands, 6);
    CHECK(t, is_group(0, 9, "Напитки", 0));
    CHECK_EQ_U64(t, icashfx_command(3)->h.type, POS_PUT_ITEM);
}

static void t_name_and_inventory_are_cut_on_a_character_boundary(ctest_t *t) {
    row_t spec = row("41");
    pos_put_item_t expected = item(41, 0, 650, 9);
    icashfx_session_open(&g_session);
    spec.name = "'Голяма лимонада с мента и джинджифил'";
    spec.inv = "'1234567890123456789Ж'";
    spec.names = "'Безалкохолни напитки и сокове от плодове'";
    memcpy(expected.inv, "1234567890123456789", 19);
    expected.inv[19] = 0;
    expected.flags = POS_FLAG_INV_CUT;
    (void)one(&spec);
    CHECK(t, is_group(0, 9, "Безалкохолни напитки и сокове ", POS_FLAG_NAME_CUT));
    CHECK(t, is_item(1, &expected));
    CHECK(t, is_name(2, 41, "Голяма лимонада с мента и джин", POS_FLAG_NAME_CUT));
}

static int32_t price_of(const char *price) {
    row_t spec = row("41");
    pos_put_item_t put;
    spec.price = price;
    (void)one(&spec);
    if (icashfx_count() < 2 || !ev_get(icashfx_command(1), pos_type(POS_PUT_ITEM), &put, sizeof put)) return -999999;
    return put.price_cents;
}

static void t_prices_are_cents_rounded_half_away_from_zero(ctest_t *t) {
    icashfx_session_open(&g_session);
    CHECK_EQ_I64(t, price_of("'9.000000'"), 900);
    CHECK_EQ_I64(t, price_of("'0.005'"), 1);
    CHECK_EQ_I64(t, price_of("-0.005"), -1);
    CHECK_EQ_I64(t, price_of("12.34"), 1234);
    CHECK_EQ_I64(t, price_of("'99999999.99'"), INT32_MAX);
    CHECK_EQ_I64(t, price_of("'1e3'"), -999999);
}

static void t_a_deleted_item_is_put_with_status_one(ctest_t *t) {
    row_t spec = row("41");
    pos_put_item_t expected = item(41, 0, 650, 0);
    icashfx_session_open(&g_session);
    spec.status = "'Deleted'";
    spec.groups = "null";
    spec.forbid = "'1'";
    expected.status = POS_STATUS_DELETED;
    expected.forbid = 1;
    (void)one(&spec);
    CHECK(t, is_item(0, &expected));
}

static void t_ids_and_flags_may_be_strings_and_null_ids_are_zero(ctest_t *t) {
    row_t spec = row("'41'");
    pos_put_item_t expected = item(41, 0, 650, 9);
    icashfx_session_open(&g_session);
    spec.tax = "null";
    spec.unit = "'3'";
    expected.tax_group = 0;
    expected.unit = 3;
    (void)one(&spec);
    CHECK(t, is_item(1, &expected));
}

static void t_an_invalid_row_is_skipped_but_is_the_prev_of_the_next(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    row_t first_row = row("41"), second_row = row("45"), third_row = row("52");
    pos_put_item_t expected = item(52, 45, 650, 9);
    icashfx_parsed_t parsed;
    icashfx_session_open(&g_session);
    second_row.status = "'Archived'";
    begin("3");
    add(&first_row);
    add(&second_row);
    add(&third_row);
    parsed = finish(&arg);
    CHECK_EQ_U64(t, parsed.done.skipped, 1);
    CHECK_EQ_U64(t, parsed.done.put, 2);
    CHECK_EQ_U64(t, parsed.done.rows, 3);
    CHECK(t, is_item(3, &expected));
    CHECK(t, is_complete(5, 52, 2));
}

static void t_rows_missing_a_field_repeating_a_key_or_not_objects_are_skipped(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    row_t first_row = row("41"), second_row = row("42"), third_row = row("43");
    icashfx_parsed_t parsed;
    icashfx_session_open(&g_session);
    first_row.price = NULL;
    second_row.inv = "17";
    third_row.name = "'X','SaleItemName':'Y'";
    begin(NULL);
    add(&first_row);
    add(&second_row);
    add(&third_row);
    put(",7,null,[1]");
    parsed = finish(&arg);
    CHECK_EQ_U64(t, parsed.done.rows, 6);
    CHECK_EQ_U64(t, parsed.done.skipped, 6);
    CHECK_EQ_U64(t, parsed.done.put, 0);
    CHECK_EQ_U64(t, parsed.done.last_id, 43);
    CHECK_EQ_U64(t, parsed.commands, 1);
    CHECK(t, is_complete(0, 43, 0));
}

static void t_a_name_that_is_not_valid_text_is_skipped_alone(ctest_t *t) {
    row_t spec = row("41");
    icashfx_parsed_t parsed;
    icashfx_session_open(&g_session);
    spec.name = "'Лимо\\u0000нада'";
    parsed = one(&spec);
    CHECK_EQ_U64(t, parsed.done.put, 1);
    CHECK_EQ_U64(t, parsed.done.skipped, 1);
    CHECK_EQ_U64(t, parsed.commands, 3);
    CHECK_EQ_U64(t, icashfx_command(2)->h.type, POS_PULL_COMPLETE);
}

static void t_unsorted_rows_switch_gone_detection_off(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    row_t first_row = row("52"), second_row = row("41"), third_row = row("60");
    icashfx_parsed_t parsed;
    icashfx_session_open(&g_session);
    begin(NULL);
    add(&first_row);
    add(&second_row);
    add(&third_row);
    parsed = finish(&arg);
    CHECK_EQ_U64(t, parsed.done.flags, ICASH_DONE_END | ICASH_DONE_UNSORTED);
    CHECK(t, is_item_at(1, 52, 0));
    CHECK(t, is_item_at(3, 41, 41));
    CHECK(t, is_item_at(5, 60, 60));
    CHECK(t, is_complete(7, 60, 0));
}

static void t_a_later_page_after_a_break_stays_unsorted(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    row_t first_row = row("120");
    pos_put_item_t expected = item(120, 120, 650, 9);
    icashfx_parsed_t parsed;
    icashfx_session_open(&g_session);
    arg.offset = 100;
    arg.prev_id = 110;
    arg.count = 100;
    arg.flags = ICASH_ARG_UNSORTED;
    begin("101");
    add(&first_row);
    parsed = finish(&arg);
    CHECK(t, is_item(1, &expected));
    CHECK(t, is_complete(3, 120, 0));
    CHECK_EQ_U64(t, parsed.done.flags, ICASH_DONE_END | ICASH_DONE_UNSORTED);
}

static void hundred_rows(uint32_t first_id) {
    char pos_id[16];
    uint32_t index;
    for (index = 0; index < ICASH_PAGE_ROWS; index++) {
        row_t spec = row(pos_id);
        snprintf(pos_id, sizeof pos_id, "%u", (unsigned)(first_id + index));
        spec.groups = "null";
        add(&spec);
    }
}

static void t_a_full_page_is_not_the_end_unless_the_total_says_so(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    icashfx_parsed_t parsed;
    pos_put_item_t first = item(1, 0, 650, 0);
    icashfx_session_open(&g_session);
    begin("250");
    hundred_rows(1);
    parsed = finish(&arg);
    CHECK_EQ_U64(t, parsed.done.flags, 0);
    CHECK_EQ_U64(t, parsed.done.rows, 100);
    CHECK_EQ_U64(t, parsed.done.total, 250);
    CHECK_EQ_U64(t, parsed.done.put, 100);
    CHECK_EQ_U64(t, parsed.done.last_id, 100);
    CHECK_EQ_U64(t, parsed.commands, 200);
    CHECK(t, is_item(0, &first));
}

static void t_the_total_ends_a_full_last_page(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    icashfx_parsed_t parsed;
    pos_put_item_t first = item(201, 200, 650, 0);
    icashfx_session_open(&g_session);
    arg.offset = 200;
    arg.prev_id = 200;
    arg.count = 200;
    begin("'300'");
    hundred_rows(201);
    parsed = finish(&arg);
    CHECK_EQ_U64(t, parsed.done.flags, ICASH_DONE_END);
    CHECK(t, is_item(0, &first));
    CHECK(t, is_complete(200, 300, 300));
}

static void t_a_short_page_without_a_total_ends_the_pull_concluding_nothing(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    row_t first_row = row("205");
    icashfx_parsed_t parsed;
    icashfx_session_open(&g_session);
    arg.offset = 200;
    arg.prev_id = 200;
    arg.count = 200;
    begin(NULL);
    add(&first_row);
    parsed = finish(&arg);
    CHECK_EQ_U64(t, parsed.done.flags, ICASH_DONE_END);
    CHECK(t, is_complete(3, 205, 0));
    begin(NULL);
    parsed = finish(&arg);
    CHECK_EQ_U64(t, parsed.done.last_id, 200);
    CHECK(t, is_complete(0, 200, 0));
}

static void t_a_failed_command_stops_the_page_as_malformed(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    row_t first_row = row("41"), second_row = row("52");
    icashfx_parsed_t parsed;
    icashfx_session_open(&g_session);
    icashfx_fail_at(4);
    begin(NULL);
    add(&first_row);
    add(&second_row);
    parsed = finish(&arg);
    CHECK_EQ_U64(t, parsed.outcome, CLUB_NET_BAD_ANSWER);
    CHECK_EQ_U64(t, parsed.done.answer, ICASH_ANSWER_MALFORMED);
    CHECK_EQ_U64(t, parsed.done.put, 0);
    CHECK_EQ_U64(t, parsed.commands, 4);
}

CTEST_SUITE("icashwire_items",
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
             t_a_short_page_without_a_total_ends_the_pull_concluding_nothing},
            {"a_failed_command_stops_the_page_as_malformed", t_a_failed_command_stops_the_page_as_malformed})
