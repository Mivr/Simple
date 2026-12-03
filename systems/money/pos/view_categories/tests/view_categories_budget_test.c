#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/view_categories/tests/view_categories_bench.h"

enum { MANY_PRODUCTS = 400, FIRST_POS_ID = 1000, NAME_WIDTH = 45, WIDE_NAMES = 5, WIDE_WIDTH = 56, LAST_WIDTH = 48 };

static const char holding_tail[] = " more not shown; list_products with category 5 and include_retired shows them.";

static pos_answered_categories holding(void) {
    pos_answered_categories answered = vc_answered(POS_TOOL_REMOVE_CATEGORY, POS_OUTCOME_NOT_REMOVABLE);
    answered.reason = POS_REMOVE_HOLDING;
    answered.group = VC_COCKTAILS;
    return answered;
}

static bool shown_holding(core_str_t *text) {
    pos_answered_categories answered = holding();
    bool is_error = false;
    return vc_deliver(&answered, NULL, 0) == EVTEST_OK && vc_rendered(text, &is_error) && is_error;
}

static size_t count_lines(core_str_t text) {
    size_t lines = 1;
    for (size_t index = 0; index < text.len; index++) lines += text.ptr[index] == '\n' ? 1u : 0u;
    return lines;
}

static const char *last_line(core_str_t text) {
    const char *newline = strrchr(text.ptr, '\n');
    return newline == NULL ? text.ptr : newline + 1;
}

static void padded_name(char *name, size_t size, uint32_t number, size_t width) {
    (void)snprintf(name, size, "Cocktail-%03u", (unsigned)number);
    while (strlen(name) < width) name[strlen(name)] = '.';
}

static size_t width_of(uint32_t number) {
    if (number < WIDE_NAMES) return WIDE_WIDTH;
    return number == WIDE_NAMES ? LAST_WIDTH : NAME_WIDTH;
}

static bool exact_products(uint32_t count) {
    char name[NAME_WIDTH + WIDE_WIDTH + 1];
    bool seeded = vc_reset() && vc_group(VC_COCKTAILS, "Cocktails");
    for (uint32_t number = 0; number < count && seeded; number++) {
        memset(name, 0, sizeof name);
        padded_name(name, sizeof name, number, width_of(number));
        seeded = vc_item(FIRST_POS_ID + number, 650, VC_COCKTAILS, name);
    }
    return seeded;
}

static void t_a_line_ending_exactly_at_the_reserve_is_kept(ctest_t *test) {
    char closing[128];
    core_str_t text = {"", 0};
    CHECK(test, exact_products(MANY_PRODUCTS) && shown_holding(&text));
    CHECK_EQ_U64(test, count_lines(text) - 3u, 237);
    (void)snprintf(closing, sizeof closing, "%d%s", MANY_PRODUCTS - 237, holding_tail);
    CHECK_EQ_STR(test, last_line(text), closing);
}

static void t_a_last_line_ending_exactly_at_the_budget_is_kept(ctest_t *test) {
    char reason[20];
    core_str_t text = {"", 0};
    memset(reason, 'r', sizeof reason);
    reason[sizeof reason - 1u] = '\0';
    CHECK(test, exact_products(238) && vc_update(1, FIRST_POS_ID + 237u, POS_FIELD_PRICE, 650) && vc_failed(1, 1, reason));
    CHECK(test, shown_holding(&text));
    CHECK_EQ_U64(test, text.len, VIEW_CATEGORIES_TEXT_BUDGET);
    CHECK(test, strstr(text.ptr, "more not shown") == NULL);
}

static bool many_moves(uint32_t count) {
    for (uint32_t number = 0; number < count; number++) {
        vc_change_spec spec = {.change = number + 1u, .rev = 1, .key = vc_key_of(FIRST_POS_ID + number), .kind = POS_CHANGE_UPDATE,
                               .mask = POS_FIELD_GROUP, .group = POS_GROUP_LOCAL + 1u};
        if (!vc_change(&spec)) return false;
    }
    return true;
}

static void t_a_long_in_use_list_stops_within_the_budget(ctest_t *test) {
    pos_answered_categories answered = vc_answered(POS_TOOL_REMOVE_CATEGORY, POS_OUTCOME_REFUSED);
    core_str_t text = {"", 0};
    bool is_error = false;
    char closing[128];
    size_t shown;
    answered.reason = POS_REJECT_CATEGORY_IN_USE;
    answered.group = POS_GROUP_LOCAL + 1u;
    CHECK(test, vc_many_products(MANY_PRODUCTS) && vc_local_category(300, 1, "Лятно меню") && many_moves(POS_CHANGES_CAP));
    CHECK(test, vc_deliver(&answered, NULL, 0) == EVTEST_OK && vc_rendered(&text, &is_error) && is_error);
    CHECK(test, text.len <= VIEW_CATEGORIES_TEXT_BUDGET && text.len > VIEW_CATEGORIES_TEXT_BUDGET - 2 * 120);
    CHECK(test, strncmp(text.ptr, "Refused: 256 products wait to go into category new-1 (Лятно меню); give them", 28) == 0);
    shown = count_lines(text) - 2u;
    CHECK(test, shown > 100u && shown < POS_CHANGES_CAP);
    (void)snprintf(closing, sizeof closing, "%zu more not shown; get_product_change lists them.", POS_CHANGES_CAP - shown);
    CHECK_EQ_STR(test, last_line(text), closing);
}

static void t_an_in_use_list_that_fits_is_shown_whole(ctest_t *test) {
    pos_answered_categories answered = vc_answered(POS_TOOL_REMOVE_CATEGORY, POS_OUTCOME_REFUSED);
    core_str_t text = {"", 0};
    bool is_error = false;
    answered.reason = POS_REJECT_CATEGORY_IN_USE;
    answered.group = POS_GROUP_LOCAL + 1u;
    CHECK(test, vc_many_products(MANY_PRODUCTS) && vc_local_category(300, 1, "Лятно меню") && many_moves(10));
    CHECK(test, vc_deliver(&answered, NULL, 0) == EVTEST_OK && vc_rendered(&text, &is_error) && is_error);
    CHECK_EQ_U64(test, count_lines(text), 11);
    CHECK(test, strstr(text.ptr, "more not shown") == NULL);
}

CTEST_SUITE("view_categories_budget",
            {"a_line_ending_exactly_at_the_reserve_is_kept", t_a_line_ending_exactly_at_the_reserve_is_kept},
            {"a_last_line_ending_exactly_at_the_budget_is_kept", t_a_last_line_ending_exactly_at_the_budget_is_kept},
            {"a_long_in_use_list_stops_within_the_budget", t_a_long_in_use_list_stops_within_the_budget},
            {"an_in_use_list_that_fits_is_shown_whole", t_an_in_use_list_that_fits_is_shown_whole})
