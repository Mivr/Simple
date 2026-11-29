#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/pos/postool/tests/ptfx.h"

static const char add_tonic[] = "{\"name\":\"Тоник\",\"category\":\"Soft drinks\",\"price_eur\":3.2}";
static const char tonic_fields[] =
    "add with name \"Тоник\", category Soft drinks, price 3.20 EUR, tax group 2, unit 1, inventory number CLUB-8";

static char expected[512];

static void expect(ctest_t *t, unsigned tool, const char *args, const char *text) {
    CHECK(t, ptfx_call(tool, args));
    CHECK(t, !ptfx_error());
    CHECK_EQ_STR(t, ptfx_text(), text);
}

static void request(ctest_t *t, unsigned tool, const char *args) {
    CHECK(t, ptfx_call(tool, args));
    CHECK(t, !ptfx_error());
}

static void open_menu(ctest_t *t) {
    CHECK(t, ptfx_open());
    ptfx_menu();
    CHECK_EQ_U64(t, ptfx_failures(), 0);
}

static void t_nothing_waiting_is_said_plainly(ctest_t *t) {
    open_menu(t);
    expect(t, PTFX_GET_PRODUCT_CHANGE, NULL, "0 changes: nothing is waiting for the POS.");
    expect(t, PTFX_GET_PRODUCT_CHANGE, "{\"product_id\":17}",
           "17: no change waiting.\n17 | Gin tonic | 6.50 EUR | Cocktails | on sale | on the POS");
}

static void t_the_list_shows_waiting_and_failed_changes_oldest_first(ctest_t *t) {
    core_buf_t text;
    open_menu(t);
    request(t, PTFX_ADD_PRODUCT, add_tonic);
    request(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":22,\"price_eur\":2.2}");
    ptfx_refused(2, 1, "Item is locked");
    CHECK(t, core_buf_init(&text, expected, sizeof expected));
    core_buf_put_str(&text, core_str_from_cstr("2 changes: 1 waiting, 1 failed.\nnew-8 | waiting | "));
    core_buf_put_str(&text, core_str_from_cstr(tonic_fields));
    core_buf_put_str(&text, core_str_from_cstr("\n22 | failed: Item is locked | price 2.20 EUR"));
    expect(t, PTFX_GET_PRODUCT_CHANGE, NULL, core_buf_cstr(&text));
    expect(t, PTFX_GET_PRODUCT_CHANGE, "{}", core_buf_cstr(&text));
}

static void t_one_change_is_counted_in_the_singular(ctest_t *t) {
    open_menu(t);
    request(t, PTFX_REMOVE_PRODUCT, "{\"product_id\":40}");
    expect(t, PTFX_GET_PRODUCT_CHANGE, NULL, "1 change: 1 waiting, 0 failed.\n40 | waiting | off sale");
}

static void t_update_fields_are_written_in_contract_order(ctest_t *t) {
    open_menu(t);
    request(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":17,\"price_cents\":720,\"category\":\"7\",\"name\":\"Hot gin\"}");
    request(t, PTFX_REMOVE_PRODUCT, "{\"product_id\":17}");
    request(t, PTFX_RESTORE_PRODUCT, "{\"product_id\":31}");
    expect(t, PTFX_GET_PRODUCT_CHANGE, NULL,
           "2 changes: 2 waiting, 0 failed.\n"
           "17 | waiting | name \"Hot gin\", category Hot drinks, price 7.20 EUR, off sale\n"
           "31 | waiting | back on sale");
}

static void t_a_retired_waiting_add_is_requested_off_sale(ctest_t *t) {
    core_buf_t text;
    open_menu(t);
    request(t, PTFX_ADD_PRODUCT, add_tonic);
    request(t, PTFX_REMOVE_PRODUCT, "{\"product_id\":\"new-8\"}");
    CHECK(t, core_buf_init(&text, expected, sizeof expected));
    core_buf_put_str(&text, core_str_from_cstr("new-8: change waiting.\nRequested: "));
    core_buf_put_str(&text, core_str_from_cstr(tonic_fields));
    core_buf_put_str(&text, core_str_from_cstr(", off sale.\nnew-8 | Тоник | 3.20 EUR | Soft drinks | retired | "
                                               "change waiting"));
    expect(t, PTFX_GET_PRODUCT_CHANGE, "{\"product_id\":\"new-8\"}", core_buf_cstr(&text));
}

