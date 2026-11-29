#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/pos/catalog/tests/posfx.h"

static pos_slice_t g_catalog;

static void reset_menu(void) {
    memset(&g_catalog, 0, sizeof g_catalog);
    posfx_menu(&g_catalog);
}

static uint8_t add_reason(const pos_request_add_t *add) {
    if (posfx_request_add(&g_catalog, add) != 1) return 0;
    return posfx_reason(0);
}

static pos_change_set_t change_set_fact(void) {
    pos_change_set_t set;
    memset(&set, 0xFF, sizeof set);
    (void)ev_get(posfx_fact(0), pos_type(POS_CHANGE_SET), &set, sizeof set);
    return set;
}

static uint8_t name_reason(const char *name) {
    pos_request_add_t add = posfx_add(name, 300, POSFX_SOFT);
    return add_reason(&add);
}

static void t_names_that_are_not_request_names_are_bad_name(ctest_t *t) {
    reset_menu();
    CHECK_EQ_U64(t, name_reason(""), POS_REJECT_BAD_NAME);
    CHECK_EQ_U64(t, name_reason(" Боза"), POS_REJECT_BAD_NAME);
    CHECK_EQ_U64(t, name_reason("Боза "), POS_REJECT_BAD_NAME);
    CHECK_EQ_U64(t, name_reason("Бо\tза"), POS_REJECT_BAD_NAME);
    CHECK_EQ_U64(t, name_reason("Бо\x7Fза"), POS_REJECT_BAD_NAME);
    CHECK_EQ_U64(t, name_reason("Bo\xC1\x81za"), POS_REJECT_BAD_NAME);
    CHECK_EQ_U64(t, posfx_rejected(0).command, POS_REQUEST_ADD);
    CHECK_EQ_U64(t, g_catalog.n_changes, 0);
}

static void t_a_bad_name_is_reported_before_a_bad_price(ctest_t *t) {
    pos_request_add_t add = posfx_add("", -5, 0);
    reset_menu();
    CHECK_EQ_U64(t, add_reason(&add), POS_REJECT_BAD_NAME);
}

static void t_prices_outside_0_to_1000_eur_are_bad_price(ctest_t *t) {
    pos_request_add_t add = posfx_add("Боза", -1, 0);
    reset_menu();
    CHECK_EQ_U64(t, add_reason(&add), POS_REJECT_BAD_PRICE);
    add.price_cents = POS_PRICE_MAX_CENTS + 1;
    CHECK_EQ_U64(t, add_reason(&add), POS_REJECT_BAD_PRICE);
    add.price_cents = POS_PRICE_MAX_CENTS;
    add.group = POSFX_SOFT;
    CHECK_EQ_U64(t, posfx_request_add(&g_catalog, &add), 2);
    add = posfx_add("Вода", 0, POSFX_SOFT);
    CHECK_EQ_U64(t, posfx_request_add(&g_catalog, &add), 2);
}

static void t_a_group_not_in_the_catalog_is_unknown_group(ctest_t *t) {
    pos_request_add_t add = posfx_add("Боза", 300, 0);
    reset_menu();
    CHECK_EQ_U64(t, add_reason(&add), POS_REJECT_UNKNOWN_GROUP);
    add.group = 99;
    CHECK_EQ_U64(t, add_reason(&add), POS_REJECT_UNKNOWN_GROUP);
}

static void t_tax_group_and_unit_must_be_in_use_on_the_pos(ctest_t *t) {
    pos_request_add_t add = posfx_add("Боза", 300, POSFX_SOFT);
    pos_put_item_t deleted = posfx_item(50, POSFX_MOJITO, 100, POSFX_SOFT);
    reset_menu();
    add.tax_group = 8;
    add.unit = 6;
    CHECK_EQ_U64(t, add_reason(&add), POS_REJECT_UNKNOWN_TAX_GROUP);
    add.tax_group = POSFX_TAX;
    CHECK_EQ_U64(t, add_reason(&add), POS_REJECT_UNKNOWN_UNIT);
    deleted.status = POS_STATUS_DELETED;
    deleted.tax_group = 8;
    deleted.unit = 6;
    (void)posfx_put_item(&g_catalog, &deleted);
    add.tax_group = 8;
    CHECK_EQ_U64(t, posfx_request_add(&g_catalog, &add), 2);
    CHECK_EQ_U64(t, change_set_fact().tax_group, 8);
    CHECK_EQ_U64(t, change_set_fact().unit, 6);
}

