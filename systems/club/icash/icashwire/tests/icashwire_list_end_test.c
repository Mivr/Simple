#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashwire/tests/icashfx.h"

enum { ROW_BYTES = 256, DOC_BYTES = 32768, FULL_PAGE = 100, SHORT_PAGE = 10 };

static icash_session_t g_session;
static char g_doc[DOC_BYTES];
static char g_row[ROW_BYTES];

static void put(const char *text) {
    strncat(g_doc, text, sizeof g_doc - strlen(g_doc) - 1u);
}

static void put_row(uint16_t operation, uint32_t id, bool first) {
    if (operation == ICASH_OP_ITEMS) {
        snprintf(g_row, sizeof g_row,
                 "%s{'SaleItemID':%u,'SaleItemStatus':'Normal','SaleItemForbidSales':0,'SaleItemSellPrice':'1.00',"
                 "'SaleItemInventoryID':'T%u','SaleItemName':'Чай'}",
                 first ? "" : ",", (unsigned)id, (unsigned)id);
    } else {
        snprintf(g_row, sizeof g_row,
                 "%s{'SaleItemGroupID':%u,'SaleItemGroupName':'Чай','SaleItemGroupStandID':null,'SaleItemGroupOrder':1}",
                 first ? "" : ",", (unsigned)id);
    }
    put(g_row);
}

static icashfx_parsed_t page(uint16_t operation, uint32_t rows, const char *total, const icash_arg_t *arg) {
    uint32_t index;
    g_doc[0] = 0;
    put("{'status':1,'data':{");
    if (total != NULL) put("'TotalRecords':");
    if (total != NULL) put(total);
    if (total != NULL) put(",");
    put("'Data':[");
    for (index = 0; index < rows; index++) put_row(operation, arg->offset + index + 1u, index == 0);
    put("]}}");
    icashfx_session_open(&g_session);
    return icashfx_parse(&g_session, operation, arg, g_doc);
}

static icash_arg_t at(uint32_t offset) {
    icash_arg_t arg = icashfx_arg();
    arg.offset = offset;
    arg.prev_id = offset;
    arg.count = offset;
    return arg;
}

static bool completed_at(uint16_t operation, size_t index, uint32_t last, uint32_t count) {
    uint32_t expected[2] = {last, count};
    uint16_t type = operation == ICASH_OP_ITEMS ? POS_PULL_COMPLETE : POS_CATEGORIES_COMPLETE;
    return index + 1u == icashfx_count() && icashfx_command_is(index, type, expected, sizeof expected);
}

static bool continued(const icashfx_parsed_t *parsed, uint32_t rows, uint32_t last_id) {
    return parsed->outcome == CLUB_NET_OK && parsed->done.answer == ICASH_ANSWER_DATA && parsed->done.flags == 0 &&
           parsed->done.rows == rows && parsed->done.put == rows && parsed->done.last_id == last_id &&
           parsed->commands == 2u * rows;
}

static bool ended(const icashfx_parsed_t *parsed, uint16_t operation, uint32_t rows, uint32_t last, uint32_t count) {
    return parsed->outcome == CLUB_NET_OK && parsed->done.flags == ICASH_DONE_END && parsed->done.rows == rows &&
           completed_at(operation, 2u * rows, last, count);
}

static bool full_page_with_a_larger_total_continues(uint16_t operation) {
    icash_arg_t arg = at(0);
    icashfx_parsed_t parsed = page(operation, FULL_PAGE, "250", &arg);
    return continued(&parsed, FULL_PAGE, FULL_PAGE);
}

static bool short_pages_continue_from_offset_plus_rows_until_the_total(uint16_t operation) {
    icash_arg_t arg = at(0);
    icashfx_parsed_t parsed = page(operation, SHORT_PAGE, "25", &arg);
    if (!continued(&parsed, SHORT_PAGE, SHORT_PAGE)) return false;
    arg = at(arg.offset + parsed.done.rows);
    parsed = page(operation, SHORT_PAGE, "25", &arg);
    if (!continued(&parsed, SHORT_PAGE, 2u * SHORT_PAGE)) return false;
    arg = at(arg.offset + parsed.done.rows);
    parsed = page(operation, 5, "25", &arg);
    return ended(&parsed, operation, 5, 25, 25);
}

