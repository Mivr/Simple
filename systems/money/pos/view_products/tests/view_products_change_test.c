#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/view_products/tests/view_products_bench.h"

static const char tonic_fields[] =
    "add with name \"Тоник\", category Soft drinks, price 3.20 EUR, tax group 2, unit 1, inventory number CLUB-8";

static char expected[512];

static void t_nothing_waiting_is_said_plainly(ctest_t *test) {
    CHECK(test, vp_menu());
    CHECK(test, vp_changes_say(0, "0 changes: nothing is waiting for the POS."));
    CHECK(test, vp_changes_say(vp_key_of(17), "17: no change waiting.\n17 | Gin tonic | 6.50 EUR | Cocktails | on sale | on the POS"));
}

static void t_the_list_shows_waiting_and_failed_changes_oldest_first(ctest_t *test) {
    CHECK(test, vp_menu() && vp_add_tonic(0) && vp_update(2, 22, POS_FIELD_PRICE, 220) && vp_failed(2, 1, "Item is locked"));
    (void)strcpy(expected, "2 changes: 1 waiting, 1 failed.\nnew-8 | waiting | ");
    (void)strcat(expected, tonic_fields);
    (void)strcat(expected, "\n22 | failed: Item is locked | price 2.20 EUR");
    CHECK(test, vp_changes_say(0, expected));
}

static void t_one_change_is_counted_in_the_singular(ctest_t *test) {
    CHECK(test, vp_menu() && vp_retire(1, 40, 1));
    CHECK(test, vp_changes_say(0, "1 change: 1 waiting, 0 failed.\n40 | waiting | off sale"));
}

static void t_update_fields_are_written_in_contract_order(ctest_t *test) {
    vp_change_spec spec = {.change = 1, .rev = 1, .key = 0, .kind = POS_CHANGE_UPDATE, .price_cents = 720, .group = VP_HOT,
                           .forbid = 1, .mask = POS_FIELDS_ALL, .name = "Hot gin"};
    CHECK(test, vp_menu());
    spec.key = vp_key_of(17);
    CHECK(test, vp_change(&spec) && vp_retire(2, 31, 0));
    CHECK(test, vp_changes_say(0, "2 changes: 2 waiting, 0 failed.\n"
                               "17 | waiting | name \"Hot gin\", category Hot drinks, price 7.20 EUR, off sale\n"
                               "31 | waiting | back on sale"));
}

static void t_a_retired_waiting_add_is_requested_off_sale(ctest_t *test) {
    CHECK(test, vp_menu() && vp_add_tonic(1));
    (void)strcpy(expected, "new-8: change waiting.\nRequested: ");
    (void)strcat(expected, tonic_fields);
    (void)strcat(expected, ", off sale.\nnew-8 | Тоник | 3.20 EUR | Soft drinks | retired | change waiting");
    CHECK(test, vp_changes_say(8, expected));
}

static void t_an_add_bound_by_its_inventory_number_goes_on_as_an_update(ctest_t *test) {
    pos_put_item arrived = vp_put_of(241, 320, VP_SOFT);
    CHECK(test, vp_menu() && vp_add_tonic(0));
    memcpy(arrived.inv, "club-8\0\0\0\0\0\0\0\0\0\0\0\0\0\0", POS_INV_BYTES);
    CHECK(test, vp_put(&arrived, "Тоник"));
    CHECK(test, vp_changes_say(8, "241: change waiting.\nRequested: name \"Тоник\", category Soft drinks, price 3.20 EUR, back on sale.\n"
                               "241 | Тоник | 3.20 EUR | Soft drinks | on sale | change waiting"));
    CHECK(test, vp_changes_say(0, "1 change: 1 waiting, 0 failed.\n"
                               "241 | waiting | name \"Тоник\", category Soft drinks, price 3.20 EUR, back on sale"));
}

static void t_a_product_the_pos_changed_itself_says_so(ctest_t *test) {
    pos_put_item changed = vp_put_of(17, 690, VP_COCKTAILS);
    CHECK(test, vp_menu() && vp_put(&changed, "Gin tonic"));
    CHECK(test, vp_changes_say(vp_key_of(17), "17: no change waiting; the POS changed it itself since.\n"
                                           "17 | Gin tonic | 6.90 EUR | Cocktails | on sale | on the POS"));
}

static void t_an_applied_change_says_it_is_on_the_pos(ctest_t *test) {
    vp_change_spec spec = {.change = 1, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_NAME, .name = "Gin tonic XL"};
    CHECK(test, vp_menu());
    spec.key = vp_key_of(17);
    CHECK(test, vp_change(&spec) && vp_applied(1, spec.key, 17));
    CHECK(test, vp_changes_say(spec.key, "17: no change waiting; the last change made here is on the POS.\n"
                                      "17 | Gin tonic XL | 6.50 EUR | Cocktails | on sale | on the POS"));
}

static void t_an_offset_skips_changes_of_the_list(ctest_t *test) {
    pos_answered_products answered = vp_answered(POS_TOOL_GET_PRODUCT_CHANGE, POS_OUTCOME_READ);
    CHECK(test, vp_menu() && vp_retire(1, 17, 1) && vp_retire(2, 18, 1) && vp_retire(3, 22, 1));
    answered.offset = 1;
    CHECK(test, vp_says(&answered, "", "3 changes: 3 waiting, 0 failed.\n18 | waiting | off sale\n22 | waiting | off sale"));
    answered.offset = 256;
    CHECK(test, vp_says(&answered, "", "3 changes: 3 waiting, 0 failed."));
}

static void t_a_deleted_product_drops_its_change(ctest_t *test) {
    pos_put_item deleted = vp_put_of(22, 200, VP_HOT);
    CHECK(test, vp_menu() && vp_update(1, 22, POS_FIELD_PRICE, 220));
    deleted.status = POS_STATUS_DELETED;
    CHECK(test, vp_put(&deleted, "Espresso"));
    CHECK(test, vp_changes_say(0, "0 changes: nothing is waiting for the POS."));
    CHECK(test, vp_changes_say(vp_key_of(22), "22: no change waiting; the POS changed it itself since.\n"
                                           "22 | Espresso | 2.00 EUR | Hot drinks | deleted on the POS | -"));
}

CTEST_SUITE("view_products_change", {"nothing_waiting_is_said_plainly", t_nothing_waiting_is_said_plainly},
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
