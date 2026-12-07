#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/items/tests/items_bench.h"

static void check_bad_put(ctest_t *test, const pos_put_item *put) {
    CHECK_EQ_I64(test, bench_put_item(put), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 1);
    CHECK_EQ_U64(test, items_bench_rejected(0).reason, POS_REJECT_BAD_COMMAND);
    CHECK_EQ_U64(test, items_bench_rejected(0).command, POS_COMMAND_PUT_ITEM);
    CHECK_EQ_U64(test, items_bench_rejected(0).pos_id, put->pos_id);
}

static void t_put_item_with_bad_ids_counts_or_flags_is_bad_command(ctest_t *test) {
    pos_put_item put = bench_item(0, 0, 100, BENCH_HOT);
    CHECK(test, items_bench_open_menu());
    check_bad_put(test, &put);
    put = bench_item(60, 0, 100, BENCH_HOT);
    put.n_groups = 5;
    check_bad_put(test, &put);
    put = bench_item(60, 0, 100, 0);
    put.n_groups = 1;
    check_bad_put(test, &put);
    put = bench_item(60, 0, 100, BENCH_HOT);
    put.groups[1] = BENCH_SOFT;
    check_bad_put(test, &put);
    put = bench_item(60, 0, 100, BENCH_HOT);
    put.status = 2;
    check_bad_put(test, &put);
    put = bench_item(60, 0, 100, BENCH_HOT);
    put.forbid = 2;
    check_bad_put(test, &put);
    put = bench_item(60, 0, 100, BENCH_HOT);
    put.flags = POS_FLAG_NAME_CUT;
    check_bad_put(test, &put);
    put = bench_item(60, 0, 100, POS_GROUP_LOCAL + 1u);
    check_bad_put(test, &put);
    CHECK_EQ_U64(test, items_bench_menu()->n_rejected, 8);
}

static void t_put_item_with_an_invalid_inventory_number_is_bad_command(ctest_t *test) {
    pos_put_item put = bench_item(BENCH_GIN, 0, 650, BENCH_COCKTAILS);
    CHECK(test, items_bench_open_menu());
    put.inv[2] = (char)0xC0;
    check_bad_put(test, &put);
    CHECK_EQ_U64(test, items_bench_rejected(0).key, items_key_of_pos_id(items_bench_menu(), BENCH_GIN));
    put = bench_item(BENCH_GIN, 0, 650, BENCH_COCKTAILS);
    put.inv[19] = 'X';
    put.inv[10] = 0;
    check_bad_put(test, &put);
}

static void t_bad_put_emits_no_gone_facts(ctest_t *test) {
    pos_put_item put = bench_item(BENCH_MOJITO, 0, 750, BENCH_COCKTAILS);
    CHECK(test, items_bench_open_menu());
    put.status = 7;
    check_bad_put(test, &put);
    CHECK_EQ_U64(test, items_bench_menu()->items[0].flags & POS_FLAG_GONE, 0);
}

static void t_new_put_sets_an_item_with_the_next_key_and_copies_corr(ctest_t *test) {
    pos_put_item put = bench_item(50, BENCH_MOJITO, 300, BENCH_SOFT);
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, items_bench_open_menu());
    CHECK_EQ_I64(test, bench_put_item(&put), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 1);
    CHECK_EQ_U64(test, items_bench_kind(0), POS_ITEM_SET);
    CHECK_EQ_U64(test, bench_item_set(0).key, 5);
    CHECK_EQ_U64(test, bench_item_set(0).pos_id, 50);
    CHECK_EQ_U64(test, bench_item_set(0).flags, 0);
    CHECK_EQ_STR(test, bench_item_set(0).inv, "BAR-50");
    CHECK(test, evtest_output(&items_bench_kit()->bench, 0, &head, &payload));
    CHECK_EQ_I64(test, head.time_us, (int64_t)BENCH_NOW * 1000000);
    CHECK_EQ_U64(test, items_key_of_pos_id(items_bench_menu(), 50), 5);
    CHECK_EQ_U64(test, items_bench_menu()->next_key, 6);
}

static void t_identical_put_yields_nothing(ctest_t *test) {
    pos_put_item put = bench_item(BENCH_ESPRESSO, BENCH_GIN, 200, BENCH_HOT);
    CHECK(test, items_bench_open_menu());
    CHECK_EQ_I64(test, bench_put_item(&put), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 0);
    CHECK_EQ_I64(test, items_bench_put_name(BENCH_ESPRESSO, "Espresso"), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 0);
    CHECK_EQ_I64(test, bench_put_group(BENCH_HOT, "Hot drinks"), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 0);
}

