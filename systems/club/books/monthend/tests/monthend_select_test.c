#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/monthend/tests/mefx.h"

static monthend_slice_t g_slice;

static const char *const k_items[] = {
    "statements", "fiscal", "invoices", "bank_matched", "cash", "shifts", "paper_invoices_scanned",
    "undocumented_reviewed", "package_sent",
};

static const char *const k_classes[] = {
    "none", "stock", "rent", "utilities", "security", "services", "marketing", "equipment", "fees", "other",
};

static void t_every_item_has_its_tool_word_both_ways(ctest_t *test) {
    uint8_t item, found;
    for (item = MONTHEND_ITEM_STATEMENTS; item <= MONTHEND_ITEMS; item++) {
        found = 0;
        CHECK(test, mefx_is(monthend_item_name(item), k_items[item - 1]));
        CHECK(test, monthend_item_from_name(core_str_from_cstr(k_items[item - 1]), &found));
        CHECK_EQ_U64(test, found, item);
    }
    CHECK_EQ_U64(test, monthend_item_name(0).len, 0);
    CHECK_EQ_U64(test, monthend_item_name(MONTHEND_ITEMS + 1).len, 0);
}

static void t_every_class_has_its_tool_word_both_ways(ctest_t *test) {
    uint8_t class_kind, found;
    for (class_kind = MONTHEND_CLASS_NONE; class_kind <= MONTHEND_CLASSES; class_kind++) {
        found = 0xFF;
        CHECK(test, mefx_is(monthend_class_name(class_kind), k_classes[class_kind]));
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
    int32_t october = mefx_month("2026-10");
    memset(&g_slice, 0, sizeof g_slice);
    CHECK(test, !monthend_month_closed(&g_slice, october));
    CHECK(test, !monthend_month_closed(NULL, october));
    CHECK(test, !monthend_month_closed(&g_slice, 0));
    CHECK(test, monthend_month(&g_slice, october) == NULL);
    CHECK(test, monthend_month(NULL, october) == NULL);
    CHECK(test, monthend_mark(&g_slice, october, MONTHEND_ITEM_CASH, 0, 0) == NULL);
    CHECK(test, monthend_mark(NULL, october, MONTHEND_ITEM_CASH, 0, 0) == NULL);
    CHECK_EQ_U64(test, monthend_class(&g_slice, core_str_from_cstr(mefx_eik_short)), 0);
}

static void t_counters_beyond_capacity_never_read_past_the_arrays(ctest_t *test) {
    int32_t october = mefx_month("2026-10");
    memset(&g_slice, 0, sizeof g_slice);
    g_slice.n_marks = UINT32_MAX;
    g_slice.n_classes = UINT32_MAX;
    CHECK(test, monthend_mark(&g_slice, october, MONTHEND_ITEM_CASH, 0, 0) == NULL);
    CHECK_EQ_U64(test, monthend_class(&g_slice, core_str_from_cstr(mefx_eik_short)), 0);
}

CTEST_SUITE("monthend_select",
    {"every_item_has_its_tool_word_both_ways", t_every_item_has_its_tool_word_both_ways},
    {"every_class_has_its_tool_word_both_ways", t_every_class_has_its_tool_word_both_ways},
    {"unknown_words_are_refused_and_leave_the_output", t_unknown_words_are_refused_and_leave_the_output},
    {"selectors_on_an_empty_or_missing_slice_find_nothing", t_selectors_on_an_empty_or_missing_slice_find_nothing},
    {"counters_beyond_capacity_never_read_past_the_arrays", t_counters_beyond_capacity_never_read_past_the_arrays})
