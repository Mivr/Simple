#include <stddef.h>
#include <string.h>

#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/shared/outside_money/src/outside_money_glue.h"

static void outside_money_money_thunk_pos_group_set(void *state, const ev_head *head, const unsigned char *payload) {
    pos_group event;
    memcpy(&event, payload, sizeof event);
    outside_money_money_on_pos_group_set(state, head, &event);
}

static void outside_money_money_thunk_pos_group_dropped(void *state, const ev_head *head, const unsigned char *payload) {
    pos_group_id event;
    memcpy(&event, payload, sizeof event);
    outside_money_money_on_pos_group_dropped(state, head, &event);
}

static void outside_money_money_thunk_pos_change_set(void *state, const ev_head *head, const unsigned char *payload) {
    pos_change_set event;
    memcpy(&event, payload, sizeof event);
    outside_money_money_on_pos_change_set(state, head, &event);
}

static void outside_money_money_thunk_pos_change_named(void *state, const ev_head *head, const unsigned char *payload) {
    pos_change_named event;
    memcpy(&event, payload, sizeof event);
    outside_money_money_on_pos_change_named(state, head, &event);
}

static void outside_money_money_thunk_pos_change_applied(void *state, const ev_head *head, const unsigned char *payload) {
    pos_change_applied event;
    memcpy(&event, payload, sizeof event);
    outside_money_money_on_pos_change_applied(state, head, &event);
}

static void outside_money_money_thunk_pos_change_failed(void *state, const ev_head *head, const unsigned char *payload) {
    pos_failure event;
    memcpy(&event, payload, sizeof event);
    outside_money_money_on_pos_change_failed(state, head, &event);
}

static void outside_money_money_thunk_pos_category_set(void *state, const ev_head *head, const unsigned char *payload) {
    pos_category_set event;
    memcpy(&event, payload, sizeof event);
    outside_money_money_on_pos_category_set(state, head, &event);
}

static void outside_money_money_thunk_pos_category_gone(void *state, const ev_head *head, const unsigned char *payload) {
    pos_group_id event;
    memcpy(&event, payload, sizeof event);
    outside_money_money_on_pos_category_gone(state, head, &event);
}

static void outside_money_money_thunk_pos_category_change_set(void *state, const ev_head *head, const unsigned char *payload) {
    pos_category_change_set event;
    memcpy(&event, payload, sizeof event);
    outside_money_money_on_pos_category_change_set(state, head, &event);
}

static void outside_money_money_thunk_pos_category_applied(void *state, const ev_head *head, const unsigned char *payload) {
    pos_category_applied event;
    memcpy(&event, payload, sizeof event);
    outside_money_money_on_pos_category_applied(state, head, &event);
}

static void outside_money_money_thunk_pos_category_failed(void *state, const ev_head *head, const unsigned char *payload) {
    pos_failure event;
    memcpy(&event, payload, sizeof event);
    outside_money_money_on_pos_category_failed(state, head, &event);
}

static void outside_money_money_thunk_pos_category_dropped(void *state, const ev_head *head, const unsigned char *payload) {
    pos_group_id event;
    memcpy(&event, payload, sizeof event);
    outside_money_money_on_pos_category_dropped(state, head, &event);
}

static void outside_money_money_thunk_sales_receipt_set(void *state, const ev_head *head, const unsigned char *payload) {
    money_sales_receipt event;
    memcpy(&event, payload, sizeof event);
    outside_money_money_on_sales_receipt_set(state, head, &event);
}

static void outside_money_money_thunk_sales_taken_up_to(void *state, const ev_head *head, const unsigned char *payload) {
    money_sales_mark event;
    memcpy(&event, payload, sizeof event);
    outside_money_money_on_sales_taken_up_to(state, head, &event);
}

static void outside_money_money_thunk_cardpay_sale_set(void *state, const ev_head *head, const unsigned char *payload) {
    bank_cardpay_sale event;
    memcpy(&event, payload, sizeof event);
    outside_money_money_on_cardpay_sale_set(state, head, &event);
}

static void outside_money_money_thunk_cardpay_taken_up_to(void *state, const ev_head *head, const unsigned char *payload) {
    bank_cardpay_mark event;
    memcpy(&event, payload, sizeof event);
    outside_money_money_on_cardpay_taken_up_to(state, head, &event);
}

static void outside_money_money_thunk_wallet_balance_set(void *state, const ev_head *head, const unsigned char *payload) {
    bank_wallet_balance event;
    memcpy(&event, payload, sizeof event);
    outside_money_money_on_wallet_balance_set(state, head, &event);
}

static void outside_money_money_thunk_wallet_txn_set(void *state, const ev_head *head, const unsigned char *payload) {
    bank_wallet_txn event;
    memcpy(&event, payload, sizeof event);
    outside_money_money_on_wallet_txn_set(state, head, &event);
}

static void outside_money_money_thunk_pos_item_set(void *state, const ev_head *head, const unsigned char *payload) {
    pos_item_set event;
    memcpy(&event, payload, sizeof event);
    outside_money_money_on_pos_item_set(state, head, &event);
}

static void outside_money_money_thunk_pos_item_gone(void *state, const ev_head *head, const unsigned char *payload) {
    pos_key event;
    memcpy(&event, payload, sizeof event);
    outside_money_money_on_pos_item_gone(state, head, &event);
}

static void outside_money_money_thunk_pos_item_dropped(void *state, const ev_head *head, const unsigned char *payload) {
    pos_key event;
    memcpy(&event, payload, sizeof event);
    outside_money_money_on_pos_item_dropped(state, head, &event);
}

