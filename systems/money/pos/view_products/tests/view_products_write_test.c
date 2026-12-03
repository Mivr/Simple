#include "ctest/ctest.h"
#include "systems/money/pos/view_products/tests/view_products_bench.h"

static const char requested_tonic[] =
    "Requested; not yet on the POS.\nnew-8 | Тоник | 3.20 EUR | Soft drinks | on sale | change waiting";

static pos_answered_products changed(uint16_t tool, uint32_t key) {
    pos_answered_products answered = vp_answered(tool, POS_OUTCOME_CHANGED);
    answered.key = key;
    return answered;
}

static pos_answered_products unchanged(uint16_t tool, uint32_t key) {
    pos_answered_products answered = vp_answered(tool, POS_OUTCOME_UNCHANGED);
    answered.key = key;
    answered.reason = POS_REJECT_NO_CHANGE;
    return answered;
}

static void t_an_add_waits_under_a_new_id(ctest_t *test) {
    pos_answered_products answered = changed(POS_TOOL_ADD_PRODUCT, 8);
    CHECK(test, vp_menu() && vp_add_tonic(0));
    CHECK(test, vp_says(&answered, "", requested_tonic));
}

static void t_an_applied_add_takes_the_pos_id_and_keeps_the_new_id(ctest_t *test) {
    pos_answered_products same = unchanged(POS_TOOL_UPDATE_PRODUCT, 8);
    CHECK(test, vp_menu() && vp_add_tonic(0) && vp_applied(1, 8, 240));
    CHECK(test, vp_lists("тоник", 0, "1 product.\n240 | Тоник | 3.20 EUR | Soft drinks | on sale | on the POS"));
    CHECK(test, vp_changes_say(8, "240: no change waiting; the last change made here is on the POS.\n"
                                              "240 | Тоник | 3.20 EUR | Soft drinks | on sale | on the POS"));
    CHECK(test, vp_says(&same, "", "Unchanged; the product already reads so.\n240 | Тоник | 3.20 EUR | Soft drinks | on sale | on the POS"));
}

static void t_an_update_merges_into_the_waiting_change(ctest_t *test) {
    vp_change_spec spec = {.change = 1, .rev = 2, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_PRICE | POS_FIELD_NAME,
                           .price_cents = 700, .name = "Gin & tonic"};
    pos_answered_products answered = changed(POS_TOOL_UPDATE_PRODUCT, 0);
    CHECK(test, vp_menu());
    spec.key = vp_key_of(17);
    answered.key = spec.key;
    CHECK(test, vp_change(&spec));
    CHECK(test, vp_says(&answered, "", "Requested; not yet on the POS.\n17 | Gin & tonic | 7.00 EUR | Cocktails | on sale | change waiting"));
    CHECK(test, vp_changes_say(spec.key, "17: change waiting.\nRequested: name \"Gin & tonic\", price 7.00 EUR.\n"
                                      "17 | Gin & tonic | 7.00 EUR | Cocktails | on sale | change waiting"));
}

static void t_a_new_category_replaces_the_categories(ctest_t *test) {
    vp_change_spec spec = {.change = 1, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_GROUP | POS_FIELD_PRICE,
                           .price_cents = 450, .group = VP_DOOR};
    pos_answered_products answered = changed(POS_TOOL_UPDATE_PRODUCT, 0);
    CHECK(test, vp_menu());
    spec.key = vp_key_of(30);
    answered.key = spec.key;
    CHECK(test, vp_change(&spec));
    CHECK(test, vp_says(&answered, "", "Requested; not yet on the POS.\n30 | Лимонада | 4.50 EUR | Вход | on sale | change waiting"));
}

static void t_an_update_of_a_waiting_add_stays_an_add(ctest_t *test) {
    vp_change_spec spec = {.change = 1, .rev = 2, .key = 8, .kind = POS_CHANGE_ADD, .mask = POS_FIELDS_ALL, .price_cents = 330,
                           .group = VP_SOFT, .name = "Тоник"};
    pos_answered_products answered = changed(POS_TOOL_UPDATE_PRODUCT, 8);
    CHECK(test, vp_menu() && vp_add_tonic(0) && vp_change(&spec));
    CHECK(test, vp_says(&answered, "", "Requested; not yet on the POS.\nnew-8 | Тоник | 3.30 EUR | Soft drinks | on sale | change waiting"));
}

static void t_an_update_to_the_same_values_is_unchanged(ctest_t *test) {
    pos_answered_products answered = unchanged(POS_TOOL_UPDATE_PRODUCT, 0);
    CHECK(test, vp_menu());
    answered.key = vp_key_of(17);
    CHECK(test, vp_says(&answered, "", "Unchanged; the product already reads so.\n17 | Gin tonic | 6.50 EUR | Cocktails | on sale | on the POS"));
}

