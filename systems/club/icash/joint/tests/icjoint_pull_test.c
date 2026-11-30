#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/joint/tests/icjoint.h"

enum {
    COLD_EXCHANGES = 125,
    COLD_END = IJ_NOW + 300,
    REPEAT_AT = IJ_NOW + 300,
    REPEAT_END = IJ_NOW + 400,
    PRICED_ITEM = 1005,
    RENAMED_ITEM = 1010,
    DELETED_ITEM = 1020,
    REMOVED_ITEM = 1030,
    VOIDED_RECEIPT = 5100,
    NEW_PRICE = 1234
};

static bool cold_start(void) {
    if (!ij_open(IJ_CONFIG_FULL)) return false;
    ij_seed();
    return ij_ticks(IJ_NOW, COLD_END) == COLD_EXCHANGES;
}

static void t_a_cold_start_fills_the_catalog_and_the_receipts(ctest_t *t) {
    club_sync_status_t status;
    CHECK(t, ij_open(IJ_CONFIG_FULL));
    ij_seed();
    CHECK_EQ_U64(t, ij_ticks(IJ_NOW, COLD_END), COLD_EXCHANGES);
    CHECK_EQ_U64(t, ij_pos.exchanges, COLD_EXCHANGES);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_LOGIN], 1);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_ITEMS], 1);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_COMPLETED], 2);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_RECEIPT], IJ_COMPLETE_RECEIPTS);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_DELETED], 1);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_OPEN], 1);
    CHECK_EQ_U64(t, ij_pos.refusals, 0);
    CHECK_EQ_U64(t, ij_item_mismatches(), 0);
    CHECK_EQ_U64(t, ij_items_not_on_pos(), 0);
    CHECK_EQ_U64(t, ij_receipt_mismatches(), 0);
    CHECK(t, icash_adapter.status(ij_sync(), &status));
    CHECK(t, status.last_ok_utc > IJ_NOW);
    CHECK_EQ_U64(t, status.in_flight, 0);
    CHECK_EQ_U64(t, icash_queue_len(ij_sync()), 0);
    CHECK(t, ij_quiet());
}

static void t_a_repeated_pull_changes_nothing_and_appends_no_fact(ctest_t *t) {
    size_t facts;
    CHECK(t, cold_start());
    facts = ij_facts();
    ij_sync_now();
    CHECK_EQ_U64(t, ij_ticks(REPEAT_AT, REPEAT_END), 6);
    CHECK_EQ_U64(t, ij_facts(), facts + 1);
    CHECK_EQ_U64(t, ij_facts_of(SALES_TAKEN_UP_TO), 1);
    CHECK(t, sales_taken_up_to(ij_sales()) > 0);
    facts = ij_facts();
    ij_sync_now();
    CHECK_EQ_U64(t, ij_ticks(REPEAT_END, REPEAT_END + 100), 5);
    CHECK_EQ_U64(t, ij_facts(), facts);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_RECEIPT], IJ_COMPLETE_RECEIPTS);
    CHECK_EQ_U64(t, ij_pos.exchanges, COLD_EXCHANGES + 6 + 5);
    CHECK_EQ_U64(t, ij_item_mismatches(), 0);
    CHECK_EQ_U64(t, ij_receipt_mismatches(), 0);
    CHECK(t, ij_quiet());
}

static void edit_outside(void) {
    ij_item_of(PRICED_ITEM)->price_cents = NEW_PRICE;
    memcpy(ij_item_of(RENAMED_ITEM)->name, "Сменено име", sizeof "Сменено име");
    ij_item_of(DELETED_ITEM)->deleted = 1;
    ij_item_of(REMOVED_ITEM)->removed = true;
    ij_receipt_of(VOIDED_RECEIPT)->status = IJ_OP_DELETED;
}

static void t_outside_edits_and_deletions_are_picked_up(ctest_t *t) {
    pos_view_t view;
    CHECK(t, cold_start());
    edit_outside();
    ij_sync_now();
    CHECK_EQ_U64(t, ij_ticks(REPEAT_AT, REPEAT_END), 6);
    CHECK_EQ_U64(t, ij_item_mismatches(), 0);
    CHECK_EQ_U64(t, ij_receipt_mismatches(), 0);
    CHECK(t, pos_view(ij_catalog(), ij_key_of(PRICED_ITEM), &view));
    CHECK_EQ_I64(t, view.price_cents, NEW_PRICE);
    CHECK_EQ_U64(t, view.last, POS_LAST_OUTSIDE);
    CHECK(t, pos_view(ij_catalog(), ij_key_of(REMOVED_ITEM), &view));
    CHECK_EQ_U64(t, view.sale, POS_SALE_GONE);
    CHECK_EQ_U64(t, sales_receipt(ij_sales(), VOIDED_RECEIPT)->status, SALES_STATUS_VOID);
    CHECK(t, ij_quiet());
}

static void t_a_receipt_first_open_then_complete_is_fetched_once_complete(ctest_t *t) {
    ij_receipt_t *receipt;
    CHECK(t, cold_start());
    CHECK_EQ_U64(t, sales_receipt(ij_sales(), IJ_OPEN_RECEIPT)->status, SALES_STATUS_OPEN);
    receipt = ij_receipt_of(IJ_OPEN_RECEIPT);
    receipt->status = IJ_OP_NORMAL;
    receipt->complete_utc = IJ_NOW + 200;
    ij_sync_now();
    CHECK_EQ_U64(t, ij_ticks(REPEAT_AT, REPEAT_END), 7);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_RECEIPT], IJ_COMPLETE_RECEIPTS + 1);
    CHECK_EQ_U64(t, sales_receipt(ij_sales(), IJ_OPEN_RECEIPT)->status, SALES_STATUS_COMPLETE);
    CHECK_EQ_U64(t, ij_receipt_mismatches(), 0);
    CHECK(t, ij_quiet());
}

CTEST_SUITE("icjoint_pull",
            {"a_cold_start_fills_the_catalog_and_the_receipts", t_a_cold_start_fills_the_catalog_and_the_receipts},
            {"a_repeated_pull_changes_nothing_and_appends_no_fact",
             t_a_repeated_pull_changes_nothing_and_appends_no_fact},
            {"outside_edits_and_deletions_are_picked_up", t_outside_edits_and_deletions_are_picked_up},
            {"a_receipt_first_open_then_complete_is_fetched_once_complete",
             t_a_receipt_first_open_then_complete_is_fetched_once_complete})
