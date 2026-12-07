#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthend/tests/monthend_world.h"

static monthend_months months;

static const char *const k_items[] = {
    "statements", "fiscal", "invoices", "bank_matched", "cash", "shifts", "paper_invoices_scanned",
    "undocumented_reviewed", "package_sent",
};

static const char *const k_classes[] = {
    "none", "stock", "rent", "utilities", "security", "services", "marketing", "equipment", "fees", "other",
};

static void t_every_item_has_its_tool_word_both_ways(ctest_t *test) {
    for (uint8_t item = BOOKS_ITEM_STATEMENTS; item <= MONTHEND_ITEMS; item++) {
        uint8_t found = 0;
        CHECK(test, world_is(monthend_item_name(item), k_items[item - 1]));
        CHECK(test, monthend_item_from_name(core_str_from_cstr(k_items[item - 1]), &found));
        CHECK_EQ_U64(test, found, item);
    }
    CHECK_EQ_U64(test, monthend_item_name(0).len, 0);
    CHECK_EQ_U64(test, monthend_item_name(MONTHEND_ITEMS + 1).len, 0);
}

static void t_every_class_has_its_tool_word_both_ways(ctest_t *test) {
    for (uint8_t class_kind = BOOKS_CLASS_NONE; class_kind <= MONTHEND_CLASSES; class_kind++) {
        uint8_t found = 0xFF;
        CHECK(test, world_is(monthend_class_name(class_kind), k_classes[class_kind]));
        CHECK(test, monthend_class_from_name(core_str_from_cstr(k_classes[class_kind]), &found));
        CHECK_EQ_U64(test, found, class_kind);
    }
    CHECK_EQ_U64(test, monthend_class_name(MONTHEND_CLASSES + 1).len, 0);
}

static void t_unknown_words_are_refused_and_leave_the_output(ctest_t *test) {
    core_str_t nothing = {NULL, 0};
    uint8_t found = 77;
    CHECK(test, !monthend_item_from_name(core_str_from_cstr("Statements"), &found));
    CHECK(test, !monthend_item_from_name(core_str_from_cstr("statement"), &found));
    CHECK(test, !monthend_item_from_name(core_str_from_cstr(""), &found));
    CHECK(test, !monthend_item_from_name(nothing, &found));
    CHECK(test, !monthend_item_from_name(core_str_from_cstr("cash"), NULL));
    CHECK(test, !monthend_class_from_name(core_str_from_cstr("unclassified"), &found));
    CHECK(test, !monthend_class_from_name(core_str_from_cstr("stock "), &found));
    CHECK(test, !monthend_class_from_name(nothing, &found));
    CHECK_EQ_U64(test, found, 77);
}

static void t_selectors_on_an_empty_or_missing_slice_find_nothing(ctest_t *test) {
    int32_t october = world_month("2026-10");
    books_monthend_marked key = world_key(october, BOOKS_ITEM_CASH, 0, 0);
    int32_t list[4];
    memset(&months, 0, sizeof months);
    CHECK(test, !monthend_month_closed(&months, october));
    CHECK(test, !monthend_month_closed(NULL, october));
    CHECK(test, !monthend_month_closed(&months, 0));
    CHECK(test, monthend_month_of(&months, october) == NULL);
    CHECK(test, monthend_month_of(NULL, october) == NULL);
    CHECK(test, monthend_mark_of(&months, &key) == NULL);
    CHECK(test, monthend_mark_of(NULL, &key) == NULL);
    CHECK(test, monthend_mark_of(&months, NULL) == NULL);
    CHECK_EQ_U64(test, monthend_class_of(&months, core_str_from_cstr(world_eik_short)), 0);
    CHECK_EQ_U64(test, monthend_closed_months(NULL, list, 4), 0);
    CHECK_EQ_U64(test, monthend_closed_months(&months, list, 4), 0);
    CHECK_EQ_U64(test, monthend_months_stored(NULL) + monthend_marks_stored(NULL) + monthend_classes_stored(NULL), 0);
}

static void t_counters_beyond_capacity_never_read_past_the_arrays(ctest_t *test) {
    int32_t october = world_month("2026-10");
    books_monthend_marked key = world_key(october, BOOKS_ITEM_CASH, 0, 0);
    int32_t list[4];
    memset(&months, 0, sizeof months);
    months.n_marks = UINT32_MAX;
    months.n_classes = UINT32_MAX;
    months.n_months = UINT32_MAX;
    CHECK(test, monthend_mark_of(&months, &key) == NULL);
    CHECK_EQ_U64(test, monthend_class_of(&months, core_str_from_cstr(world_eik_short)), 0);
    CHECK(test, monthend_month_of(&months, october) == NULL);
    CHECK_EQ_U64(test, monthend_closed_months(&months, list, 4), 0);
    CHECK_EQ_U64(test, monthend_months_stored(&months), MONTHEND_MONTHS_CAP);
    CHECK_EQ_U64(test, monthend_marks_stored(&months), MONTHEND_MARKS_CAP);
    CHECK_EQ_U64(test, monthend_classes_stored(&months), MONTHEND_CLASSES_CAP);
}

static void t_the_closed_months_are_listed_in_order_for_the_caller(ctest_t *test) {
    int32_t list[3] = {0, 0, 0};
    world_reopen reopen = world_reopening(world_month("2026-08"), "Reopened for a fee");
    CHECK(test, monthend_bench_open());
    CHECK(test, world_close_month(world_month("2026-10")) && world_close_month(world_month("2026-08")));
    CHECK(test, world_close_month(world_month("2025-12")) && world_close_month(world_month("2026-01")));
    CHECK_EQ_U64(test, world_reopen_outcome(&reopen), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, monthend_closed_months(bench_months(), list, 3), 3);
    CHECK_EQ_I64(test, list[0], world_month("2025-12"));
    CHECK_EQ_I64(test, list[1], world_month("2026-01"));
    CHECK_EQ_I64(test, list[2], world_month("2026-10"));
    CHECK_EQ_U64(test, monthend_closed_months(bench_months(), list, 2), 2);
    CHECK_EQ_U64(test, monthend_closed_months(bench_months(), NULL, 3), 0);
    CHECK_EQ_U64(test, monthend_closed_months(bench_months(), list, 0), 0);
}

CTEST_SUITE("monthend_select",
    {"every_item_has_its_tool_word_both_ways", t_every_item_has_its_tool_word_both_ways},
    {"every_class_has_its_tool_word_both_ways", t_every_class_has_its_tool_word_both_ways},
    {"unknown_words_are_refused_and_leave_the_output", t_unknown_words_are_refused_and_leave_the_output},
    {"selectors_on_an_empty_or_missing_slice_find_nothing", t_selectors_on_an_empty_or_missing_slice_find_nothing},
    {"counters_beyond_capacity_never_read_past_the_arrays", t_counters_beyond_capacity_never_read_past_the_arrays},
    {"the_closed_months_are_listed_in_order_for_the_caller", t_the_closed_months_are_listed_in_order_for_the_caller})