static void t_changed_put_is_an_outside_edit(ctest_t *test) {
    pos_put_item put = bench_item(BENCH_ESPRESSO, BENCH_GIN, 220, BENCH_HOT);
    CHECK(test, items_bench_open_menu());
    CHECK_EQ_I64(test, bench_put_item(&put), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 1);
    CHECK_EQ_U64(test, bench_item_set(0).key, 2);
    CHECK_EQ_U64(test, bench_item_set(0).flags, POS_FLAG_OUTSIDE);
    CHECK_EQ_U64(test, items_bench_view(2).last, ITEMS_LAST_OUTSIDE);
    CHECK_EQ_I64(test, items_bench_view(2).price_cents, 220);
}

static void t_outside_is_clear_for_fields_a_waiting_change_covers(ctest_t *test) {
    pos_change_set reprice = bench_change_fact(1, 2, POS_CHANGE_UPDATE, POS_FIELD_PRICE);
    pos_put_item put = bench_item(BENCH_ESPRESSO, BENCH_GIN, 220, BENCH_HOT);
    CHECK(test, items_bench_open_menu());
    reprice.price_cents = 250;
    CHECK(test, bench_change_set_fact(&reprice));
    CHECK_EQ_I64(test, bench_put_item(&put), EVTEST_OK);
    CHECK_EQ_U64(test, bench_item_set(0).flags, 0);
    CHECK_EQ_I64(test, items_bench_view(2).price_cents, 250);
    CHECK_EQ_U64(test, items_bench_view(2).last, ITEMS_LAST_NONE);
    put.forbid = 1;
    CHECK_EQ_I64(test, bench_put_item(&put), EVTEST_OK);
    CHECK_EQ_U64(test, bench_item_set(0).flags, POS_FLAG_OUTSIDE);
}

static void t_tax_unit_status_and_inventory_are_never_covered(ctest_t *test) {
    pos_change_set all = bench_change_fact(1, 2, POS_CHANGE_UPDATE, POS_FIELD_PRICE | POS_FIELD_SALES);
    pos_put_item put = bench_item(BENCH_ESPRESSO, BENCH_GIN, 200, BENCH_HOT);
    CHECK(test, items_bench_open_menu());
    all.price_cents = 250;
    CHECK(test, bench_change_set_fact(&all));
    put.unit = 3;
    CHECK_EQ_I64(test, bench_put_item(&put), EVTEST_OK);
    CHECK_EQ_U64(test, bench_item_set(0).flags, POS_FLAG_OUTSIDE);
    put = bench_item(BENCH_ESPRESSO, BENCH_GIN, 200, BENCH_HOT);
    put.inv[0] = 'C';
    CHECK_EQ_I64(test, bench_put_item(&put), EVTEST_OK);
    CHECK_EQ_U64(test, bench_item_set(0).flags, POS_FLAG_OUTSIDE);
}

static void t_a_failed_change_does_not_cover(ctest_t *test) {
    pos_change_set reprice = bench_change_fact(1, 2, POS_CHANGE_UPDATE, POS_FIELD_PRICE);
    pos_put_item put = bench_item(BENCH_ESPRESSO, BENCH_GIN, 220, BENCH_HOT);
    CHECK(test, items_bench_open_menu());
    reprice.price_cents = 250;
    CHECK(test, bench_change_set_fact(&reprice));
    CHECK(test, bench_change_failed(1, 1, "Item is locked"));
    CHECK_EQ_I64(test, bench_put_item(&put), EVTEST_OK);
    CHECK_EQ_U64(test, bench_item_set(0).flags, POS_FLAG_OUTSIDE);
}

static void check_bind(ctest_t *test, const char *inv, uint32_t pos_id) {
    pos_put_item put = bench_item(pos_id, BENCH_MOJITO, 450, BENCH_SOFT);
    pos_change_applied applied;
    bench_copy(put.inv, sizeof put.inv, inv);
    CHECK_EQ_I64(test, bench_put_item(&put), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 2);
    CHECK_EQ_U64(test, bench_item_set(0).key, 5);
    CHECK_EQ_U64(test, bench_item_set(0).flags, 0);
    CHECK_EQ_U64(test, items_bench_kind(1), POS_CHANGE_APPLIED);
    memcpy(&applied, items_bench_payload(1), sizeof applied);
    CHECK_EQ_U64(test, applied.change, 1);
    CHECK_EQ_U64(test, applied.rev, 1);
    CHECK_EQ_U64(test, applied.key, 5);
    CHECK_EQ_U64(test, applied.pos_id, pos_id);
    CHECK_EQ_U64(test, applied.outcome, POS_APPLIED_STILL_WAITING);
    CHECK_EQ_U64(test, items_bench_change(5).kind, POS_CHANGE_UPDATE);
    CHECK_EQ_U64(test, items_bench_change(5).pos_id, pos_id);
}

