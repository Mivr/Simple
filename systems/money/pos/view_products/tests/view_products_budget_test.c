#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/view_products/tests/view_products_bench.h"

enum { MANY_PRODUCTS = 400, TEXT_BUDGET = 24000, FIRST_POS_ID = 1000, NAME_WIDTH = 45 };

static const char products_tail[] = " shows the next ones, or narrow the list with category or search.";

static char closing[256];

static bool shown_list(uint32_t offset, core_str_t *text) {
    pos_answered_products answered = vp_answered(POS_TOOL_LIST_PRODUCTS, POS_OUTCOME_READ);
    bool is_error = false;
    answered.offset = offset;
    return vp_deliver(&answered, NULL, 0) == EVTEST_OK && vp_rendered(text, &is_error) && !is_error;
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

static const char *closing_line(size_t left, size_t next, const char *tail) {
    (void)snprintf(closing, sizeof closing, "%zu more not shown; offset %zu%s", left, next, tail);
    return closing;
}

static void t_a_long_product_list_stops_within_the_budget(ctest_t *test) {
    core_str_t text = {"", 0};
    size_t shown;
    CHECK(test, vp_many_products(MANY_PRODUCTS) && shown_list(0, &text));
    CHECK(test, text.len <= TEXT_BUDGET && text.len > TEXT_BUDGET - 2 * 120);
    CHECK(test, strncmp(text.ptr, "400 products.\n", 14) == 0);
    shown = count_lines(text) - 2;
    CHECK(test, shown > 100 && shown < MANY_PRODUCTS);
    CHECK_EQ_STR(test, last_line(text), closing_line(MANY_PRODUCTS - shown, shown, products_tail));
}

static void t_the_offset_in_the_closing_line_fetches_the_rest(ctest_t *test) {
    core_str_t text = {"", 0};
    size_t shown;
    size_t rest;
    CHECK(test, vp_many_products(MANY_PRODUCTS) && shown_list(0, &text));
    shown = count_lines(text) - 2;
    CHECK(test, shown_list((uint32_t)shown, &text));
    rest = count_lines(text) - 1;
    if (strstr(text.ptr, "more not shown") != NULL) rest--;
    CHECK(test, strncmp(text.ptr, "400 products.\n", 14) == 0 && text.len <= TEXT_BUDGET);
    CHECK(test, shown + rest <= MANY_PRODUCTS);
    if (shown + rest < MANY_PRODUCTS) {
        CHECK_EQ_STR(test, last_line(text), closing_line(MANY_PRODUCTS - shown - rest, shown + rest, products_tail));
    } else {
        CHECK_EQ_U64(test, shown + rest, MANY_PRODUCTS);
    }
}

static void t_a_narrowed_list_fits_whole(ctest_t *test) {
    pos_answered_products answered = vp_answered(POS_TOOL_LIST_PRODUCTS, POS_OUTCOME_READ);
    core_str_t text = {"", 0};
    bool is_error = false;
    const char search[] = "номер 39";
    CHECK(test, vp_many_products(MANY_PRODUCTS));
    CHECK(test, vp_deliver(&answered, (const unsigned char *)search, sizeof search - 1u) == EVTEST_OK);
    CHECK(test, vp_rendered(&text, &is_error));
    CHECK_EQ_U64(test, count_lines(text), 11);
    CHECK(test, strncmp(text.ptr, "10 products.\n1390 | ", 20) == 0);
    CHECK(test, strstr(text.ptr, "more not shown") == NULL);
}

static bool many_changes(uint32_t count) {
    char name[64];
    for (uint32_t number = 0; number < count; number++) {
        vp_change_spec spec = {.change = number + 1u, .rev = 1, .key = vp_key_of(FIRST_POS_ID + number), .kind = POS_CHANGE_UPDATE,
                               .mask = POS_FIELD_NAME | POS_FIELD_GROUP | POS_FIELD_PRICE, .price_cents = 700, .group = VP_COCKTAILS,
                               .name = name};
        (void)snprintf(name, sizeof name, "Шот с ново много дълго име %u", (unsigned)number);
        if (!vp_change(&spec)) return false;
    }
    return true;
}

static void t_a_long_change_list_stops_within_the_budget(ctest_t *test) {
    pos_answered_products answered = vp_answered(POS_TOOL_GET_PRODUCT_CHANGE, POS_OUTCOME_READ);
    core_str_t text = {"", 0};
    bool is_error = false;
    size_t shown;
    CHECK(test, vp_many_products(MANY_PRODUCTS) && many_changes(POS_CHANGES_CAP));
    CHECK(test, vp_deliver(&answered, NULL, 0) == EVTEST_OK && vp_rendered(&text, &is_error));
    CHECK(test, text.len <= TEXT_BUDGET && strncmp(text.ptr, "256 changes: 256 waiting, 0 failed.\n", 36) == 0);
    shown = count_lines(text) - 2;
    CHECK(test, shown > 100 && shown < POS_CHANGES_CAP);
    CHECK_EQ_STR(test, last_line(text), closing_line(POS_CHANGES_CAP - shown, shown, " shows the next ones."));
}

static bool exact_products(uint32_t count) {
    char name[NAME_WIDTH + 1];
    bool seeded = vp_reset() && vp_group(VP_COCKTAILS, "Cocktails");
    for (uint32_t number = 0; number < count && seeded; number++) {
        memset(name, '.', NAME_WIDTH);
        name[NAME_WIDTH] = '\0';
        (void)snprintf(name, sizeof name, "Cocktail-%03u", (unsigned)number);
        name[strlen(name)] = '.';
        seeded = vp_item(FIRST_POS_ID + number, 650, VP_COCKTAILS, name);
    }
    return seeded;
}

static void t_a_line_ending_exactly_at_the_reserve_is_kept(ctest_t *test) {
    core_str_t text = {"", 0};
    CHECK(test, exact_products(MANY_PRODUCTS) && shown_list(0, &text));
    CHECK_EQ_U64(test, count_lines(text) - 2, 241);
    CHECK_EQ_STR(test, last_line(text), closing_line(MANY_PRODUCTS - 241, 241, products_tail));
}

static void t_a_last_line_ending_exactly_at_the_budget_is_kept(ctest_t *test) {
    core_str_t text = {"", 0};
    char reason[62];
    memset(reason, 'r', sizeof reason);
    reason[sizeof reason - 1u] = '\0';
    CHECK(test, exact_products(241) && vp_item(2000, 100, 0, "Z") && vp_update(1, 2000, POS_FIELD_PRICE, 150));
    CHECK(test, vp_failed(1, 1, reason) && shown_list(0, &text));
    CHECK_EQ_U64(test, text.len, TEXT_BUDGET);
    CHECK(test, strstr(text.ptr, "more not shown") == NULL && strncmp(text.ptr, "242 products.\n", 14) == 0);
}

CTEST_SUITE("view_products_budget",
            {"a_long_product_list_stops_within_the_budget", t_a_long_product_list_stops_within_the_budget},
            {"the_offset_in_the_closing_line_fetches_the_rest", t_the_offset_in_the_closing_line_fetches_the_rest},
            {"a_narrowed_list_fits_whole", t_a_narrowed_list_fits_whole},
            {"a_long_change_list_stops_within_the_budget", t_a_long_change_list_stops_within_the_budget},
            {"a_line_ending_exactly_at_the_reserve_is_kept", t_a_line_ending_exactly_at_the_reserve_is_kept},
            {"a_last_line_ending_exactly_at_the_budget_is_kept", t_a_last_line_ending_exactly_at_the_budget_is_kept})
