#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/changes/tests/changes_bench.h"

static uint8_t add_reason(const pos_request_add *add) {
    if (bench_request_add(add) != 1) return 0;
    return bench_reason(0);
}

static const pos_change_set *change_set_fact(void) {
    return bench_set_fact(0);
}

static uint8_t name_reason(const char *name) {
    pos_request_add add = changes_bench_add(name, 300, BENCH_SOFT);
    return add_reason(&add);
}

static void t_names_that_are_not_request_names_are_bad_name(ctest_t *test) {
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, name_reason(""), POS_REJECT_BAD_NAME);
    CHECK_EQ_U64(test, name_reason(" Боза"), POS_REJECT_BAD_NAME);
    CHECK_EQ_U64(test, name_reason("Боза "), POS_REJECT_BAD_NAME);
    CHECK_EQ_U64(test, name_reason("Бо\tза"), POS_REJECT_BAD_NAME);
    CHECK_EQ_U64(test, name_reason("Бо\x7Fза"), POS_REJECT_BAD_NAME);
    CHECK_EQ_U64(test, name_reason("Bo\xC1\x81za"), POS_REJECT_BAD_NAME);
    CHECK_EQ_U64(test, bench_rejected(0).command, POS_COMMAND_REQUEST_ADD);
    CHECK_EQ_U64(test, bench_menu()->n_changes, 0);
}

static void t_a_bad_name_is_reported_before_a_bad_price(ctest_t *test) {
    pos_request_add add = changes_bench_add("", -5, 0);
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, add_reason(&add), POS_REJECT_BAD_NAME);
}

static void t_prices_outside_0_to_1000_eur_are_bad_price(ctest_t *test) {
    pos_request_add add = changes_bench_add("Боза", -1, 0);
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, add_reason(&add), POS_REJECT_BAD_PRICE);
    add.price_cents = POS_PRICE_MAX_CENTS + 1;
    CHECK_EQ_U64(test, add_reason(&add), POS_REJECT_BAD_PRICE);
    add.price_cents = POS_PRICE_MAX_CENTS;
    add.group = BENCH_SOFT;
    CHECK_EQ_U64(test, bench_request_add(&add), 2);
    add = changes_bench_add("Вода", 0, BENCH_SOFT);
    CHECK_EQ_U64(test, bench_request_add(&add), 2);
}

static void t_a_group_not_in_the_catalog_is_unknown_group(ctest_t *test) {
    pos_request_add add = changes_bench_add("Боза", 300, 0);
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, add_reason(&add), POS_REJECT_UNKNOWN_GROUP);
    add.group = 99;
    CHECK_EQ_U64(test, add_reason(&add), POS_REJECT_UNKNOWN_GROUP);
}

static void t_tax_group_and_unit_must_be_in_use_on_the_pos(ctest_t *test) {
    pos_request_add add = changes_bench_add("Боза", 300, BENCH_SOFT);
    pos_put_item deleted = changes_bench_item(50, BENCH_MOJITO, 100, BENCH_SOFT);
    CHECK(test, bench_open_menu());
    add.tax_group = 8;
    add.unit = 6;
    CHECK_EQ_U64(test, add_reason(&add), POS_REJECT_UNKNOWN_TAX_GROUP);
    add.tax_group = BENCH_TAX;
    CHECK_EQ_U64(test, add_reason(&add), POS_REJECT_UNKNOWN_UNIT);
    deleted.status = POS_STATUS_DELETED;
    deleted.tax_group = 8;
    deleted.unit = 6;
    (void)changes_bench_put_item(&deleted);
    add.tax_group = 8;
    CHECK_EQ_U64(test, bench_request_add(&add), 2);
    CHECK_EQ_U64(test, change_set_fact()->tax_group, 8);
    CHECK_EQ_U64(test, change_set_fact()->unit, 6);
}

static void t_values_of_a_local_add_are_not_in_use(ctest_t *test) {
    pos_request_add add = changes_bench_add("Боза", 300, BENCH_SOFT);
    pos_put_item odd = changes_bench_item(50, BENCH_MOJITO, 100, BENCH_SOFT);
    CHECK(test, bench_open_menu());
    odd.tax_group = 8;
    (void)changes_bench_put_item(&odd);
    add.tax_group = 8;
    CHECK_EQ_U64(test, bench_request_add(&add), 2);
    odd.tax_group = BENCH_TAX;
    CHECK_EQ_U64(test, changes_bench_put_item(&odd), EVTEST_OK);
    CHECK_EQ_U64(test, changes_bench_outputs(), 1);
    add = changes_bench_add("Кефир", 300, BENCH_SOFT);
    add.tax_group = 8;
    CHECK_EQ_U64(test, add_reason(&add), POS_REJECT_UNKNOWN_TAX_GROUP);
}

