#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/sales/sales.h"

sales_receipt_t sfx_receipt(uint32_t id, int32_t night, uint8_t status, uint8_t kind, uint8_t reg);
sales_receipt_t sfx_sale(uint32_t id, int32_t night);
void sfx_amounts(sales_receipt_t *receipt, int32_t cash, int32_t card, int32_t other, int32_t tip);
unsigned sfx_put_receipt(sales_slice_t *slice, const sales_receipt_t *receipt, ev_t *out);
bool sfx_refused_with(unsigned emitted, const ev_t *out, uint8_t reason);
bool sfx_income_balances(const sales_night_t *night);

enum { NIGHT = 20792, NEXT_NIGHT = 20793, PAID = 4600, TIP = 150, INCOME = 4450 };

static sales_slice_t g_s;
static ev_t g_out[4];

static void reset(void) {
    memset(&g_s, 0, sizeof g_s);
}

static unsigned put(const sales_receipt_t *receipt) {
    return sfx_put_receipt(&g_s, receipt, g_out);
}

static sales_receipt_t in_state(uint8_t status) {
    return sfx_receipt(11, NIGHT, status, SALES_KIND_SALE, SALES_REG_BAR);
}

static const sales_night_t *tonight(void) {
    return sales_night(&g_s, NIGHT);
}

static bool night_is_empty(int32_t night) {
    static sales_night_t empty;
    const sales_night_t *record = sales_night(&g_s, night);
    memset(&empty, 0, sizeof empty);
    empty.night = night;
    empty.source = SALES_SOURCE_RECEIPTS;
    return record != NULL && memcmp(record, &empty, sizeof empty) == 0;
}

static bool counts_only_open(void) {
    const sales_night_t *night = tonight();
    return night->open == 1 && night->open_cents == PAID && night->receipts == 0 && night->voided == 0 &&
           night->bar_cents == 0 && night->cash_cents == 0 && night->tip_cents == 0;
}

static bool counts_only_complete(void) {
    const sales_night_t *night = tonight();
    return night->receipts == 1 && night->bar_cents == INCOME && night->cash_cents == 1200 &&
           night->card_cents == 3400 && night->tip_cents == TIP && night->open == 0 && night->open_cents == 0 &&
           night->voided == 0;
}

static bool counts_only_voided(void) {
    const sales_night_t *night = tonight();
    return night->voided == 1 && night->open == 0 && night->open_cents == 0 && night->receipts == 0 &&
           night->bar_cents == 0 && night->cash_cents == 0 && night->card_cents == 0 && night->tip_cents == 0;
}

static bool moved_into(uint8_t from, uint8_t to) {
    sales_receipt_t first = in_state(from), second = in_state(to);
    reset();
    return put(&first) == 1 && put(&second) == 1;
}

static void t_unknown_receipt_adds_open_complete_or_voided(ctest_t *t) {
    sales_receipt_t open = in_state(SALES_STATUS_OPEN), sale = in_state(SALES_STATUS_COMPLETE);
    sales_receipt_t voided = in_state(SALES_STATUS_VOID);
    reset();
    CHECK_EQ_U64(t, put(&open), 1);
    CHECK(t, counts_only_open());
    reset();
    CHECK_EQ_U64(t, put(&sale), 1);
    CHECK(t, counts_only_complete());
    reset();
    CHECK_EQ_U64(t, put(&voided), 1);
    CHECK(t, counts_only_voided());
}

static void t_unknown_receipt_of_a_frozen_night_is_too_old_in_every_status(ctest_t *t) {
    uint8_t status;
    for (status = SALES_STATUS_OPEN; status <= SALES_STATUS_VOID; status++) {
        sales_receipt_t receipt = in_state(status);
        reset();
        g_s.frozen_up_to_night = NIGHT;
        CHECK(t, sfx_refused_with(put(&receipt), g_out, SALES_REJECT_TOO_OLD));
        CHECK_EQ_U64(t, g_s.n_kept, 0);
    }
}

static void t_open_stays_open_unless_changed(ctest_t *t) {
    sales_receipt_t open = in_state(SALES_STATUS_OPEN);
    reset();
    CHECK_EQ_U64(t, put(&open), 1);
    CHECK_EQ_U64(t, put(&open), 0);
    sfx_amounts(&open, 100, 0, 0, 0);
    CHECK_EQ_U64(t, put(&open), 1);
    CHECK_EQ_U64(t, tonight()->open, 1);
    CHECK_EQ_I64(t, tonight()->open_cents, 100);
}

