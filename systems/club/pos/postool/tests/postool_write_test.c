#include "ctest/ctest.h"
#include "systems/club/pos/postool/tests/ptfx.h"

static const char add_tonic[] = "{\"name\":\"Тоник\",\"category\":\"soft DRINKS\",\"price_eur\":\"3.20\"}";
static const char requested_tonic[] =
    "Requested; not yet on the POS.\nnew-8 | Тоник | 3.20 EUR | Soft drinks | on sale | change waiting";

static void expect(ctest_t *t, unsigned tool, const char *args, const char *text) {
    CHECK(t, ptfx_call(tool, args));
    CHECK(t, !ptfx_error());
    CHECK_EQ_STR(t, ptfx_text(), text);
}

static void open_menu(ctest_t *t) {
    CHECK(t, ptfx_open());
    ptfx_menu();
    CHECK_EQ_U64(t, ptfx_failures(), 0);
}

static pos_change_set_t last_change_set(ctest_t *t, size_t from_end) {
    size_t index = ptfx_logged() - from_end;
    CHECK_EQ_U64(t, ptfx_fact_type(index), POS_CHANGE_SET);
    return ptfx_change_set(index);
}

static void t_an_add_waits_under_a_new_id(ctest_t *t) {
    pos_change_set_t change;
    open_menu(t);
    expect(t, PTFX_ADD_PRODUCT, add_tonic, requested_tonic);
    CHECK_EQ_U64(t, ptfx_fact_type(ptfx_logged() - 1), POS_CHANGE_NAMED);
    change = last_change_set(t, 2);
    CHECK_EQ_U64(t, change.change, 1);
    CHECK_EQ_U64(t, change.rev, 1);
    CHECK_EQ_U64(t, change.key, 8);
    CHECK_EQ_U64(t, change.kind, POS_CHANGE_ADD);
    CHECK_EQ_U64(t, change.mask, POS_FIELDS_ALL);
    CHECK_EQ_I64(t, change.price_cents, 320);
    CHECK_EQ_U64(t, change.group, PTFX_SOFT);
    CHECK_EQ_U64(t, change.tax_group, PTFX_TAX);
    CHECK_EQ_U64(t, change.unit, PTFX_UNIT);
}

static void t_an_add_keeps_a_given_tax_group_and_unit(ctest_t *t) {
    pos_put_item_t other = ptfx_put_of(25, 300, PTFX_HOT);
    pos_change_set_t change;
    open_menu(t);
    other.tax_group = 3;
    other.unit = 4;
    ptfx_put(&other, "Tea");
    expect(t, PTFX_ADD_PRODUCT, "{\"name\":\"Glühwein\",\"category\":\"7\",\"price_cents\":450,\"tax_group\":2,\"unit\":4}",
           "Requested; not yet on the POS.\nnew-9 | Glühwein | 4.50 EUR | Hot drinks | on sale | change waiting");
    change = last_change_set(t, 2);
    CHECK_EQ_U64(t, change.tax_group, 2);
    CHECK_EQ_U64(t, change.unit, 4);
}

static void t_an_applied_add_takes_the_pos_id_and_keeps_the_new_id(ctest_t *t) {
    open_menu(t);
    expect(t, PTFX_ADD_PRODUCT, add_tonic, requested_tonic);
    ptfx_done(1, 1, 240);
    CHECK_EQ_U64(t, ptfx_fact_type(ptfx_logged() - 1), POS_CHANGE_APPLIED);
    expect(t, PTFX_LIST_PRODUCTS, "{\"search\":\"тоник\"}", "1 product.\n240 | Тоник | 3.20 EUR | Soft drinks | "
                                                            "on sale | on the POS");
    expect(t, PTFX_GET_PRODUCT_CHANGE, "{\"product_id\":240}",
           "240: no change waiting; the last change made here is on the POS.\n240 | Тоник | 3.20 EUR | Soft drinks | "
           "on sale | on the POS");
    expect(t, PTFX_GET_PRODUCT_CHANGE, "{\"product_id\":\"new-8\"}",
           "240: no change waiting; the last change made here is on the POS.\n240 | Тоник | 3.20 EUR | Soft drinks | "
           "on sale | on the POS");
    expect(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":\"new-8\",\"price_eur\":3.2}",
           "Unchanged; the product already reads so.\n240 | Тоник | 3.20 EUR | Soft drinks | on sale | on the POS");
}