static void t_a_group_without_a_default_source_needs_both_values(ctest_t *test) {
    pos_request_add add = changes_bench_add("Шот", 300, 12);
    CHECK(test, bench_open_menu());
    (void)changes_bench_put_group(12, "Специалитети");
    CHECK_EQ_U64(test, add_reason(&add), POS_REJECT_NO_DEFAULTS);
    add.tax_group = BENCH_TAX;
    CHECK_EQ_U64(test, add_reason(&add), POS_REJECT_NO_DEFAULTS);
    add.unit = BENCH_UNIT;
    CHECK_EQ_U64(test, bench_request_add(&add), 2);
}

static void t_defaults_come_from_the_newest_item_on_sale(ctest_t *test) {
    pos_put_item newer = changes_bench_item(50, BENCH_MOJITO, 900, BENCH_COCKTAILS);
    pos_put_item retired = changes_bench_item(60, 50, 900, BENCH_COCKTAILS);
    pos_request_add add = changes_bench_add("Негрони", 900, BENCH_COCKTAILS);
    CHECK(test, bench_open_menu());
    newer.tax_group = 4;
    newer.unit = 3;
    retired.tax_group = 6;
    retired.unit = 5;
    retired.forbid = 1;
    (void)changes_bench_put_item(&newer);
    (void)changes_bench_put_item(&retired);
    CHECK_EQ_U64(test, bench_request_add(&add), 2);
    CHECK_EQ_U64(test, change_set_fact()->tax_group, 4);
    CHECK_EQ_U64(test, change_set_fact()->unit, 3);
}

static void t_defaults_fall_back_to_a_forbidden_item(ctest_t *test) {
    pos_put_item retired = changes_bench_item(50, BENCH_MOJITO, 300, 12);
    pos_put_item deleted = changes_bench_item(60, 50, 300, 12);
    pos_request_add add = changes_bench_add("Шот", 300, 12);
    CHECK(test, bench_open_menu());
    (void)changes_bench_put_group(12, "Специалитети");
    retired.forbid = 1;
    retired.unit = 3;
    deleted.status = POS_STATUS_DELETED;
    deleted.unit = 7;
    (void)changes_bench_put_item(&retired);
    (void)changes_bench_put_item(&deleted);
    CHECK_EQ_U64(test, bench_request_add(&add), 2);
    CHECK_EQ_U64(test, change_set_fact()->tax_group, BENCH_TAX);
    CHECK_EQ_U64(test, change_set_fact()->unit, 3);
}

static void t_a_given_value_is_kept_and_the_other_defaulted(ctest_t *test) {
    pos_request_add add = changes_bench_add("Боза", 300, BENCH_SOFT);
    pos_put_item other = changes_bench_item(50, BENCH_MOJITO, 100, BENCH_HOT);
    CHECK(test, bench_open_menu());
    other.unit = 3;
    (void)changes_bench_put_item(&other);
    add.unit = 3;
    CHECK_EQ_U64(test, bench_request_add(&add), 2);
    CHECK_EQ_U64(test, change_set_fact()->tax_group, BENCH_TAX);
    CHECK_EQ_U64(test, change_set_fact()->unit, 3);
}

static void t_an_accepted_add_is_a_waiting_local_item(ctest_t *test) {
    pos_request_add add = changes_bench_add("Боза", 350, BENCH_SOFT);
    pos_change_set set;
    items_view view;
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, bench_request_add(&add), 2);
    set = *change_set_fact();
    CHECK_EQ_U64(test, set.change, 1);
    CHECK_EQ_U64(test, set.rev, 1);
    CHECK_EQ_U64(test, set.key, 5);
    CHECK_EQ_U64(test, set.kind, POS_CHANGE_ADD);
    CHECK_EQ_U64(test, set.mask, POS_FIELDS_ALL);
    CHECK_EQ_U64(test, set.forbid, 0);
    CHECK_EQ_U64(test, bench_kind(1), POS_CHANGE_NAMED);
    view = *bench_view(5);
    CHECK(test, changes_bench_is(view.name, "Боза"));
    CHECK(test, changes_bench_is(view.inv, "CLUB-5"));
    CHECK_EQ_I64(test, view.price_cents, 350);
    CHECK_EQ_U64(test, view.groups[0], BENCH_SOFT);
    CHECK_EQ_U64(test, view.tax_group, BENCH_TAX);
    CHECK_EQ_U64(test, view.flags, POS_FLAG_LOCAL);
    CHECK_EQ_U64(test, view.pos_id, 0);
    CHECK_EQ_U64(test, view.sale, ITEMS_SALE_ON);
    CHECK_EQ_U64(test, view.sync, ITEMS_SYNC_WAITING);
    CHECK_EQ_U64(test, view.change, 1);
}