static void t_open_becomes_complete_or_void(ctest_t *t) {
    CHECK(t, moved_into(SALES_STATUS_OPEN, SALES_STATUS_COMPLETE));
    CHECK(t, counts_only_complete());
    CHECK(t, moved_into(SALES_STATUS_OPEN, SALES_STATUS_VOID));
    CHECK(t, counts_only_voided());
}

static void t_complete_becomes_open_or_void(ctest_t *t) {
    CHECK(t, moved_into(SALES_STATUS_COMPLETE, SALES_STATUS_OPEN));
    CHECK(t, counts_only_open());
    CHECK(t, moved_into(SALES_STATUS_COMPLETE, SALES_STATUS_VOID));
    CHECK(t, counts_only_voided());
}

static void t_complete_with_changed_amounts_is_replaced(ctest_t *t) {
    sales_receipt_t sale = in_state(SALES_STATUS_COMPLETE);
    reset();
    CHECK_EQ_U64(t, put(&sale), 1);
    sfx_amounts(&sale, 0, 2000, 500, 300);
    CHECK_EQ_U64(t, put(&sale), 1);
    CHECK_EQ_U64(t, tonight()->receipts, 1);
    CHECK_EQ_I64(t, tonight()->bar_cents, 2200);
    CHECK_EQ_I64(t, tonight()->cash_cents, 0);
    CHECK_EQ_I64(t, tonight()->card_cents, 2000);
    CHECK_EQ_I64(t, tonight()->other_pay_cents, 500);
    CHECK_EQ_I64(t, tonight()->tip_cents, 300);
}

static void t_void_comes_back_as_open_or_complete(ctest_t *t) {
    CHECK(t, moved_into(SALES_STATUS_VOID, SALES_STATUS_OPEN));
    CHECK(t, counts_only_open());
    CHECK(t, moved_into(SALES_STATUS_VOID, SALES_STATUS_COMPLETE));
    CHECK(t, counts_only_complete());
}

static void t_void_again_is_nothing_unless_moved(ctest_t *t) {
    sales_receipt_t voided = in_state(SALES_STATUS_VOID);
    reset();
    CHECK_EQ_U64(t, put(&voided), 1);
    CHECK_EQ_U64(t, put(&voided), 0);
    voided.reg = SALES_REG_DOOR;
    CHECK_EQ_U64(t, put(&voided), 1);
    CHECK_EQ_U64(t, tonight()->voided, 1);
    voided.night = NEXT_NIGHT;
    CHECK_EQ_U64(t, put(&voided), 1);
    CHECK(t, night_is_empty(NIGHT));
    CHECK_EQ_U64(t, sales_night(&g_s, NEXT_NIGHT)->voided, 1);
}

static void t_a_night_move_corrects_both_nights(ctest_t *t) {
    sales_receipt_t sale = in_state(SALES_STATUS_COMPLETE);
    reset();
    CHECK_EQ_U64(t, put(&sale), 1);
    sale = sfx_sale(11, NEXT_NIGHT);
    CHECK_EQ_U64(t, put(&sale), 1);
    CHECK(t, night_is_empty(NIGHT));
    CHECK_EQ_U64(t, sales_night(&g_s, NEXT_NIGHT)->receipts, 1);
    CHECK_EQ_I64(t, sales_night(&g_s, NEXT_NIGHT)->bar_cents, INCOME);
    CHECK_EQ_U64(t, g_s.n_kept, 1);
}

static void t_a_register_change_moves_income_between_columns(ctest_t *t) {
    sales_receipt_t sale = in_state(SALES_STATUS_COMPLETE);
    reset();
    CHECK_EQ_U64(t, put(&sale), 1);
    sale.reg = SALES_REG_DOOR;
    CHECK_EQ_U64(t, put(&sale), 1);
    CHECK_EQ_I64(t, tonight()->bar_cents, 0);
    CHECK_EQ_I64(t, tonight()->door_cents, INCOME);
    sale.reg = SALES_REG_OTHER;
    CHECK_EQ_U64(t, put(&sale), 1);
    CHECK_EQ_I64(t, tonight()->door_cents, 0);
    CHECK_EQ_I64(t, tonight()->other_reg_cents, INCOME);
    CHECK_EQ_U64(t, tonight()->receipts, 1);
}

