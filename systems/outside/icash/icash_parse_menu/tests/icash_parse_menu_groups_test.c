#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_menu/tests/icash_parse_menu_bench.h"

enum { TEXT_BYTES = 160 };

static char g_quoted[TEXT_BYTES];
static char g_plain[TEXT_BYTES];

static bench_parsed one(const bench_group *row) {
    icash_arg arg = menu_bench_arg();
    bench_groups_begin("1");
    bench_groups_add(row);
    return bench_groups_finish(&arg);
}

static bool completed_at(uint32_t index, uint32_t last_group, uint32_t count) {
    pos_categories_complete complete = {last_group, count};
    return bench_command_is(index, OUTSIDE_FOREIGN_POS_CATEGORIES_COMPLETE, &complete, sizeof complete);
}

static bool skipped_alone(const bench_group *row, uint32_t last_id) {
    bench_parsed parsed = one(row);
    return parsed.outcome == OUTCALL_OUTCOME_OK && parsed.done.skipped == 1 && parsed.done.put == 0 &&
           parsed.done.last_id == last_id && parsed.commands == 1 && completed_at(0, last_id, 0);
}

static bool listed_alone(const bench_group *row, const pos_group *name, const pos_put_category *put) {
    bench_parsed parsed = one(row);
    return parsed.outcome == OUTCALL_OUTCOME_OK && parsed.done.put == 1 && parsed.done.skipped == 0 && parsed.commands == 3 &&
           bench_listed_at(0, name, put) && completed_at(2, put->group, 1);
}

static bool listed_with(const bench_group *row, int32_t order, uint8_t flags) {
    pos_group name = menu_bench_put_group(5, "Бира", 0);
    pos_put_category put = bench_put_category(5, 0, order, flags);
    return listed_alone(row, &name, &put);
}

static bench_group beer(void) {
    return bench_group_row("5", "'Бира'", "3");
}

static const char *letters(char *out, const char *prefix, const char *letter, uint32_t count) {
    const char *suffix = prefix[0] == '\'' ? "'" : "";
    uint32_t index;
    out[0] = 0;
    strncat(out, prefix, TEXT_BYTES - 1u);
    for (index = 0; index < count; index++) strncat(out, letter, TEXT_BYTES - strlen(out) - 1u);
    strncat(out, suffix, TEXT_BYTES - strlen(out) - 1u);
    return out;
}

static void t_a_valid_row_puts_its_name_then_its_category(ctest_t *test) {
    bench_group row = beer();
    bench_parsed parsed = one(&row);
    icash_done done;
    pos_group name = menu_bench_put_group(5, "Бира", 0);
    pos_put_category put = bench_put_category(5, 0, 3, 0);
    memset(&done, 0, sizeof done);
    done.rows = 1;
    done.total = 1;
    done.last_id = 5;
    done.put = 1;
    done.answer = ICASH_ANSWER_DATA;
    done.flags = ICASH_DONE_END;
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK(test, memcmp(&parsed.done, &done, sizeof done) == 0);
    CHECK_EQ_U64(test, parsed.commands, 3);
    CHECK(test, bench_listed_at(0, &name, &put));
    CHECK(test, completed_at(2, 5, 1));
}

static void t_ids_orders_and_stands_may_come_as_strings(ctest_t *test) {
    bench_group row = bench_group_row("'74'", "'Бира'", "'-4'");
    pos_group name = menu_bench_put_group(74, "Бира", 0);
    pos_put_category put = bench_put_category(74, 0, -4, 0);
    row.stand = "'0'";
    CHECK(test, listed_alone(&row, &name, &put));
}

static void t_the_order_takes_the_whole_int32_range_and_null_is_zero(ctest_t *test) {
    bench_group row = beer();
    row.order = "2147483647";
    CHECK(test, listed_with(&row, INT32_MAX, 0));
    row.order = "-2147483648";
    CHECK(test, listed_with(&row, INT32_MIN, 0));
    row.order = "null";
    CHECK(test, listed_with(&row, 0, 0));
    row.order = "'007'";
    CHECK(test, listed_with(&row, 7, 0));
}