static void t_remove_retires_and_restore_brings_back(ctest_t *test) {
    pos_answered_products remove = changed(POS_TOOL_REMOVE_PRODUCT, 0);
    pos_answered_products restore = changed(POS_TOOL_RESTORE_PRODUCT, 0);
    CHECK(test, vp_menu() && vp_retire(1, 18, 1));
    remove.key = vp_key_of(18);
    restore.key = remove.key;
    CHECK(test, vp_says(&remove, "", "Requested; not yet on the POS.\n18 | Mojito | 7.00 EUR | Cocktails | retired | change waiting"));
    CHECK(test, vp_lists("", VP_COCKTAILS, "1 product.\n17 | Gin tonic | 6.50 EUR | Cocktails | on sale | on the POS"));
    CHECK(test, vp_applied(1, remove.key, 18) && vp_retire(2, 18, 0));
    CHECK(test, vp_says(&restore, "", "Requested; not yet on the POS.\n18 | Mojito | 7.00 EUR | Cocktails | on sale | change waiting"));
}

static void t_a_failed_change_shows_the_pos_reason_and_can_be_retried(ctest_t *test) {
    pos_answered_products answered = changed(POS_TOOL_UPDATE_PRODUCT, 0);
    CHECK(test, vp_menu() && vp_update(1, 22, POS_FIELD_PRICE, 220) && vp_failed(1, 1, "Item is locked"));
    answered.key = vp_key_of(22);
    CHECK(test, vp_lists("espresso", 0, "1 product.\n22 | Espresso | 2.00 EUR | Hot drinks | on sale | last change failed: Item is locked"));
    CHECK(test, vp_changes_say(answered.key, "22: last change failed: Item is locked\nRequested: price 2.20 EUR.\n"
                                          "22 | Espresso | 2.00 EUR | Hot drinks | on sale | last change failed: Item is locked"));
}

static void t_a_failure_without_reason_says_so(ctest_t *test) {
    CHECK(test, vp_menu() && vp_update(1, 22, POS_FIELD_PRICE, 220) && vp_failed(1, 1, ""));
    CHECK(test, vp_changes_say(vp_key_of(22), "22: last change failed: no reason given\nRequested: price 2.20 EUR.\n"
                                           "22 | Espresso | 2.00 EUR | Hot drinks | on sale | last change failed: no reason given"));
}

static void t_removing_a_refused_add_discards_it(ctest_t *test) {
    pos_answered_products answered = vp_answered(POS_TOOL_REMOVE_PRODUCT, POS_OUTCOME_DROPPED);
    pos_key dropped = {.key = 8};
    CHECK(test, vp_menu() && vp_add_tonic(0) && vp_failed(1, 1, "Bad tax group"));
    CHECK(test, vp_lists("тоник", 0, "1 product.\nnew-8 | Тоник | 3.20 EUR | Soft drinks | on sale | last change failed: Bad tax group"));
    CHECK(test, vp_fold(POS_ITEM_DROPPED, &dropped, sizeof dropped));
    answered.key = 8;
    CHECK(test, vp_says(&answered, "", "Removed; the POS had refused to add it, so it never reached the POS."));
    CHECK(test, vp_lists_all("тоник", 0, "0 products."));
}

static void t_retiring_a_waiting_add_sends_it_off_sale(ctest_t *test) {
    pos_answered_products answered = changed(POS_TOOL_REMOVE_PRODUCT, 8);
    CHECK(test, vp_menu() && vp_add_tonic(1));
    CHECK(test, vp_says(&answered, "",
                     "Requested; not yet on the POS.\nnew-8 | Тоник | 3.20 EUR | Soft drinks | retired | change waiting"));
}

CTEST_SUITE("view_products_write", {"an_add_waits_under_a_new_id", t_an_add_waits_under_a_new_id},
            {"an_applied_add_takes_the_pos_id_and_keeps_the_new_id",
             t_an_applied_add_takes_the_pos_id_and_keeps_the_new_id},
            {"an_update_merges_into_the_waiting_change", t_an_update_merges_into_the_waiting_change},
            {"a_new_category_replaces_the_categories", t_a_new_category_replaces_the_categories},
            {"an_update_of_a_waiting_add_stays_an_add", t_an_update_of_a_waiting_add_stays_an_add},
            {"an_update_to_the_same_values_is_unchanged", t_an_update_to_the_same_values_is_unchanged},
            {"remove_retires_and_restore_brings_back", t_remove_retires_and_restore_brings_back},
            {"a_failed_change_shows_the_pos_reason_and_can_be_retried",
             t_a_failed_change_shows_the_pos_reason_and_can_be_retried},
            {"a_failure_without_reason_says_so", t_a_failure_without_reason_says_so},
            {"removing_a_refused_add_discards_it", t_removing_a_refused_add_discards_it},
            {"retiring_a_waiting_add_sends_it_off_sale", t_retiring_a_waiting_add_sends_it_off_sale})
