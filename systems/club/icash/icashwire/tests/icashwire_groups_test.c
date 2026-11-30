#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashwire/tests/icashfx.h"

enum { TEXT_BYTES = 160 };

static icash_session_t g_session;
static char g_quoted[TEXT_BYTES];
static char g_plain[TEXT_BYTES];

static icashfx_parsed_t one(const icashfx_group_row_t *row) {
    icash_arg_t arg = icashfx_arg();
    icashfx_session_open(&g_session);
    icashfx_groups_begin("1");
    icashfx_groups_add(row);
    return icashfx_groups_finish(&g_session, &arg);
}

static bool completed_at(size_t index, uint32_t last_group, uint32_t count) {
    pos_categories_complete_t complete = {last_group, count};
    return icashfx_command_is(index, POS_CATEGORIES_COMPLETE, &complete, sizeof complete);
}

static bool skipped_alone(const icashfx_group_row_t *row, uint32_t last_id) {
    icashfx_parsed_t parsed = one(row);
    return parsed.outcome == CLUB_NET_OK && parsed.done.skipped == 1 && parsed.done.put == 0 &&
           parsed.done.last_id == last_id && parsed.commands == 1 && completed_at(0, last_id, 0);
}

static bool listed_alone(const icashfx_group_row_t *row, const pos_group_t *name, const pos_put_category_t *put) {
    icashfx_parsed_t parsed = one(row);
    return parsed.outcome == CLUB_NET_OK && parsed.done.put == 1 && parsed.done.skipped == 0 && parsed.commands == 3 &&
           icashfx_listed_at(0, name, put) && completed_at(2, put->group, 1);
}

static bool listed_with(const icashfx_group_row_t *row, int32_t order, uint8_t flags) {
    pos_group_t name = icashfx_put_group(5, "Бира", 0);
    pos_put_category_t put = icashfx_put_category(5, 0, order, flags);
    return listed_alone(row, &name, &put);
}

static icashfx_group_row_t beer(void) {
    return icashfx_group_row("5", "'Бира'", "3");
}

static const char *letters(char *out, const char *prefix, const char *letter, size_t count, const char *suffix) {
    size_t index;
    out[0] = 0;
    strncat(out, prefix, TEXT_BYTES - 1u);
    for (index = 0; index < count; index++) strncat(out, letter, TEXT_BYTES - strlen(out) - 1u);
    strncat(out, suffix, TEXT_BYTES - strlen(out) - 1u);
    return out;
}

static void t_a_valid_row_puts_its_name_then_its_category(ctest_t *t) {
    icashfx_group_row_t row = beer();
    icashfx_parsed_t parsed = one(&row);
    icash_done_t done;
    pos_group_t name = icashfx_put_group(5, "Бира", 0);
    pos_put_category_t put = icashfx_put_category(5, 0, 3, 0);
    memset(&done, 0, sizeof done);
    done.rows = 1;
    done.total = 1;
    done.last_id = 5;
    done.put = 1;
    done.answer = ICASH_ANSWER_DATA;
    done.flags = ICASH_DONE_END;
    CHECK_EQ_U64(t, parsed.outcome, CLUB_NET_OK);
    CHECK(t, memcmp(&parsed.done, &done, sizeof done) == 0);
    CHECK_EQ_U64(t, parsed.commands, 3);
    CHECK(t, icashfx_listed_at(0, &name, &put));
    CHECK(t, completed_at(2, 5, 1));
}

static void t_ids_orders_and_stands_may_come_as_strings(ctest_t *t) {
    icashfx_group_row_t row = icashfx_group_row("'74'", "'Бира'", "'-4'");
    pos_group_t name = icashfx_put_group(74, "Бира", 0);
    pos_put_category_t put = icashfx_put_category(74, 0, -4, 0);
    row.stand = "'0'";
    CHECK(t, listed_alone(&row, &name, &put));
}