typedef enum { FIELD_ID, FIELD_NAME, FIELD_ORDER, FIELD_STAND, FIELD_STAND_NAME } field_t;

static bench_group beer_with(field_t field, const char *value) {
    bench_group row = beer();
    switch (field) {
    case FIELD_ID: row.group_id = value; break;
    case FIELD_NAME: row.name = value; break;
    case FIELD_ORDER: row.order = value; break;
    case FIELD_STAND: row.stand = value; break;
    default: row.stand_name = value; break;
    }
    return row;
}

static bool skipped_with(field_t field, const char *value, uint32_t last_id) {
    bench_group row = beer_with(field, value);
    return skipped_alone(&row, last_id);
}

typedef struct invalid_case {
    field_t field;
    const char *value;
    uint32_t last_id;
} invalid_case;

static const invalid_case invalid_cases[] = {
    {FIELD_ID, "0", 0},
    {FIELD_ID, "-5", 0},
    {FIELD_ID, "5.0", 0},
    {FIELD_ID, "'5x'", 0},
    {FIELD_ID, "null", 0},
    {FIELD_NAME, "17", 5},
    {FIELD_NAME, "null", 5},
    {FIELD_NAME, "'Би\\u0000ра'", 5},
    {FIELD_ORDER, "1.5", 5},
    {FIELD_ORDER, "'x'", 5},
    {FIELD_ORDER, "2147483648", 5},
    {FIELD_ORDER, "-2147483649", 5},
    {FIELD_ORDER, "'-'", 5},
    {FIELD_STAND, "-1", 5},
    {FIELD_STAND, "2147483648", 5},
    {FIELD_STAND, "'x'", 5},
    {FIELD_STAND_NAME, "7", 5},
};

static void t_each_invalid_field_skips_the_row(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof invalid_cases / sizeof invalid_cases[0]; index++) {
        const invalid_case *entry = &invalid_cases[index];
        CHECK(test, skipped_with(entry->field, entry->value, entry->last_id));
    }
}

static void t_a_missing_required_field_skips_the_row(ctest_t *test) {
    bench_group row = beer();
    CHECK(test, skipped_with(FIELD_ID, NULL, 0));
    CHECK(test, skipped_with(FIELD_NAME, NULL, 5));
    CHECK(test, skipped_with(FIELD_ORDER, NULL, 5));
    CHECK(test, skipped_with(FIELD_STAND, NULL, 5));
    row.stand_name = NULL;
    CHECK(test, listed_with(&row, 3, 0));
}

static void t_a_stand_name_without_a_stand_skips_the_row(ctest_t *test) {
    bench_group row = beer();
    row.stand_name = "'Бар'";
    CHECK(test, skipped_alone(&row, 5));
    row.stand_name = "''";
    CHECK(test, listed_with(&row, 3, 0));
}

static void t_a_repeated_field_skips_the_row(ctest_t *test) {
    bench_group row = beer();
    row.extra_key = "SaleItemGroupName";
    row.extra_value = "'Друго'";
    CHECK(test, skipped_alone(&row, 5));
    row.extra_key = "SaleItemGroupComment";
    row.extra_value = "''";
    CHECK(test, skipped_alone(&row, 5));
}

static void t_an_element_that_is_not_an_object_is_skipped(ctest_t *test) {
    icash_arg arg = menu_bench_arg();
    bench_group row = beer();
    bench_parsed parsed;
    pos_group name = menu_bench_put_group(5, "Бира", 0);
    pos_put_category put = bench_put_category(5, 0, 3, 0);
    bench_groups_begin("3");
    bench_groups_element("5");
    bench_groups_element("[{'SaleItemGroupID':4}]");
    bench_groups_add(&row);
    parsed = bench_groups_finish(&arg);
    CHECK_EQ_U64(test, parsed.done.rows, 3);
    CHECK_EQ_U64(test, parsed.done.skipped, 2);
    CHECK_EQ_U64(test, parsed.done.total, 3);
    CHECK(test, bench_listed_at(0, &name, &put));
    CHECK(test, completed_at(2, 5, 1));
}