static bool without_a_usable_total_nothing_is_concluded(uint16_t operation, const char *total) {
    icash_arg_t arg = at(20);
    icashfx_parsed_t parsed = page(operation, 5, total, &arg);
    if (!ended(&parsed, operation, 5, 25, 0)) return false;
    arg = at(0);
    parsed = page(operation, FULL_PAGE, total, &arg);
    return continued(&parsed, FULL_PAGE, FULL_PAGE);
}

static bool a_total_below_the_rows_seen_concludes_nothing(uint16_t operation) {
    icash_arg_t arg = at(20);
    icashfx_parsed_t parsed = page(operation, SHORT_PAGE, "25", &arg);
    return ended(&parsed, operation, SHORT_PAGE, 30, 0);
}

static bool an_empty_page_before_the_total_fails_the_pull(uint16_t operation) {
    icash_arg_t arg = at(20);
    icashfx_parsed_t parsed = page(operation, 0, "30", &arg);
    icash_done_t zero;
    memset(&zero, 0, sizeof zero);
    zero.answer = ICASH_ANSWER_MALFORMED;
    if (parsed.outcome != CLUB_NET_BAD_ANSWER || parsed.commands != 0) return false;
    if (memcmp(&parsed.done, &zero, sizeof zero) != 0) return false;
    arg = at(30);
    parsed = page(operation, 0, "30", &arg);
    return ended(&parsed, operation, 0, 30, 30);
}

static void t_a_full_page_with_a_larger_total_continues(ctest_t *t) {
    CHECK(t, full_page_with_a_larger_total_continues(ICASH_OP_ITEMS));
    CHECK(t, full_page_with_a_larger_total_continues(ICASH_OP_GROUPS));
}

static void t_short_pages_continue_from_offset_plus_rows_until_the_total(ctest_t *t) {
    CHECK(t, short_pages_continue_from_offset_plus_rows_until_the_total(ICASH_OP_ITEMS));
    CHECK(t, short_pages_continue_from_offset_plus_rows_until_the_total(ICASH_OP_GROUPS));
}

static void t_a_missing_or_unreadable_total_concludes_nothing(ctest_t *t) {
    static const char *const totals[] = {NULL, "null", "'x'", "-5", "1.5", "'25 '", "{}"};
    size_t index;
    for (index = 0; index < sizeof totals / sizeof totals[0]; index++) {
        CHECK(t, without_a_usable_total_nothing_is_concluded(ICASH_OP_ITEMS, totals[index]));
        CHECK(t, without_a_usable_total_nothing_is_concluded(ICASH_OP_GROUPS, totals[index]));
    }
}

static void t_a_total_below_the_rows_already_seen_concludes_nothing(ctest_t *t) {
    CHECK(t, a_total_below_the_rows_seen_concludes_nothing(ICASH_OP_ITEMS));
    CHECK(t, a_total_below_the_rows_seen_concludes_nothing(ICASH_OP_GROUPS));
}

static void t_an_empty_page_before_the_total_fails_the_pull(ctest_t *t) {
    CHECK(t, an_empty_page_before_the_total_fails_the_pull(ICASH_OP_ITEMS));
    CHECK(t, an_empty_page_before_the_total_fails_the_pull(ICASH_OP_GROUPS));
}

CTEST_SUITE("icashwire_list_end",
            {"a_full_page_with_a_larger_total_continues", t_a_full_page_with_a_larger_total_continues},
            {"short_pages_continue_from_offset_plus_rows_until_the_total",
             t_short_pages_continue_from_offset_plus_rows_until_the_total},
            {"a_missing_or_unreadable_total_concludes_nothing", t_a_missing_or_unreadable_total_concludes_nothing},
            {"a_total_below_the_rows_already_seen_concludes_nothing",
             t_a_total_below_the_rows_already_seen_concludes_nothing},
            {"an_empty_page_before_the_total_fails_the_pull", t_an_empty_page_before_the_total_fails_the_pull})