static void t_the_order_takes_the_whole_int32_range_and_null_is_zero(ctest_t *t) {
    icashfx_group_row_t row = beer();
    row.order = "2147483647";
    CHECK(t, listed_with(&row, INT32_MAX, 0));
    row.order = "-2147483648";
    CHECK(t, listed_with(&row, INT32_MIN, 0));
    row.order = "null";
    CHECK(t, listed_with(&row, 0, 0));
    row.order = "'007'";
    CHECK(t, listed_with(&row, 7, 0));
}

typedef enum { FIELD_ID, FIELD_NAME, FIELD_ORDER, FIELD_STAND, FIELD_STAND_NAME } field_t;

static icashfx_group_row_t beer_with(field_t field, const char *value) {
    icashfx_group_row_t row = beer();
    switch (field) {
    case FIELD_ID: row.id = value; break;
    case FIELD_NAME: row.name = value; break;
    case FIELD_ORDER: row.order = value; break;
    case FIELD_STAND: row.stand = value; break;
    default: row.stand_name = value; break;
    }
    return row;
}

static bool skipped_with(field_t field, const char *value, uint32_t last_id) {
    icashfx_group_row_t row = beer_with(field, value);
    return skipped_alone(&row, last_id);
}

static void t_each_invalid_field_skips_the_row(ctest_t *t) {
    CHECK(t, skipped_with(FIELD_ID, "0", 0));
    CHECK(t, skipped_with(FIELD_ID, "-5", 0));
    CHECK(t, skipped_with(FIELD_ID, "5.0", 0));
    CHECK(t, skipped_with(FIELD_ID, "'5x'", 0));
    CHECK(t, skipped_with(FIELD_ID, "null", 0));
    CHECK(t, skipped_with(FIELD_NAME, "17", 5));
    CHECK(t, skipped_with(FIELD_NAME, "null", 5));
    CHECK(t, skipped_with(FIELD_NAME, "'Би\\u0000ра'", 5));
    CHECK(t, skipped_with(FIELD_ORDER, "1.5", 5));
    CHECK(t, skipped_with(FIELD_ORDER, "'x'", 5));
    CHECK(t, skipped_with(FIELD_ORDER, "2147483648", 5));
    CHECK(t, skipped_with(FIELD_ORDER, "-2147483649", 5));
    CHECK(t, skipped_with(FIELD_ORDER, "'-'", 5));
    CHECK(t, skipped_with(FIELD_STAND, "-1", 5));
    CHECK(t, skipped_with(FIELD_STAND, "2147483648", 5));
    CHECK(t, skipped_with(FIELD_STAND, "'x'", 5));
    CHECK(t, skipped_with(FIELD_STAND_NAME, "7", 5));
}

static void t_a_missing_required_field_skips_the_row(ctest_t *t) {
    icashfx_group_row_t row = beer();
    CHECK(t, skipped_with(FIELD_ID, NULL, 0));
    CHECK(t, skipped_with(FIELD_NAME, NULL, 5));
    CHECK(t, skipped_with(FIELD_ORDER, NULL, 5));
    CHECK(t, skipped_with(FIELD_STAND, NULL, 5));
    row.stand_name = NULL;
    CHECK(t, listed_with(&row, 3, 0));
}

static void t_a_stand_name_without_a_stand_skips_the_row(ctest_t *t) {
    icashfx_group_row_t row = beer();
    row.stand_name = "'Бар'";
    CHECK(t, skipped_alone(&row, 5));
    row.stand_name = "''";
    CHECK(t, listed_with(&row, 3, 0));
}

static void t_a_repeated_field_skips_the_row(ctest_t *t) {
    icashfx_group_row_t row = beer();
    row.extra_key = "SaleItemGroupName";
    row.extra_value = "'Друго'";
    CHECK(t, skipped_alone(&row, 5));
    row.extra_key = "SaleItemGroupComment";
    row.extra_value = "''";
    CHECK(t, skipped_alone(&row, 5));
}