static void t_a_name_at_the_byte_limit_is_kept_and_a_longer_one_is_cut(ctest_t *test) {
    bench_group row = beer();
    pos_group name = menu_bench_put_group(5, letters(g_plain, "", "Ж", 28), 0);
    pos_put_category put = bench_put_category(5, 0, 3, 0);
    row.name = letters(g_quoted, "'", "Ж", 28);
    CHECK(test, listed_alone(&row, &name, &put));
    row.name = letters(g_quoted, "'", "Ж", 29);
    name.flags = POS_FLAG_NAME_CUT;
    CHECK(test, listed_alone(&row, &name, &put));
    row.name = letters(g_quoted, "'A", "Ж", 28);
    name = menu_bench_put_group(5, letters(g_plain, "A", "Ж", 27), POS_FLAG_NAME_CUT);
    CHECK(test, listed_alone(&row, &name, &put));
}

static void t_a_stand_name_is_cut_to_its_limit_and_a_stand_locks_the_group(ctest_t *test) {
    bench_group row = beer();
    pos_group name = menu_bench_put_group(5, "Бира", 0);
    pos_put_category put = bench_put_category(5, 0, 3, POS_CATEGORY_FLAG_EXTRAS);
    row.stand = "3";
    row.stand_name = "'Бар'";
    put.stand = 3;
    memcpy(put.stand_name, "Бар", strlen("Бар"));
    CHECK(test, listed_alone(&row, &name, &put));
    row.stand_name = letters(g_quoted, "'", "Щ", 27);
    letters(g_plain, "", "Щ", 26);
    memcpy(put.stand_name, g_plain, sizeof put.stand_name);
    put.flags = POS_CATEGORY_FLAG_EXTRAS | POS_CATEGORY_FLAG_STAND_CUT;
    CHECK(test, listed_alone(&row, &name, &put));
    row.stand_name = "null";
    memset(put.stand_name, 0, sizeof put.stand_name);
    put.flags = POS_CATEGORY_FLAG_EXTRAS;
    CHECK(test, listed_alone(&row, &name, &put));
}

static void t_a_comment_an_image_or_an_accounting_code_locks_the_group(ctest_t *test) {
    bench_group row = beer();
    uint32_t index;
    row.comment = "'Само вечер'";
    CHECK(test, listed_with(&row, 3, POS_CATEGORY_FLAG_EXTRAS));
    row.comment = "0";
    CHECK(test, listed_with(&row, 3, POS_CATEGORY_FLAG_EXTRAS));
    row.comment = "null";
    CHECK(test, listed_with(&row, 3, 0));
    row.image = "'group-5.png'";
    CHECK(test, listed_with(&row, 3, POS_CATEGORY_FLAG_EXTRAS));
    row.image = "''";
    CHECK(test, listed_with(&row, 3, 0));
    for (index = 0; index < 4; index++) {
        row = beer();
        row.bulmar[index] = "'602'";
        CHECK(test, listed_with(&row, 3, POS_CATEGORY_FLAG_EXTRAS));
    }
}

static bool unknown_field(const char *value, uint8_t flags) {
    bench_group row = beer();
    row.extra_key = "SaleItemGroupColor";
    row.extra_value = value;
    return listed_with(&row, 3, flags);
}

typedef struct unknown_case {
    const char *value;
    uint8_t flags;
} unknown_case;

static const unknown_case unknown_cases[] = {
    {"'red'", POS_CATEGORY_FLAG_EXTRAS},
    {"1", POS_CATEGORY_FLAG_EXTRAS},
    {"'00'", POS_CATEGORY_FLAG_EXTRAS},
    {"false", POS_CATEGORY_FLAG_EXTRAS},
    {"{}", POS_CATEGORY_FLAG_EXTRAS},
    {"[0]", POS_CATEGORY_FLAG_EXTRAS},
    {"null", 0},
    {"''", 0},
    {"0", 0},
    {"'0'", 0},
};

static void t_an_unknown_field_with_a_value_locks_the_group(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof unknown_cases / sizeof unknown_cases[0]; index++) {
        CHECK(test, unknown_field(unknown_cases[index].value, unknown_cases[index].flags));
    }
}

