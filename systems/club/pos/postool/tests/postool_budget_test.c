#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/club/pos/postool/tests/ptfx.h"

enum { MANY_PRODUCTS = 400, FIRST_POS_ID = 1000, NAME_BYTES = 56 };

static char product_name[NAME_BYTES + 1];

static const char *name_of(uint32_t number) {
    core_buf_t text;
    if (!core_buf_init(&text, product_name, sizeof product_name)) return "";
    core_buf_put_str(&text, core_str_from_cstr("Коктейл с дълго име номер "));
    core_buf_put_char(&text, (char)('0' + number / 100 % 10));
    core_buf_put_char(&text, (char)('0' + number / 10 % 10));
    core_buf_put_char(&text, (char)('0' + number % 10));
    return core_buf_cstr(&text);
}

static void many_products(ctest_t *t) {
    uint32_t number;
    CHECK(t, ptfx_open());
    ptfx_group(PTFX_COCKTAILS, "Cocktails");
    for (number = 0; number < MANY_PRODUCTS; number++) {
        ptfx_item(FIRST_POS_ID + number, 650, PTFX_COCKTAILS, name_of(number));
    }
    CHECK_EQ_U64(t, ptfx_failures(), 0);
}

static size_t count_lines(const char *text) {
    size_t lines = 1;
    for (; *text != '\0'; text++) lines += *text == '\n';
    return lines;
}

static const char *last_line(const char *text) {
    const char *newline = strrchr(text, '\n');
    return newline == NULL ? text : newline + 1;
}

static const char *closing(char *storage, size_t bytes, size_t left, size_t next, const char *tail) {
    core_buf_t text;
    if (!core_buf_init(&text, storage, bytes)) return "";
    core_buf_put_u64(&text, left);
    core_buf_put_str(&text, core_str_from_cstr(" more not shown; offset "));
    core_buf_put_u64(&text, next);
    core_buf_put_str(&text, core_str_from_cstr(tail));
    return core_buf_cstr(&text);
}

static const char products_tail[] = " shows the next ones, or narrow the list with category or search.";

static void t_a_long_product_list_stops_within_the_budget(ctest_t *t) {
    char expected[160];
    size_t shown;
    many_products(t);
    CHECK(t, ptfx_call(PTFX_LIST_PRODUCTS, NULL));
    CHECK(t, !ptfx_error());
    CHECK(t, strlen(ptfx_text()) <= POSTOOL_TEXT_BUDGET);
    CHECK(t, strlen(ptfx_text()) > POSTOOL_TEXT_BUDGET - 2 * 120);
    CHECK(t, strncmp(ptfx_text(), "400 products.\n", 14) == 0);
    shown = count_lines(ptfx_text()) - 2;
    CHECK(t, shown > 100 && shown < MANY_PRODUCTS);
    CHECK_EQ_STR(t, last_line(ptfx_text()), closing(expected, sizeof expected, MANY_PRODUCTS - shown, shown,
                                                    products_tail));
}

static void t_the_offset_in_the_closing_line_fetches_the_rest(ctest_t *t) {
    char args[64], expected[160];
    core_buf_t text;
    size_t shown, rest;
    many_products(t);
    CHECK(t, ptfx_call(PTFX_LIST_PRODUCTS, NULL));
    shown = count_lines(ptfx_text()) - 2;
    CHECK(t, core_buf_init(&text, args, sizeof args));
    core_buf_put_str(&text, core_str_from_cstr("{\"offset\":"));
    core_buf_put_u64(&text, shown);
    core_buf_put_char(&text, '}');
    CHECK(t, ptfx_call(PTFX_LIST_PRODUCTS, core_buf_cstr(&text)));
    rest = count_lines(ptfx_text()) - 1;
    if (strstr(ptfx_text(), "more not shown") != NULL) rest--;
    CHECK(t, strncmp(ptfx_text(), "400 products.\n", 14) == 0);
    CHECK(t, strstr(ptfx_text(), name_of((uint32_t)shown)) != NULL);
    CHECK(t, strstr(ptfx_text(), name_of((uint32_t)shown - 1)) == NULL);
    CHECK(t, strlen(ptfx_text()) <= POSTOOL_TEXT_BUDGET);
    if (shown + rest < MANY_PRODUCTS) {
        CHECK_EQ_STR(t, last_line(ptfx_text()),
                     closing(expected, sizeof expected, MANY_PRODUCTS - shown - rest, shown + rest, products_tail));
    } else {
        CHECK_EQ_U64(t, shown + rest, MANY_PRODUCTS);
    }
}

static void t_a_narrowed_list_fits_whole(ctest_t *t) {
    many_products(t);
    CHECK(t, ptfx_call(PTFX_LIST_PRODUCTS, "{\"search\":\"номер 39\"}"));
    CHECK_EQ_U64(t, count_lines(ptfx_text()), 11);
    CHECK(t, strncmp(ptfx_text(), "10 products.\n1390 | ", 20) == 0);
    CHECK(t, strstr(ptfx_text(), "more not shown") == NULL);
}

static void t_a_long_change_list_stops_within_the_budget(ctest_t *t) {
    char expected[160];
    uint32_t number;
    size_t shown;
    many_products(t);
    for (number = 0; number < POS_CHANGES_CAP; number++) {
        char args[160];
        core_buf_t text;
        CHECK(t, core_buf_init(&text, args, sizeof args));
        core_buf_put_str(&text, core_str_from_cstr("{\"product_id\":"));
        core_buf_put_u64(&text, FIRST_POS_ID + number);
        core_buf_put_str(&text, core_str_from_cstr(",\"price_cents\":700,\"category\":\"Cocktails\",\"name\":\""));
        core_buf_put_str(&text, core_str_from_cstr("Шот с ново много дълго име "));
        core_buf_put_u64(&text, number);
        core_buf_put_str(&text, core_str_from_cstr("\"}"));
        CHECK(t, ptfx_call(PTFX_UPDATE_PRODUCT, core_buf_cstr(&text)) && !ptfx_error());
    }
    CHECK(t, ptfx_call(PTFX_GET_PRODUCT_CHANGE, NULL));
    CHECK(t, strlen(ptfx_text()) <= POSTOOL_TEXT_BUDGET);
    CHECK(t, strncmp(ptfx_text(), "256 changes: 256 waiting, 0 failed.\n", 36) == 0);
    shown = count_lines(ptfx_text()) - 2;
    CHECK(t, shown > 100 && shown < POS_CHANGES_CAP);
    CHECK_EQ_STR(t, last_line(ptfx_text()),
                 closing(expected, sizeof expected, POS_CHANGES_CAP - shown, shown, " shows the next ones."));
}

CTEST_SUITE("postool_budget",
            {"a_long_product_list_stops_within_the_budget", t_a_long_product_list_stops_within_the_budget},
            {"the_offset_in_the_closing_line_fetches_the_rest", t_the_offset_in_the_closing_line_fetches_the_rest},
            {"a_narrowed_list_fits_whole", t_a_narrowed_list_fits_whole},
            {"a_long_change_list_stops_within_the_budget", t_a_long_change_list_stops_within_the_budget})