static void t_a_refund_counts_apart_and_subtracts(ctest_t *t) {
    sales_receipt_t sale = in_state(SALES_STATUS_COMPLETE);
    sales_receipt_t refund = sfx_receipt(12, NIGHT, SALES_STATUS_COMPLETE, SALES_KIND_REFUND, SALES_REG_BAR);
    reset();
    sfx_amounts(&refund, 200, 300, 0, 0);
    CHECK_EQ_U64(t, put(&sale), 1);
    CHECK_EQ_U64(t, put(&refund), 1);
    CHECK_EQ_U64(t, tonight()->receipts, 1);
    CHECK_EQ_U64(t, tonight()->refunds, 1);
    CHECK_EQ_I64(t, tonight()->bar_cents, INCOME - 500);
    CHECK_EQ_I64(t, tonight()->cash_cents, 1000);
    CHECK_EQ_I64(t, tonight()->card_cents, 3100);
    refund.receipt = 13;
    refund.status = SALES_STATUS_OPEN;
    refund.complete_utc = 0;
    CHECK_EQ_U64(t, put(&refund), 1);
    CHECK_EQ_I64(t, tonight()->open_cents, -500);
}

static void t_a_kind_change_turns_a_sale_into_a_refund(ctest_t *t) {
    sales_receipt_t sale = in_state(SALES_STATUS_COMPLETE);
    reset();
    CHECK_EQ_U64(t, put(&sale), 1);
    sale.kind = SALES_KIND_REFUND;
    CHECK_EQ_U64(t, put(&sale), 1);
    CHECK_EQ_U64(t, tonight()->receipts, 0);
    CHECK_EQ_U64(t, tonight()->refunds, 1);
    CHECK_EQ_I64(t, tonight()->bar_cents, -INCOME);
    CHECK_EQ_I64(t, tonight()->tip_cents, -TIP);
}

static void put_mixed_sequence(void) {
    sales_receipt_t door = sfx_receipt(21, NIGHT, SALES_STATUS_COMPLETE, SALES_KIND_SALE, SALES_REG_DOOR);
    sales_receipt_t other = sfx_receipt(22, NIGHT, SALES_STATUS_COMPLETE, SALES_KIND_SALE, SALES_REG_OTHER);
    sales_receipt_t refund = sfx_receipt(23, NIGHT, SALES_STATUS_COMPLETE, SALES_KIND_REFUND, SALES_REG_BAR);
    sales_receipt_t bar = sfx_sale(24, NIGHT);
    sfx_amounts(&door, 1500, 0, 0, 0);
    sfx_amounts(&other, 0, 800, 220, 40);
    sfx_amounts(&refund, 0, 650, 0, 50);
    sfx_amounts(&bar, 3000, 4100, 0, 700);
    (void)put(&door);
    (void)put(&other);
    (void)put(&refund);
    (void)put(&bar);
    sfx_amounts(&bar, 3000, 4500, 0, 900);
    (void)put(&bar);
    door.reg = SALES_REG_BAR;
    (void)put(&door);
}

static void t_tips_are_in_payments_and_not_in_income(ctest_t *t) {
    reset();
    put_mixed_sequence();
    CHECK(t, sfx_income_balances(tonight()));
    CHECK_EQ_I64(t, tonight()->tip_cents, 40 - 50 + 900);
    CHECK_EQ_I64(t, tonight()->bar_cents, 1500 - 600 + 6600);
    CHECK_EQ_I64(t, tonight()->door_cents, 0);
    CHECK_EQ_I64(t, tonight()->other_reg_cents, 980);
    CHECK_EQ_I64(t, tonight()->cash_cents, 4500);
    CHECK_EQ_I64(t, tonight()->card_cents, 800 - 650 + 4500);
    CHECK_EQ_I64(t, tonight()->other_pay_cents, 220);
}

CTEST_SUITE("sales_machine",
    {"unknown_receipt_adds_open_complete_or_voided", t_unknown_receipt_adds_open_complete_or_voided},
    {"unknown_receipt_of_a_frozen_night_is_too_old_in_every_status",
     t_unknown_receipt_of_a_frozen_night_is_too_old_in_every_status},
    {"open_stays_open_unless_changed", t_open_stays_open_unless_changed},
    {"open_becomes_complete_or_void", t_open_becomes_complete_or_void},
    {"complete_becomes_open_or_void", t_complete_becomes_open_or_void},
    {"complete_with_changed_amounts_is_replaced", t_complete_with_changed_amounts_is_replaced},
    {"void_comes_back_as_open_or_complete", t_void_comes_back_as_open_or_complete},
    {"void_again_is_nothing_unless_moved", t_void_again_is_nothing_unless_moved},
    {"a_night_move_corrects_both_nights", t_a_night_move_corrects_both_nights},
    {"a_register_change_moves_income_between_columns", t_a_register_change_moves_income_between_columns},
    {"a_refund_counts_apart_and_subtracts", t_a_refund_counts_apart_and_subtracts},
    {"a_kind_change_turns_a_sale_into_a_refund", t_a_kind_change_turns_a_sale_into_a_refund},
    {"tips_are_in_payments_and_not_in_income", t_tips_are_in_payments_and_not_in_income})