static void t_an_add_bound_by_its_inventory_number_goes_on_as_an_update(ctest_t *t) {
    pos_put_item_t arrived = ptfx_put_of(241, 320, PTFX_SOFT);
    open_menu(t);
    request(t, PTFX_ADD_PRODUCT, add_tonic);
    memcpy(arrived.inv, "club-8\0\0\0\0\0\0\0\0\0\0\0\0\0", POS_INV_BYTES);
    ptfx_put(&arrived, "Тоник");
    expect(t, PTFX_GET_PRODUCT_CHANGE, "{\"product_id\":\"new-8\"}",
           "241: change waiting.\nRequested: name \"Тоник\", category Soft drinks, price 3.20 EUR, back on sale.\n"
           "241 | Тоник | 3.20 EUR | Soft drinks | on sale | change waiting");
    expect(t, PTFX_GET_PRODUCT_CHANGE, NULL,
           "1 change: 1 waiting, 0 failed.\n"
           "241 | waiting | name \"Тоник\", category Soft drinks, price 3.20 EUR, back on sale");
}

static void t_a_product_the_pos_changed_itself_says_so(ctest_t *t) {
    pos_put_item_t changed = ptfx_put_of(17, 690, PTFX_COCKTAILS);
    open_menu(t);
    ptfx_put(&changed, "Gin tonic");
    expect(t, PTFX_GET_PRODUCT_CHANGE, "{\"product_id\":17}",
           "17: no change waiting; the POS changed it itself since.\n"
           "17 | Gin tonic | 6.90 EUR | Cocktails | on sale | on the POS");
}

static void t_an_applied_change_says_it_is_on_the_pos(ctest_t *t) {
    open_menu(t);
    request(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":17,\"name\":\"Gin tonic XL\"}");
    ptfx_done(1, 1, 0);
    expect(t, PTFX_GET_PRODUCT_CHANGE, "{\"product_id\":\"new-1\",\"offset\":3}",
           "17: no change waiting; the last change made here is on the POS.\n"
           "17 | Gin tonic XL | 6.50 EUR | Cocktails | on sale | on the POS");
}

static void t_an_offset_skips_changes_of_the_list(ctest_t *t) {
    open_menu(t);
    request(t, PTFX_REMOVE_PRODUCT, "{\"product_id\":17}");
    request(t, PTFX_REMOVE_PRODUCT, "{\"product_id\":18}");
    request(t, PTFX_REMOVE_PRODUCT, "{\"product_id\":22}");
    expect(t, PTFX_GET_PRODUCT_CHANGE, "{\"offset\":1}",
           "3 changes: 3 waiting, 0 failed.\n18 | waiting | off sale\n22 | waiting | off sale");
    expect(t, PTFX_GET_PRODUCT_CHANGE, "{\"offset\":256}", "3 changes: 3 waiting, 0 failed.");
}

static void t_a_deleted_product_drops_its_change(ctest_t *t) {
    pos_put_item_t deleted = ptfx_put_of(22, 200, PTFX_HOT);
    open_menu(t);
    request(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":22,\"price_eur\":2.2}");
    deleted.status = POS_STATUS_DELETED;
    ptfx_put(&deleted, "Espresso");
    expect(t, PTFX_GET_PRODUCT_CHANGE, NULL, "0 changes: nothing is waiting for the POS.");
    expect(t, PTFX_GET_PRODUCT_CHANGE, "{\"product_id\":22}",
           "22: no change waiting; the POS changed it itself since.\n"
           "22 | Espresso | 2.00 EUR | Hot drinks | deleted on the POS | -");
}

CTEST_SUITE("postool_change", {"nothing_waiting_is_said_plainly", t_nothing_waiting_is_said_plainly},
            {"the_list_shows_waiting_and_failed_changes_oldest_first",
             t_the_list_shows_waiting_and_failed_changes_oldest_first},
            {"one_change_is_counted_in_the_singular", t_one_change_is_counted_in_the_singular},
            {"update_fields_are_written_in_contract_order", t_update_fields_are_written_in_contract_order},
            {"a_retired_waiting_add_is_requested_off_sale", t_a_retired_waiting_add_is_requested_off_sale},
            {"an_add_bound_by_its_inventory_number_goes_on_as_an_update",
             t_an_add_bound_by_its_inventory_number_goes_on_as_an_update},
            {"a_product_the_pos_changed_itself_says_so", t_a_product_the_pos_changed_itself_says_so},
            {"an_applied_change_says_it_is_on_the_pos", t_an_applied_change_says_it_is_on_the_pos},
            {"an_offset_skips_changes_of_the_list", t_an_offset_skips_changes_of_the_list},
            {"a_deleted_product_drops_its_change", t_a_deleted_product_drops_its_change})