static void t_an_update_merges_into_the_waiting_change(ctest_t *t) {
    pos_change_set_t change;
    open_menu(t);
    expect(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":17,\"price_eur\":7}",
           "Requested; not yet on the POS.\n17 | Gin tonic | 7.00 EUR | Cocktails | on sale | change waiting");
    change = last_change_set(t, 1);
    CHECK_EQ_U64(t, change.rev, 1);
    CHECK_EQ_U64(t, change.mask, POS_FIELD_PRICE);
    expect(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":\"17\",\"name\":\"Gin & tonic\"}",
           "Requested; not yet on the POS.\n17 | Gin & tonic | 7.00 EUR | Cocktails | on sale | change waiting");
    change = last_change_set(t, 2);
    CHECK_EQ_U64(t, ptfx_fact_type(ptfx_logged() - 1), POS_CHANGE_NAMED);
    CHECK_EQ_U64(t, change.change, 1);
    CHECK_EQ_U64(t, change.rev, 2);
    CHECK_EQ_U64(t, change.kind, POS_CHANGE_UPDATE);
    CHECK_EQ_U64(t, change.mask, POS_FIELD_PRICE | POS_FIELD_NAME);
    CHECK_EQ_I64(t, change.price_cents, 700);
    expect(t, PTFX_GET_PRODUCT_CHANGE, "{\"product_id\":17}",
           "17: change waiting.\nRequested: name \"Gin & tonic\", price 7.00 EUR.\n"
           "17 | Gin & tonic | 7.00 EUR | Cocktails | on sale | change waiting");
}

static void t_a_new_category_replaces_the_categories(ctest_t *t) {
    pos_change_set_t change;
    open_menu(t);
    expect(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":30,\"category\":\"Вход\",\"price_cents\":450}",
           "Requested; not yet on the POS.\n30 | Лимонада | 4.50 EUR | Вход | on sale | change waiting");
    change = last_change_set(t, 1);
    CHECK_EQ_U64(t, change.mask, POS_FIELD_GROUP | POS_FIELD_PRICE);
    CHECK_EQ_U64(t, change.group, PTFX_DOOR);
}

static void t_an_update_of_a_waiting_add_stays_an_add(ctest_t *t) {
    pos_change_set_t change;
    open_menu(t);
    expect(t, PTFX_ADD_PRODUCT, add_tonic, requested_tonic);
    expect(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":\"new-8\",\"price_cents\":330}",
           "Requested; not yet on the POS.\nnew-8 | Тоник | 3.30 EUR | Soft drinks | on sale | change waiting");
    change = last_change_set(t, 1);
    CHECK_EQ_U64(t, change.kind, POS_CHANGE_ADD);
    CHECK_EQ_U64(t, change.rev, 2);
    CHECK_EQ_U64(t, change.mask, POS_FIELDS_ALL);
}

static void t_an_update_to_the_same_values_is_unchanged(ctest_t *t) {
    size_t logged;
    open_menu(t);
    logged = ptfx_logged();
    expect(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":17,\"price_eur\":\"6.50\",\"name\":\"Gin tonic\"}",
           "Unchanged; the product already reads so.\n17 | Gin tonic | 6.50 EUR | Cocktails | on sale | on the POS");
    CHECK_EQ_U64(t, ptfx_logged(), logged + 1);
    CHECK_EQ_U64(t, ptfx_rejected(logged).reason, POS_REJECT_NO_CHANGE);
}

static void t_remove_retires_and_restore_brings_back(ctest_t *t) {
    pos_change_set_t change;
    open_menu(t);
    expect(t, PTFX_REMOVE_PRODUCT, "{\"product_id\":18}",
           "Requested; not yet on the POS.\n18 | Mojito | 7.00 EUR | Cocktails | retired | change waiting");
    change = last_change_set(t, 1);
    CHECK_EQ_U64(t, change.mask, POS_FIELD_SALES);
    CHECK_EQ_U64(t, change.forbid, 1);
    expect(t, PTFX_LIST_PRODUCTS, "{\"category\":\"Cocktails\"}",
           "1 product.\n17 | Gin tonic | 6.50 EUR | Cocktails | on sale | on the POS");
    ptfx_done(1, 1, 0);
    expect(t, PTFX_REMOVE_PRODUCT, "{\"product_id\":18}",
           "Unchanged; the product already reads so.\n18 | Mojito | 7.00 EUR | Cocktails | retired | on the POS");
    expect(t, PTFX_RESTORE_PRODUCT, "{\"product_id\":18}",
           "Requested; not yet on the POS.\n18 | Mojito | 7.00 EUR | Cocktails | on sale | change waiting");
    change = last_change_set(t, 1);
    CHECK_EQ_U64(t, change.forbid, 0);
    ptfx_done(2, 1, 0);
    expect(t, PTFX_RESTORE_PRODUCT, "{\"product_id\":\"new-2\"}",
           "Unchanged; the product already reads so.\n18 | Mojito | 7.00 EUR | Cocktails | on sale | on the POS");
}