static void t_an_id_above_the_group_id_max_is_skipped(ctest_t *test) {
    bench_group row = bench_group_row("2147483648", "'Бира'", "3");
    pos_group name = menu_bench_put_group(ICASH_PARSE_MENU_GROUP_ID_MAX, "Бира", 0);
    pos_put_category put = bench_put_category(ICASH_PARSE_MENU_GROUP_ID_MAX, 0, 3, 0);
    CHECK(test, skipped_alone(&row, 0));
    row.group_id = "'4294967295'";
    CHECK(test, skipped_alone(&row, 0));
    row.group_id = "2147483647";
    CHECK(test, listed_alone(&row, &name, &put));
}

static bench_parsed item_in(const char *groups) {
    static char doc[512];
    icash_arg arg = menu_bench_arg();
    doc[0] = 0;
    strncat(doc, "{'status':1,'data':{'Data':[{'SaleItemID':41,'SaleItemStatus':'Normal','SaleItemForbidSales':0,"
                 "'SaleItemSellPrice':'6.50','SaleItemInventoryID':'1041','SaleItemName':'Лимонада','SaleItemGroupID':",
            sizeof doc - 1u);
    strncat(doc, groups, sizeof doc - strlen(doc) - 1u);
    strncat(doc, "}]}}", sizeof doc - strlen(doc) - 1u);
    return menu_bench_parse(ICASH_OP_ITEMS, &arg, doc);
}

static void t_an_item_naming_a_group_id_above_the_max_is_skipped(ctest_t *test) {
    bench_parsed parsed = item_in("'9,2147483648'");
    CHECK_EQ_U64(test, parsed.done.skipped, 1);
    CHECK_EQ_U64(test, parsed.done.put, 0);
    parsed = item_in("2147483648");
    CHECK_EQ_U64(test, parsed.done.skipped, 1);
    CHECK_EQ_U64(test, parsed.done.put, 0);
    parsed = item_in("'1,2,3,4,2147483648'");
    CHECK_EQ_U64(test, parsed.done.skipped, 1);
    parsed = item_in("'9,2147483647'");
    CHECK_EQ_U64(test, parsed.done.skipped, 0);
    CHECK_EQ_U64(test, parsed.done.put, 1);
    parsed = item_in("2147483647");
    CHECK_EQ_U64(test, parsed.done.put, 1);
}

CTEST_SUITE("icash_parse_menu_groups",
            {"a_valid_row_puts_its_name_then_its_category", t_a_valid_row_puts_its_name_then_its_category},
            {"ids_orders_and_stands_may_come_as_strings", t_ids_orders_and_stands_may_come_as_strings},
            {"the_order_takes_the_whole_int32_range_and_null_is_zero",
             t_the_order_takes_the_whole_int32_range_and_null_is_zero},
            {"each_invalid_field_skips_the_row", t_each_invalid_field_skips_the_row},
            {"a_missing_required_field_skips_the_row", t_a_missing_required_field_skips_the_row},
            {"a_stand_name_without_a_stand_skips_the_row", t_a_stand_name_without_a_stand_skips_the_row},
            {"a_repeated_field_skips_the_row", t_a_repeated_field_skips_the_row},
            {"an_element_that_is_not_an_object_is_skipped", t_an_element_that_is_not_an_object_is_skipped},
            {"a_name_at_the_byte_limit_is_kept_and_a_longer_one_is_cut",
             t_a_name_at_the_byte_limit_is_kept_and_a_longer_one_is_cut},
            {"a_stand_name_is_cut_to_its_limit_and_a_stand_locks_the_group",
             t_a_stand_name_is_cut_to_its_limit_and_a_stand_locks_the_group},
            {"a_comment_an_image_or_an_accounting_code_locks_the_group",
             t_a_comment_an_image_or_an_accounting_code_locks_the_group},
            {"an_unknown_field_with_a_value_locks_the_group", t_an_unknown_field_with_a_value_locks_the_group},
            {"an_id_above_the_group_id_max_is_skipped", t_an_id_above_the_group_id_max_is_skipped},
            {"an_item_naming_a_group_id_above_the_max_is_skipped", t_an_item_naming_a_group_id_above_the_max_is_skipped})
