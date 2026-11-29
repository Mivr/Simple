#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/club/pos/postool/tests/ptfx.h"

static const char eur_rule[] = "price_eur must be euro with at most two decimals, from 0 to 1000, for example 6.50";
static const char cents_rule[] = "price_cents must be whole cents from 0 to 100000, for example 650 for 6.50 EUR";

static const char *reprice(char *storage, size_t bytes, const char *field, const char *value) {
    core_buf_t text;
    if (!core_buf_init(&text, storage, bytes)) return "";
    core_buf_put_str(&text, core_str_from_cstr("{\"product_id\":22,\""));
    core_buf_put_str(&text, core_str_from_cstr(field));
    core_buf_put_str(&text, core_str_from_cstr("\":"));
    core_buf_put_str(&text, core_str_from_cstr(value));
    core_buf_put_char(&text, '}');
    return core_buf_cstr(&text);
}

static void open_menu(ctest_t *t) {
    CHECK(t, ptfx_open());
    ptfx_menu();
}

static void expect_price(ctest_t *t, const char *field, const char *value, int32_t cents) {
    char storage[96];
    pos_change_set_t change;
    open_menu(t);
    CHECK(t, ptfx_call(PTFX_UPDATE_PRODUCT, reprice(storage, sizeof storage, field, value)));
    CHECK(t, !ptfx_error());
    CHECK_EQ_U64(t, ptfx_fact_type(ptfx_logged() - 1), POS_CHANGE_SET);
    change = ptfx_change_set(ptfx_logged() - 1);
    CHECK_EQ_I64(t, change.price_cents, cents);
    CHECK_EQ_U64(t, change.mask, POS_FIELD_PRICE);
}

static void expect_refused(ctest_t *t, const char *field, const char *value, const char *message) {
    char storage[96];
    size_t logged;
    open_menu(t);
    logged = ptfx_logged();
    CHECK(t, ptfx_call(PTFX_UPDATE_PRODUCT, reprice(storage, sizeof storage, field, value)));
    CHECK(t, ptfx_error());
    CHECK_EQ_STR(t, ptfx_text(), message);
    CHECK_EQ_U64(t, ptfx_logged(), logged);
}

static void t_euro_as_a_number_is_read_from_its_source_text(ctest_t *t) {
    expect_price(t, "price_eur", "6.5", 650);
    expect_price(t, "price_eur", "6", 600);
    expect_price(t, "price_eur", "0.05", 5);
    expect_price(t, "price_eur", "1000", 100000);
    expect_price(t, "price_eur", "1000.00", 100000);
    expect_price(t, "price_eur", "0", 0);
}

static void t_euro_as_a_string_is_read_the_same_way(ctest_t *t) {
    expect_price(t, "price_eur", "\"6.50\"", 650);
    expect_price(t, "price_eur", "\"6.5\"", 650);
    expect_price(t, "price_eur", "\"12\"", 1200);
    expect_price(t, "price_eur", "\"0006.50\"", 650);
}

static void t_euro_out_of_range_or_badly_written_is_refused(ctest_t *t) {
    static const char *const refused[] = {"1000.01", "\"1000.01\"", "\"6,50\"", "6.505",  "1e2",     "-1",
                                          "\"-1\"",  "\"\"",        "\" 6.50\"", "\"6.\"", "\".5\"",   "12345",
                                          "6.5e0",   "true",        "null",      "[6]",    "\"6.50 EUR\"", "1001"};
    unsigned index;
    for (index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        expect_refused(t, "price_eur", refused[index], eur_rule);
    }
}

static void t_cents_are_a_json_integer_up_to_the_limit(ctest_t *t) {
    expect_price(t, "price_cents", "650", 650);
    expect_price(t, "price_cents", "0", 0);
    expect_price(t, "price_cents", "100000", 100000);
}

static void t_cents_in_any_other_form_are_refused(ctest_t *t) {
    static const char *const refused[] = {"100001", "6.5", "\"650\"", "-1", "1e2", "650.0", "-0", "1000000", "null"};
    unsigned index;
    for (index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        expect_refused(t, "price_cents", refused[index], cents_rule);
    }
}

static void t_the_new_price_is_shown_with_two_decimals(ctest_t *t) {
    open_menu(t);
    CHECK(t, ptfx_call(PTFX_UPDATE_PRODUCT, "{\"product_id\":17,\"price_eur\":0.5}"));
    CHECK_EQ_STR(t, ptfx_text(),
                 "Requested; not yet on the POS.\n17 | Gin tonic | 0.50 EUR | Cocktails | on sale | change waiting");
    CHECK(t, ptfx_call(PTFX_UPDATE_PRODUCT, "{\"product_id\":17,\"price_cents\":1205}"));
    CHECK_EQ_STR(t, ptfx_text(),
                 "Requested; not yet on the POS.\n17 | Gin tonic | 12.05 EUR | Cocktails | on sale | change waiting");
}

static void t_a_negative_price_on_the_pos_is_shown_with_a_sign(ctest_t *t) {
    open_menu(t);
    ptfx_item(60, -120, PTFX_SOFT, "Deposit back");
    ptfx_item(61, -2147483647 - 1, PTFX_SOFT, "Lowest");
    CHECK(t, ptfx_call(PTFX_LIST_PRODUCTS, "{\"search\":\"deposit\"}"));
    CHECK_EQ_STR(t, ptfx_text(), "1 product.\n60 | Deposit back | -1.20 EUR | Soft drinks | on sale | on the POS");
    CHECK(t, ptfx_call(PTFX_LIST_PRODUCTS, "{\"search\":\"lowest\"}"));
    CHECK_EQ_STR(t, ptfx_text(),
                 "1 product.\n61 | Lowest | -21474836.48 EUR | Soft drinks | on sale | on the POS");
}

CTEST_SUITE("postool_price",
            {"euro_as_a_number_is_read_from_its_source_text", t_euro_as_a_number_is_read_from_its_source_text},
            {"euro_as_a_string_is_read_the_same_way", t_euro_as_a_string_is_read_the_same_way},
            {"euro_out_of_range_or_badly_written_is_refused", t_euro_out_of_range_or_badly_written_is_refused},
            {"cents_are_a_json_integer_up_to_the_limit", t_cents_are_a_json_integer_up_to_the_limit},
            {"cents_in_any_other_form_are_refused", t_cents_in_any_other_form_are_refused},
            {"the_new_price_is_shown_with_two_decimals", t_the_new_price_is_shown_with_two_decimals},
            {"a_negative_price_on_the_pos_is_shown_with_a_sign", t_a_negative_price_on_the_pos_is_shown_with_a_sign})
