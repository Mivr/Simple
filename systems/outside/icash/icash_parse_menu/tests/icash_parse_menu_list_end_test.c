#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_menu/tests/icash_parse_menu_bench.h"

enum { ROW_BYTES = 256, DOC_BYTES = 32768, FULL_PAGE = 100, SHORT_PAGE = 10 };

static char g_doc[DOC_BYTES];
static char g_row[ROW_BYTES];

static void put(const char *text) {
    strncat(g_doc, text, sizeof g_doc - strlen(g_doc) - 1u);
}

static void put_row(uint16_t operation, uint32_t number, bool first) {
    if (operation == ICASH_OP_ITEMS) {
        snprintf(g_row, sizeof g_row,
                 "%s{'SaleItemID':%u,'SaleItemStatus':'Normal','SaleItemForbidSales':0,'SaleItemSellPrice':'1.00',"
                 "'SaleItemInventoryID':'T%u','SaleItemName':'Чай'}",
                 first ? "" : ",", (unsigned)number, (unsigned)number);
    } else {
        snprintf(g_row, sizeof g_row,
                 "%s{'SaleItemGroupID':%u,'SaleItemGroupName':'Чай','SaleItemGroupStandID':null,'SaleItemGroupOrder':1}",
                 first ? "" : ",", (unsigned)number);
    }
    put(g_row);
}

static bench_parsed page(uint16_t operation, uint32_t rows, const char *total, const icash_arg *arg) {
    uint32_t index;
    g_doc[0] = 0;
    put("{'status':1,'data':{");
    if (total != NULL) put("'TotalRecords':");
    if (total != NULL) put(total);
    if (total != NULL) put(",");
    put("'Data':[");
    for (index = 0; index < rows; index++) put_row(operation, arg->offset + index + 1u, index == 0);
    put("]}}");
    return menu_bench_parse(operation, arg, g_doc);
}

static icash_arg window_at(uint32_t offset) {
    icash_arg arg = menu_bench_arg();
    arg.offset = offset;
    arg.prev_id = offset;
    arg.count = offset;
    return arg;
}

static bool completed_at(uint16_t operation, uint32_t index, uint32_t last, uint32_t count) {
    uint32_t expected[2] = {last, count};
    uint16_t type = operation == ICASH_OP_ITEMS ? OUTSIDE_FOREIGN_POS_PULL_COMPLETE : OUTSIDE_FOREIGN_POS_CATEGORIES_COMPLETE;
    return index + 1u == menu_bench_count() && bench_command_is(index, type, expected, sizeof expected);
}

static bool continued(const bench_parsed *parsed, uint32_t rows, uint32_t last_id) {
    return parsed->outcome == OUTCALL_OUTCOME_OK && parsed->done.answer == ICASH_ANSWER_DATA && parsed->done.flags == 0 &&
           parsed->done.rows == rows && parsed->done.put == rows && parsed->done.last_id == last_id &&
           parsed->commands == 2u * rows;
}

typedef struct page_end {
    uint32_t rows;
    uint32_t last;
    uint32_t count;
} page_end;

static bool ended(const bench_parsed *parsed, uint16_t operation, page_end end) {
    return parsed->outcome == OUTCALL_OUTCOME_OK && parsed->done.flags == ICASH_DONE_END && parsed->done.rows == end.rows &&
           completed_at(operation, 2u * end.rows, end.last, end.count);
}

static bool full_page_with_a_larger_total_continues(uint16_t operation) {
    icash_arg arg = window_at(0);
    bench_parsed parsed = page(operation, FULL_PAGE, "250", &arg);
    return continued(&parsed, FULL_PAGE, FULL_PAGE);
}

static bool short_pages_continue_from_offset_plus_rows_until_the_total(uint16_t operation) {
    icash_arg arg = window_at(0);
    bench_parsed parsed = page(operation, SHORT_PAGE, "25", &arg);
    if (!continued(&parsed, SHORT_PAGE, SHORT_PAGE)) return false;
    arg = window_at(arg.offset + parsed.done.rows);
    parsed = page(operation, SHORT_PAGE, "25", &arg);
    if (!continued(&parsed, SHORT_PAGE, 2u * SHORT_PAGE)) return false;
    arg = window_at(arg.offset + parsed.done.rows);
    parsed = page(operation, 5, "25", &arg);
    return ended(&parsed, operation, (page_end){5, 25, 25});
}