static void t_values_of_a_local_add_are_not_in_use(ctest_t *t) {
    pos_request_add_t add = posfx_add("Боза", 300, POSFX_SOFT);
    pos_put_item_t odd = posfx_item(50, POSFX_MOJITO, 100, POSFX_SOFT);
    reset_menu();
    odd.tax_group = 8;
    (void)posfx_put_item(&g_catalog, &odd);
    add.tax_group = 8;
    CHECK_EQ_U64(t, posfx_request_add(&g_catalog, &add), 2);
    odd.tax_group = POSFX_TAX;
    CHECK_EQ_U64(t, posfx_put_item(&g_catalog, &odd), 1);
    add = posfx_add("Кефир", 300, POSFX_SOFT);
    add.tax_group = 8;
    CHECK_EQ_U64(t, add_reason(&add), POS_REJECT_UNKNOWN_TAX_GROUP);
}

static void t_a_group_without_a_default_source_needs_both_values(ctest_t *t) {
    pos_request_add_t add = posfx_add("Шот", 300, 12);
    reset_menu();
    (void)posfx_put_group(&g_catalog, 12, "Специалитети");
    CHECK_EQ_U64(t, add_reason(&add), POS_REJECT_NO_DEFAULTS);
    add.tax_group = POSFX_TAX;
    CHECK_EQ_U64(t, add_reason(&add), POS_REJECT_NO_DEFAULTS);
    add.unit = POSFX_UNIT;
    CHECK_EQ_U64(t, posfx_request_add(&g_catalog, &add), 2);
}

static void t_defaults_come_from_the_newest_item_on_sale(ctest_t *t) {
    pos_put_item_t newer = posfx_item(50, POSFX_MOJITO, 900, POSFX_COCKTAILS);
    pos_put_item_t retired = posfx_item(60, 50, 900, POSFX_COCKTAILS);
    pos_request_add_t add = posfx_add("Негрони", 900, POSFX_COCKTAILS);
    reset_menu();
    newer.tax_group = 4;
    newer.unit = 3;
    retired.tax_group = 6;
    retired.unit = 5;
    retired.forbid = 1;
    (void)posfx_put_item(&g_catalog, &newer);
    (void)posfx_put_item(&g_catalog, &retired);
    CHECK_EQ_U64(t, posfx_request_add(&g_catalog, &add), 2);
    CHECK_EQ_U64(t, change_set_fact().tax_group, 4);
    CHECK_EQ_U64(t, change_set_fact().unit, 3);
}

static void t_defaults_fall_back_to_a_forbidden_item(ctest_t *t) {
    pos_put_item_t retired = posfx_item(50, POSFX_MOJITO, 300, 12);
    pos_put_item_t deleted = posfx_item(60, 50, 300, 12);
    pos_request_add_t add = posfx_add("Шот", 300, 12);
    reset_menu();
    (void)posfx_put_group(&g_catalog, 12, "Специалитети");
    retired.forbid = 1;
    retired.unit = 3;
    deleted.status = POS_STATUS_DELETED;
    deleted.unit = 7;
    (void)posfx_put_item(&g_catalog, &retired);
    (void)posfx_put_item(&g_catalog, &deleted);
    CHECK_EQ_U64(t, posfx_request_add(&g_catalog, &add), 2);
    CHECK_EQ_U64(t, change_set_fact().tax_group, POSFX_TAX);
    CHECK_EQ_U64(t, change_set_fact().unit, 3);
}