static void t_a_fold_equal_name_on_sale_in_the_group_is_a_duplicate(ctest_t *test) {
    pos_request_add add = changes_bench_add("gin TONIC", 650, BENCH_COCKTAILS);
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, add_reason(&add), POS_REJECT_DUPLICATE_NAME);
    CHECK_EQ_U64(test, bench_rejected(0).other, 1);
    add = changes_bench_add("МОХИТО", 650, BENCH_COCKTAILS);
    CHECK_EQ_U64(test, add_reason(&add), POS_REJECT_DUPLICATE_NAME);
    CHECK_EQ_U64(test, bench_rejected(0).other, 4);
    add = changes_bench_add("Gin tonic", 650, BENCH_SOFT);
    CHECK_EQ_U64(test, bench_request_add(&add), 2);
}

static void t_a_waiting_add_blocks_a_second_add_with_its_name(ctest_t *test) {
    pos_request_add add = changes_bench_add("Боза", 300, BENCH_SOFT);
    CHECK(test, bench_open_menu());
    CHECK_EQ_U64(test, bench_request_add(&add), 2);
    add = changes_bench_add("БОЗА", 320, BENCH_SOFT);
    CHECK_EQ_U64(test, add_reason(&add), POS_REJECT_DUPLICATE_NAME);
    CHECK_EQ_U64(test, bench_rejected(0).other, 5);
}

static void t_a_retired_item_does_not_block_its_name(ctest_t *test) {
    pos_put_item retired = changes_bench_item(BENCH_GIN, 0, 650, BENCH_COCKTAILS);
    pos_request_add add = changes_bench_add("Gin tonic", 650, BENCH_COCKTAILS);
    CHECK(test, bench_open_menu());
    retired.forbid = 1;
    (void)changes_bench_put_item(&retired);
    CHECK_EQ_U64(test, bench_request_add(&add), 2);
}

static void t_the_key_skips_club_numbers_already_on_the_pos(ctest_t *test) {
    pos_put_item taken = changes_bench_item(50, BENCH_MOJITO, 100, BENCH_SOFT);
    pos_put_item lower = changes_bench_item(51, 50, 100, BENCH_SOFT);
    pos_request_add add = changes_bench_add("Боза", 300, BENCH_SOFT);
    CHECK(test, bench_open_menu());
    changes_bench_copy(taken.inv, sizeof taken.inv, "CLUB-7");
    changes_bench_copy(lower.inv, sizeof lower.inv, "club-8");
    (void)changes_bench_put_item(&taken);
    (void)changes_bench_put_item(&lower);
    CHECK_EQ_U64(test, bench_menu()->next_key, 7);
    CHECK_EQ_U64(test, bench_request_add(&add), 2);
    CHECK_EQ_U64(test, change_set_fact()->key, 9);
    CHECK(test, bench_inv_is(9, "CLUB-9"));
    CHECK_EQ_U64(test, bench_menu()->next_key, 10);
}

static void t_a_cut_club_number_does_not_take_a_key(ctest_t *test) {
    pos_put_item cut = changes_bench_item(50, BENCH_MOJITO, 100, BENCH_SOFT);
    pos_request_add add = changes_bench_add("Боза", 300, BENCH_SOFT);
    CHECK(test, bench_open_menu());
    changes_bench_copy(cut.inv, sizeof cut.inv, "CLUB-6");
    cut.flags = POS_FLAG_INV_CUT;
    (void)changes_bench_put_item(&cut);
    CHECK_EQ_U64(test, bench_request_add(&add), 2);
    CHECK_EQ_U64(test, change_set_fact()->key, 6);
}

CTEST_SUITE("changes_add",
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