static const ev_fold outside_money_money_folds[] = {
    {.kind = OUTSIDE_FOREIGN_POS_GROUP_SET, .least = sizeof(pos_group),
     .entry = &pos_group_set_entry, .fold = outside_money_money_thunk_pos_group_set},
    {.kind = OUTSIDE_FOREIGN_POS_GROUP_DROPPED, .least = sizeof(pos_group_id),
     .entry = &pos_group_dropped_entry, .fold = outside_money_money_thunk_pos_group_dropped},
    {.kind = OUTSIDE_FOREIGN_POS_CHANGE_SET, .least = sizeof(pos_change_set),
     .entry = &pos_change_set_entry, .fold = outside_money_money_thunk_pos_change_set},
    {.kind = OUTSIDE_FOREIGN_POS_CHANGE_NAMED, .least = sizeof(pos_change_named),
     .entry = &pos_change_named_entry, .fold = outside_money_money_thunk_pos_change_named},
    {.kind = OUTSIDE_FOREIGN_POS_CHANGE_APPLIED, .least = sizeof(pos_change_applied),
     .entry = &pos_change_applied_entry, .fold = outside_money_money_thunk_pos_change_applied},
    {.kind = OUTSIDE_FOREIGN_POS_CHANGE_FAILED, .least = sizeof(pos_failure),
     .entry = &pos_change_failed_entry, .fold = outside_money_money_thunk_pos_change_failed},
    {.kind = OUTSIDE_FOREIGN_POS_CATEGORY_SET, .least = sizeof(pos_category_set),
     .entry = &pos_category_set_entry, .fold = outside_money_money_thunk_pos_category_set},
    {.kind = OUTSIDE_FOREIGN_POS_CATEGORY_GONE, .least = sizeof(pos_group_id),
     .entry = &pos_category_gone_entry, .fold = outside_money_money_thunk_pos_category_gone},
    {.kind = OUTSIDE_FOREIGN_POS_CATEGORY_CHANGE_SET, .least = sizeof(pos_category_change_set),
     .entry = &pos_category_change_set_entry, .fold = outside_money_money_thunk_pos_category_change_set},
    {.kind = OUTSIDE_FOREIGN_POS_CATEGORY_APPLIED, .least = sizeof(pos_category_applied),
     .entry = &pos_category_applied_entry, .fold = outside_money_money_thunk_pos_category_applied},
    {.kind = OUTSIDE_FOREIGN_POS_CATEGORY_FAILED, .least = sizeof(pos_failure),
     .entry = &pos_category_failed_entry, .fold = outside_money_money_thunk_pos_category_failed},
    {.kind = OUTSIDE_FOREIGN_POS_CATEGORY_DROPPED, .least = sizeof(pos_group_id),
     .entry = &pos_category_dropped_entry, .fold = outside_money_money_thunk_pos_category_dropped},
    {.kind = OUTSIDE_FOREIGN_MONEY_SALES_RECEIPT_SET, .least = sizeof(money_sales_receipt),
     .entry = &money_sales_receipt_set_entry, .fold = outside_money_money_thunk_sales_receipt_set},
    {.kind = OUTSIDE_FOREIGN_MONEY_SALES_TAKEN_UP_TO, .least = sizeof(money_sales_mark),
     .entry = &money_sales_taken_up_to_entry, .fold = outside_money_money_thunk_sales_taken_up_to},
    {.kind = OUTSIDE_FOREIGN_BANK_CARDPAY_SALE_SET, .least = sizeof(bank_cardpay_sale),
     .entry = &bank_cardpay_sale_set_entry, .fold = outside_money_money_thunk_cardpay_sale_set},
    {.kind = OUTSIDE_FOREIGN_BANK_CARDPAY_TAKEN_UP_TO, .least = sizeof(bank_cardpay_mark),
     .entry = &bank_cardpay_taken_up_to_entry, .fold = outside_money_money_thunk_cardpay_taken_up_to},
    {.kind = OUTSIDE_FOREIGN_BANK_WALLET_BALANCE_SET, .least = sizeof(bank_wallet_balance),
     .entry = &bank_wallet_balance_set_entry, .fold = outside_money_money_thunk_wallet_balance_set},
    {.kind = OUTSIDE_FOREIGN_BANK_WALLET_TXN_SET, .least = sizeof(bank_wallet_txn),
     .entry = &bank_wallet_txn_set_entry, .fold = outside_money_money_thunk_wallet_txn_set},
    {.kind = OUTSIDE_FOREIGN_POS_ITEM_SET, .least = sizeof(pos_item_set),
     .entry = &pos_item_set_entry, .fold = outside_money_money_thunk_pos_item_set},
    {.kind = OUTSIDE_FOREIGN_POS_ITEM_GONE, .least = sizeof(pos_key),
     .entry = &pos_item_gone_entry, .fold = outside_money_money_thunk_pos_item_gone},
    {.kind = OUTSIDE_FOREIGN_POS_ITEM_DROPPED, .least = sizeof(pos_key),
     .entry = &pos_item_dropped_entry, .fold = outside_money_money_thunk_pos_item_dropped},
};

static const ev_selector outside_money_selectors[] = {
    {.name = "outside.money", .offset = offsetof(outside_money_state, money), .bytes = sizeof(outside_money_money),
     .folds = outside_money_money_folds,
     .fold_count = sizeof outside_money_money_folds / sizeof outside_money_money_folds[0]},
};

const ev_module outside_money_module = {
    .name = "outside.money",
    .selectors = outside_money_selectors,
    .selector_count = sizeof outside_money_selectors / sizeof outside_money_selectors[0],
    .state_bytes = sizeof(outside_money_state),
};