static void t_an_element_that_is_not_an_object_is_skipped(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    icashfx_group_row_t row = beer();
    icashfx_parsed_t parsed;
    pos_group_t name = icashfx_put_group(5, "Бира", 0);
    pos_put_category_t put = icashfx_put_category(5, 0, 3, 0);
    icashfx_session_open(&g_session);
    icashfx_groups_begin("3");
    icashfx_groups_element("5");
    icashfx_groups_element("[{'SaleItemGroupID':4}]");
    icashfx_groups_add(&row);
    parsed = icashfx_groups_finish(&g_session, &arg);
    CHECK_EQ_U64(t, parsed.done.rows, 3);
    CHECK_EQ_U64(t, parsed.done.skipped, 2);
    CHECK_EQ_U64(t, parsed.done.total, 3);
    CHECK(t, icashfx_listed_at(0, &name, &put));
    CHECK(t, completed_at(2, 5, 1));
}

static void t_a_name_at_the_byte_limit_is_kept_and_a_longer_one_is_cut(ctest_t *t) {
    icashfx_group_row_t row = beer();
    pos_group_t name = icashfx_put_group(5, letters(g_plain, "", "Ж", 28, ""), 0);
    pos_put_category_t put = icashfx_put_category(5, 0, 3, 0);
    row.name = letters(g_quoted, "'", "Ж", 28, "'");
    CHECK(t, listed_alone(&row, &name, &put));
    row.name = letters(g_quoted, "'", "Ж", 29, "'");
    name.flags = POS_FLAG_NAME_CUT;
    CHECK(t, listed_alone(&row, &name, &put));
    row.name = letters(g_quoted, "'A", "Ж", 28, "'");
    name = icashfx_put_group(5, letters(g_plain, "A", "Ж", 27, ""), POS_FLAG_NAME_CUT);
    CHECK(t, listed_alone(&row, &name, &put));
}

static void t_a_stand_name_is_cut_to_its_limit_and_a_stand_locks_the_group(ctest_t *t) {
    icashfx_group_row_t row = beer();
    pos_group_t name = icashfx_put_group(5, "Бира", 0);
    pos_put_category_t put = icashfx_put_category(5, 0, 3, POS_CATEGORY_FLAG_EXTRAS);
    row.stand = "3";
    row.stand_name = "'Бар'";
    put.stand = 3;
    memcpy(put.stand_name, "Бар", strlen("Бар"));
    CHECK(t, listed_alone(&row, &name, &put));
    row.stand_name = letters(g_quoted, "'", "Щ", 27, "'");
    letters(g_plain, "", "Щ", 26, "");
    memcpy(put.stand_name, g_plain, sizeof put.stand_name);
    put.flags = POS_CATEGORY_FLAG_EXTRAS | POS_CATEGORY_FLAG_STAND_CUT;
    CHECK(t, listed_alone(&row, &name, &put));
    row.stand_name = "null";
    memset(put.stand_name, 0, sizeof put.stand_name);
    put.flags = POS_CATEGORY_FLAG_EXTRAS;
    CHECK(t, listed_alone(&row, &name, &put));
}

static void t_a_comment_an_image_or_an_accounting_code_locks_the_group(ctest_t *t) {
    icashfx_group_row_t row = beer();
    size_t index;
    row.comment = "'Само вечер'";
    CHECK(t, listed_with(&row, 3, POS_CATEGORY_FLAG_EXTRAS));
    row.comment = "0";
    CHECK(t, listed_with(&row, 3, POS_CATEGORY_FLAG_EXTRAS));
    row.comment = "null";
    CHECK(t, listed_with(&row, 3, 0));
    row.image = "'group-5.png'";
    CHECK(t, listed_with(&row, 3, POS_CATEGORY_FLAG_EXTRAS));
    row.image = "''";
    CHECK(t, listed_with(&row, 3, 0));
    for (index = 0; index < 4; index++) {
        row = beer();
        row.bulmar[index] = "'602'";
        CHECK(t, listed_with(&row, 3, POS_CATEGORY_FLAG_EXTRAS));
    }
}