static void t_a_failed_change_shows_the_pos_reason_and_can_be_retried(ctest_t *t) {
    pos_change_set_t change;
    open_menu(t);
    expect(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":22,\"price_eur\":2.2}",
           "Requested; not yet on the POS.\n22 | Espresso | 2.20 EUR | Hot drinks | on sale | change waiting");
    ptfx_refused(1, 1, "Item is locked");
    expect(t, PTFX_LIST_PRODUCTS, "{\"search\":\"espresso\"}", "1 product.\n22 | Espresso | 2.00 EUR | Hot drinks | "
                                                               "on sale | last change failed: Item is locked");
    expect(t, PTFX_GET_PRODUCT_CHANGE, "{\"product_id\":22}",
           "22: last change failed: Item is locked\nRequested: price 2.20 EUR.\n"
           "22 | Espresso | 2.00 EUR | Hot drinks | on sale | last change failed: Item is locked");
    expect(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":22,\"price_cents\":220}",
           "Requested; not yet on the POS.\n22 | Espresso | 2.20 EUR | Hot drinks | on sale | change waiting");
    change = last_change_set(t, 1);
    CHECK_EQ_U64(t, change.change, 1);
    CHECK_EQ_U64(t, change.rev, 2);
}

static void t_a_failure_without_reason_says_so(ctest_t *t) {
    open_menu(t);
    expect(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":22,\"price_eur\":2.2}",
           "Requested; not yet on the POS.\n22 | Espresso | 2.20 EUR | Hot drinks | on sale | change waiting");
    ptfx_refused(1, 1, "");
    expect(t, PTFX_GET_PRODUCT_CHANGE, "{\"product_id\":22}",
           "22: last change failed: no reason given\nRequested: price 2.20 EUR.\n"
           "22 | Espresso | 2.00 EUR | Hot drinks | on sale | last change failed: no reason given");
}

static void t_removing_a_refused_add_discards_it(ctest_t *t) {
    open_menu(t);
    expect(t, PTFX_ADD_PRODUCT, add_tonic, requested_tonic);
    ptfx_refused(1, 1, "Bad tax group");
    expect(t, PTFX_LIST_PRODUCTS, "{\"search\":\"тоник\"}", "1 product.\nnew-8 | Тоник | 3.20 EUR | Soft drinks | "
                                                            "on sale | last change failed: Bad tax group");
    expect(t, PTFX_REMOVE_PRODUCT, "{\"product_id\":\"new-8\"}",
           "Removed; the POS had refused to add it, so it never reached the POS.");
    CHECK_EQ_U64(t, ptfx_fact_type(ptfx_logged() - 1), POS_ITEM_DROPPED);
    expect(t, PTFX_LIST_PRODUCTS, "{\"search\":\"тоник\",\"include_retired\":true}", "0 products.");
    CHECK(t, ptfx_call(PTFX_GET_PRODUCT_CHANGE, "{\"product_id\":\"new-8\"}"));
    CHECK(t, ptfx_error());
    CHECK_EQ_STR(t, ptfx_text(), "unknown product_id; list_products shows the ids");
}

static void t_retiring_a_waiting_add_sends_it_off_sale(ctest_t *t) {
    pos_change_set_t change;
    open_menu(t);
    expect(t, PTFX_ADD_PRODUCT, add_tonic, requested_tonic);
    expect(t, PTFX_REMOVE_PRODUCT, "{\"product_id\":\"new-8\"}",
           "Requested; not yet on the POS.\nnew-8 | Тоник | 3.20 EUR | Soft drinks | retired | change waiting");
    change = last_change_set(t, 1);
    CHECK_EQ_U64(t, change.kind, POS_CHANGE_ADD);
    CHECK_EQ_U64(t, change.forbid, 1);
}

CTEST_SUITE("postool_write", {"an_add_waits_under_a_new_id", t_an_add_waits_under_a_new_id},
            {"an_add_keeps_a_given_tax_group_and_unit", t_an_add_keeps_a_given_tax_group_and_unit},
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