static void t_put_binds_a_local_add_by_its_inventory_number(ctest_t *test) {
    CHECK(test, items_bench_open_menu());
    CHECK(test, bench_local_add(1, 5, "Айрян"));
    check_bind(test, "CLUB-5", 60);
    CHECK_EQ_U64(test, items_key_of_pos_id(items_bench_menu(), 60), 5);
    CHECK_EQ_U64(test, items_bench_view(5).flags & POS_FLAG_LOCAL, 0);
}

static void t_bind_compares_ascii_letters_case_insensitively(ctest_t *test) {
    CHECK(test, items_bench_open_menu());
    CHECK(test, bench_local_add(1, 5, "Айрян"));
    check_bind(test, "club-5", 61);
}

static void t_bind_revives_a_failed_add(ctest_t *test) {
    CHECK(test, items_bench_open_menu());
    CHECK(test, bench_local_add(1, 5, "Айрян"));
    CHECK(test, bench_change_failed(1, 1, "Timeout"));
    check_bind(test, "CLUB-5", 62);
    CHECK_EQ_U64(test, items_bench_change(5).state, POS_STATE_WAITING);
}

static void t_a_cut_inventory_number_never_binds(ctest_t *test) {
    pos_put_item put = bench_item(63, BENCH_MOJITO, 450, BENCH_SOFT);
    CHECK(test, items_bench_open_menu());
    CHECK(test, bench_local_add(1, 5, "Айрян"));
    bench_copy(put.inv, sizeof put.inv, "CLUB-5");
    put.flags = POS_FLAG_INV_CUT;
    CHECK_EQ_I64(test, bench_put_item(&put), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 1);
    CHECK_EQ_U64(test, bench_item_set(0).key, 6);
    CHECK_EQ_U64(test, items_bench_view(5).flags & POS_FLAG_LOCAL, POS_FLAG_LOCAL);
}

static void t_put_of_an_applied_but_never_pulled_item_sets_it_without_outside(ctest_t *test) {
    pos_put_item put = bench_item(64, BENCH_MOJITO, 999, BENCH_SOFT);
    CHECK(test, items_bench_open_menu());
    CHECK(test, bench_local_add(1, 5, "Айрян"));
    CHECK(test, bench_change_applied(1, 5, 64, POS_APPLIED_DONE));
    CHECK_EQ_I64(test, bench_put_item(&put), EVTEST_OK);
    CHECK_EQ_U64(test, items_bench_outputs(), 1);
    CHECK_EQ_U64(test, bench_item_set(0).flags, 0);
    CHECK_EQ_U64(test, items_bench_view(5).last, ITEMS_LAST_APPLIED);
}

CTEST_SUITE("items_put",
    {"put_item_with_bad_ids_counts_or_flags_is_bad_command", t_put_item_with_bad_ids_counts_or_flags_is_bad_command},
    {"put_item_with_an_invalid_inventory_number_is_bad_command",
     t_put_item_with_an_invalid_inventory_number_is_bad_command},
    {"bad_put_emits_no_gone_facts", t_bad_put_emits_no_gone_facts},
    {"new_put_sets_an_item_with_the_next_key_and_copies_corr",
     t_new_put_sets_an_item_with_the_next_key_and_copies_corr},
    {"identical_put_yields_nothing", t_identical_put_yields_nothing},
    {"changed_put_is_an_outside_edit", t_changed_put_is_an_outside_edit},
    {"outside_is_clear_for_fields_a_waiting_change_covers", t_outside_is_clear_for_fields_a_waiting_change_covers},
    {"tax_unit_status_and_inventory_are_never_covered", t_tax_unit_status_and_inventory_are_never_covered},
    {"a_failed_change_does_not_cover", t_a_failed_change_does_not_cover},
    {"put_binds_a_local_add_by_its_inventory_number", t_put_binds_a_local_add_by_its_inventory_number},
    {"bind_compares_ascii_letters_case_insensitively", t_bind_compares_ascii_letters_case_insensitively},
    {"bind_revives_a_failed_add", t_bind_revives_a_failed_add},
    {"a_cut_inventory_number_never_binds", t_a_cut_inventory_number_never_binds},
    {"put_of_an_applied_but_never_pulled_item_sets_it_without_outside",
     t_put_of_an_applied_but_never_pulled_item_sets_it_without_outside})