static bool unknown_field(const char *value, uint8_t flags) {
    icashfx_group_row_t row = beer();
    row.extra_key = "SaleItemGroupColor";
    row.extra_value = value;
    return listed_with(&row, 3, flags);
}

static void t_an_unknown_field_with_a_value_locks_the_group(ctest_t *t) {
    CHECK(t, unknown_field("'red'", POS_CATEGORY_FLAG_EXTRAS));
    CHECK(t, unknown_field("1", POS_CATEGORY_FLAG_EXTRAS));
    CHECK(t, unknown_field("'00'", POS_CATEGORY_FLAG_EXTRAS));
    CHECK(t, unknown_field("false", POS_CATEGORY_FLAG_EXTRAS));
    CHECK(t, unknown_field("{}", POS_CATEGORY_FLAG_EXTRAS));
    CHECK(t, unknown_field("[0]", POS_CATEGORY_FLAG_EXTRAS));
    CHECK(t, unknown_field("null", 0));
    CHECK(t, unknown_field("''", 0));
    CHECK(t, unknown_field("0", 0));
    CHECK(t, unknown_field("'0'", 0));
}

static void t_an_id_above_the_group_id_max_is_skipped(ctest_t *t) {
    icashfx_group_row_t row = icashfx_group_row("2147483648", "'Бира'", "3");
    pos_group_t name = icashfx_put_group(ICASH_GROUP_ID_MAX, "Бира", 0);
    pos_put_category_t put = icashfx_put_category(ICASH_GROUP_ID_MAX, 0, 3, 0);
    CHECK(t, skipped_alone(&row, 0));
    row.id = "'4294967295'";
    CHECK(t, skipped_alone(&row, 0));
    row.id = "2147483647";
    CHECK(t, listed_alone(&row, &name, &put));
}

static icashfx_parsed_t item_in(const char *groups) {
    static char doc[512];
    icash_arg_t arg = icashfx_arg();
    doc[0] = 0;
    strncat(doc, "{'status':1,'data':{'Data':[{'SaleItemID':41,'SaleItemStatus':'Normal','SaleItemForbidSales':0,"
                 "'SaleItemSellPrice':'6.50','SaleItemInventoryID':'1041','SaleItemName':'Лимонада','SaleItemGroupID':",
            sizeof doc - 1u);
    strncat(doc, groups, sizeof doc - strlen(doc) - 1u);
    strncat(doc, "}]}}", sizeof doc - strlen(doc) - 1u);
    icashfx_session_open(&g_session);
    return icashfx_parse(&g_session, ICASH_OP_ITEMS, &arg, doc);
}

static void t_an_item_naming_a_group_id_above_the_max_is_skipped(ctest_t *t) {
    icashfx_parsed_t parsed = item_in("'9,2147483648'");
    CHECK_EQ_U64(t, parsed.done.skipped, 1);
    CHECK_EQ_U64(t, parsed.done.put, 0);
    parsed = item_in("2147483648");
    CHECK_EQ_U64(t, parsed.done.skipped, 1);
    CHECK_EQ_U64(t, parsed.done.put, 0);
    parsed = item_in("'1,2,3,4,2147483648'");
    CHECK_EQ_U64(t, parsed.done.skipped, 1);
    parsed = item_in("'9,2147483647'");
    CHECK_EQ_U64(t, parsed.done.skipped, 0);
    CHECK_EQ_U64(t, parsed.done.put, 1);
    parsed = item_in("2147483647");
    CHECK_EQ_U64(t, parsed.done.put, 1);
}

CTEST_SUITE("icashwire_groups",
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