static void t_a_given_value_is_kept_and_the_other_defaulted(ctest_t *t) {
    pos_request_add_t add = posfx_add("Боза", 300, POSFX_SOFT);
    pos_put_item_t other = posfx_item(50, POSFX_MOJITO, 100, POSFX_HOT);
    reset_menu();
    other.unit = 3;
    (void)posfx_put_item(&g_catalog, &other);
    add.unit = 3;
    CHECK_EQ_U64(t, posfx_request_add(&g_catalog, &add), 2);
    CHECK_EQ_U64(t, change_set_fact().tax_group, POSFX_TAX);
    CHECK_EQ_U64(t, change_set_fact().unit, 3);
}

static void t_an_accepted_add_is_a_waiting_local_item(ctest_t *t) {
    pos_request_add_t add = posfx_add("Боза", 350, POSFX_SOFT);
    pos_change_set_t set;
    pos_view_t view;
    reset_menu();
    CHECK_EQ_U64(t, posfx_request_add(&g_catalog, &add), 2);
    set = change_set_fact();
    CHECK_EQ_U64(t, set.change, 1);
    CHECK_EQ_U64(t, set.rev, 1);
    CHECK_EQ_U64(t, set.key, 5);
    CHECK_EQ_U64(t, set.kind, POS_CHANGE_ADD);
    CHECK_EQ_U64(t, set.mask, POS_FIELDS_ALL);
    CHECK_EQ_U64(t, set.forbid, 0);
    CHECK_EQ_U64(t, posfx_type(1), POS_CHANGE_NAMED);
    view = posfx_view(&g_catalog, 5);
    CHECK(t, posfx_is(view.name, "Боза"));
    CHECK(t, posfx_is(view.inv, "CLUB-5"));
    CHECK_EQ_I64(t, view.price_cents, 350);
    CHECK_EQ_U64(t, view.groups[0], POSFX_SOFT);
    CHECK_EQ_U64(t, view.tax_group, POSFX_TAX);
    CHECK_EQ_U64(t, view.flags, POS_FLAG_LOCAL);
    CHECK_EQ_U64(t, view.pos_id, 0);
    CHECK_EQ_U64(t, view.sale, POS_SALE_ON);
    CHECK_EQ_U64(t, view.sync, POS_SYNC_WAITING);
    CHECK_EQ_U64(t, view.change, 1);
}

static void t_a_fold_equal_name_on_sale_in_the_group_is_a_duplicate(ctest_t *t) {
    pos_request_add_t add = posfx_add("gin TONIC", 650, POSFX_COCKTAILS);
    reset_menu();
    CHECK_EQ_U64(t, add_reason(&add), POS_REJECT_DUPLICATE_NAME);
    CHECK_EQ_U64(t, posfx_rejected(0).other, 1);
    add = posfx_add("МОХИТО", 650, POSFX_COCKTAILS);
    CHECK_EQ_U64(t, add_reason(&add), POS_REJECT_DUPLICATE_NAME);
    CHECK_EQ_U64(t, posfx_rejected(0).other, 4);
    add = posfx_add("Gin tonic", 650, POSFX_SOFT);
    CHECK_EQ_U64(t, posfx_request_add(&g_catalog, &add), 2);
}

static void t_a_waiting_add_blocks_a_second_add_with_its_name(ctest_t *t) {
    pos_request_add_t add = posfx_add("Боза", 300, POSFX_SOFT);
    reset_menu();
    CHECK_EQ_U64(t, posfx_request_add(&g_catalog, &add), 2);
    add = posfx_add("БОЗА", 320, POSFX_SOFT);
    CHECK_EQ_U64(t, add_reason(&add), POS_REJECT_DUPLICATE_NAME);
    CHECK_EQ_U64(t, posfx_rejected(0).other, 5);
}

static void t_a_retired_item_does_not_block_its_name(ctest_t *t) {
    pos_put_item_t retired = posfx_item(POSFX_GIN, 0, 650, POSFX_COCKTAILS);
    pos_request_add_t add = posfx_add("Gin tonic", 650, POSFX_COCKTAILS);
    reset_menu();
    retired.forbid = 1;
    (void)posfx_put_item(&g_catalog, &retired);
    CHECK_EQ_U64(t, posfx_request_add(&g_catalog, &add), 2);
}