static bool without_a_usable_total_nothing_is_concluded(uint16_t operation, const char *total) {
    icash_arg arg = window_at(20);
    bench_parsed parsed = page(operation, 5, total, &arg);
    if (!ended(&parsed, operation, (page_end){5, 25, 0})) return false;
    arg = window_at(0);
    parsed = page(operation, FULL_PAGE, total, &arg);
    return continued(&parsed, FULL_PAGE, FULL_PAGE);
}

static bool a_total_below_the_rows_seen_concludes_nothing(uint16_t operation) {
    icash_arg arg = window_at(20);
    bench_parsed parsed = page(operation, SHORT_PAGE, "25", &arg);
    return ended(&parsed, operation, (page_end){SHORT_PAGE, 30, 0});
}

static bool an_empty_page_before_the_total_fails_the_pull(uint16_t operation) {
    icash_arg arg = window_at(20);
    bench_parsed parsed = page(operation, 0, "30", &arg);
    icash_done zero;
    memset(&zero, 0, sizeof zero);
    zero.answer = ICASH_ANSWER_MALFORMED;
    if (parsed.outcome != OUTCALL_OUTCOME_BAD_ANSWER || parsed.commands != 0) return false;
    if (memcmp(&parsed.done, &zero, sizeof zero) != 0) return false;
    arg = window_at(30);
    parsed = page(operation, 0, "30", &arg);
    return ended(&parsed, operation, (page_end){0, 30, 30});
}

static void t_a_full_page_with_a_larger_total_continues(ctest_t *test) {
    CHECK(test, full_page_with_a_larger_total_continues(ICASH_OP_ITEMS));
    CHECK(test, full_page_with_a_larger_total_continues(ICASH_OP_GROUPS));
}

static void t_short_pages_continue_from_offset_plus_rows_until_the_total(ctest_t *test) {
    CHECK(test, short_pages_continue_from_offset_plus_rows_until_the_total(ICASH_OP_ITEMS));
    CHECK(test, short_pages_continue_from_offset_plus_rows_until_the_total(ICASH_OP_GROUPS));
}

static void t_a_missing_or_unreadable_total_concludes_nothing(ctest_t *test) {
    static const char *const totals[] = {NULL, "null", "'x'", "-5", "1.5", "'25 '", "{}"};
    uint32_t index;
    for (index = 0; index < sizeof totals / sizeof totals[0]; index++) {
        CHECK(test, without_a_usable_total_nothing_is_concluded(ICASH_OP_ITEMS, totals[index]));
        CHECK(test, without_a_usable_total_nothing_is_concluded(ICASH_OP_GROUPS, totals[index]));
    }
}

static void t_a_total_below_the_rows_already_seen_concludes_nothing(ctest_t *test) {
    CHECK(test, a_total_below_the_rows_seen_concludes_nothing(ICASH_OP_ITEMS));
    CHECK(test, a_total_below_the_rows_seen_concludes_nothing(ICASH_OP_GROUPS));
}

static void t_an_empty_page_before_the_total_fails_the_pull(ctest_t *test) {
    CHECK(test, an_empty_page_before_the_total_fails_the_pull(ICASH_OP_ITEMS));
    CHECK(test, an_empty_page_before_the_total_fails_the_pull(ICASH_OP_GROUPS));
}

CTEST_SUITE("icash_parse_menu_list_end",
            {"a_full_page_with_a_larger_total_continues", t_a_full_page_with_a_larger_total_continues},
            {"short_pages_continue_from_offset_plus_rows_until_the_total",
             t_short_pages_continue_from_offset_plus_rows_until_the_total},
            {"a_missing_or_unreadable_total_concludes_nothing", t_a_missing_or_unreadable_total_concludes_nothing},
            {"a_total_below_the_rows_already_seen_concludes_nothing",
             t_a_total_below_the_rows_already_seen_concludes_nothing},
            {"an_empty_page_before_the_total_fails_the_pull", t_an_empty_page_before_the_total_fails_the_pull})