static void t_the_key_skips_club_numbers_already_on_the_pos(ctest_t *t) {
    pos_put_item_t taken = posfx_item(50, POSFX_MOJITO, 100, POSFX_SOFT);
    pos_put_item_t lower = posfx_item(51, 50, 100, POSFX_SOFT);
    pos_request_add_t add = posfx_add("Боза", 300, POSFX_SOFT);
    reset_menu();
    posfx_copy(taken.inv, sizeof taken.inv, "CLUB-7");
    posfx_copy(lower.inv, sizeof lower.inv, "club-8");
    (void)posfx_put_item(&g_catalog, &taken);
    (void)posfx_put_item(&g_catalog, &lower);
    CHECK_EQ_U64(t, g_catalog.next_key, 7);
    CHECK_EQ_U64(t, posfx_request_add(&g_catalog, &add), 2);
    CHECK_EQ_U64(t, change_set_fact().key, 9);
    CHECK(t, posfx_inv_is(&g_catalog, 9, "CLUB-9"));
    CHECK_EQ_U64(t, g_catalog.next_key, 10);
}

static void t_a_cut_club_number_does_not_take_a_key(ctest_t *t) {
    pos_put_item_t cut = posfx_item(50, POSFX_MOJITO, 100, POSFX_SOFT);
    pos_request_add_t add = posfx_add("Боза", 300, POSFX_SOFT);
    reset_menu();
    posfx_copy(cut.inv, sizeof cut.inv, "CLUB-6");
    cut.flags = POS_FLAG_INV_CUT;
    (void)posfx_put_item(&g_catalog, &cut);
    CHECK_EQ_U64(t, posfx_request_add(&g_catalog, &add), 2);
    CHECK_EQ_U64(t, change_set_fact().key, 6);
}

CTEST_SUITE("catalog_add",
    {"names_that_are_not_request_names_are_bad_name", t_names_that_are_not_request_names_are_bad_name},
    {"a_bad_name_is_reported_before_a_bad_price", t_a_bad_name_is_reported_before_a_bad_price},
    {"prices_outside_0_to_1000_eur_are_bad_price", t_prices_outside_0_to_1000_eur_are_bad_price},
    {"a_group_not_in_the_catalog_is_unknown_group", t_a_group_not_in_the_catalog_is_unknown_group},
    {"tax_group_and_unit_must_be_in_use_on_the_pos", t_tax_group_and_unit_must_be_in_use_on_the_pos},
    {"values_of_a_local_add_are_not_in_use", t_values_of_a_local_add_are_not_in_use},
    {"a_group_without_a_default_source_needs_both_values", t_a_group_without_a_default_source_needs_both_values},
    {"defaults_come_from_the_newest_item_on_sale", t_defaults_come_from_the_newest_item_on_sale},
    {"defaults_fall_back_to_a_forbidden_item", t_defaults_fall_back_to_a_forbidden_item},
    {"a_given_value_is_kept_and_the_other_defaulted", t_a_given_value_is_kept_and_the_other_defaulted},
    {"an_accepted_add_is_a_waiting_local_item", t_an_accepted_add_is_a_waiting_local_item},
    {"a_fold_equal_name_on_sale_in_the_group_is_a_duplicate", t_a_fold_equal_name_on_sale_in_the_group_is_a_duplicate},
    {"a_waiting_add_blocks_a_second_add_with_its_name", t_a_waiting_add_blocks_a_second_add_with_its_name},
    {"a_retired_item_does_not_block_its_name", t_a_retired_item_does_not_block_its_name},
    {"the_key_skips_club_numbers_already_on_the_pos", t_the_key_skips_club_numbers_already_on_the_pos},
    {"a_cut_club_number_does_not_take_a_key", t_a_cut_club_number_does_not_take_a_key})
