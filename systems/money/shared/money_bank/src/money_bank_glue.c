#include <stddef.h>
#include <string.h>

#include "systems/money/shared/money_bank/src/money_bank_glue.h"

static void money_bank_bank_thunk_sale_set(void *state, const ev_head *head, const unsigned char *payload) {
    bank_cardpay_sale event;
    memcpy(&event, payload, sizeof event);
    money_bank_bank_on_sale_set(state, head, &event);
}

static void money_bank_bank_thunk_taken_up_to(void *state, const ev_head *head, const unsigned char *payload) {
    bank_cardpay_mark event;
    memcpy(&event, payload, sizeof event);
    money_bank_bank_on_taken_up_to(state, head, &event);
}

static void money_bank_bank_thunk_cardpay_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    bank_cardpay_rejected event;
    memcpy(&event, payload, sizeof event);
    money_bank_bank_on_cardpay_rejected(state, head, &event);
}

static void money_bank_bank_thunk_added(void *state, const ev_head *head, const unsigned char *payload) {
    bank_payreq_added event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    money_bank_bank_on_added(state, head, &event, tail);
}

static void money_bank_bank_thunk_payment_marked(void *state, const ev_head *head, const unsigned char *payload) {
    bank_payreq_payment_marked event;
    memcpy(&event, payload, sizeof event);
    money_bank_bank_on_payment_marked(state, head, &event);
}

static void money_bank_bank_thunk_cancel_recorded(void *state, const ev_head *head, const unsigned char *payload) {
    bank_payreq_cancel_recorded event;
    memcpy(&event, payload, sizeof event);
    money_bank_bank_on_cancel_recorded(state, head, &event);
}

static void money_bank_bank_thunk_payreq_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    bank_payreq_rejected event;
    memcpy(&event, payload, sizeof event);
    money_bank_bank_on_payreq_rejected(state, head, &event);
}

static const ev_fold money_bank_bank_folds[] = {
    {.kind = BANK_CARDPAY_SALE_SET, .least = sizeof(bank_cardpay_sale), .entry = &bank_cardpay_sale_set_entry,
     .fold = money_bank_bank_thunk_sale_set},
    {.kind = BANK_CARDPAY_TAKEN_UP_TO, .least = sizeof(bank_cardpay_mark), .entry = &bank_cardpay_taken_up_to_entry,
     .fold = money_bank_bank_thunk_taken_up_to},
    {.kind = BANK_CARDPAY_REJECTED, .least = sizeof(bank_cardpay_rejected), .entry = &bank_cardpay_rejected_entry,
     .fold = money_bank_bank_thunk_cardpay_rejected},
    {.kind = BANK_PAYREQ_ADDED, .least = sizeof(bank_payreq_added), .entry = &bank_payreq_added_entry,
     .fold = money_bank_bank_thunk_added},
    {.kind = BANK_PAYREQ_PAYMENT_MARKED, .least = sizeof(bank_payreq_payment_marked),
     .entry = &bank_payreq_payment_marked_entry, .fold = money_bank_bank_thunk_payment_marked},
    {.kind = BANK_PAYREQ_CANCEL_RECORDED, .least = sizeof(bank_payreq_cancel_recorded),
     .entry = &bank_payreq_cancel_recorded_entry, .fold = money_bank_bank_thunk_cancel_recorded},
    {.kind = BANK_PAYREQ_REJECTED, .least = sizeof(bank_payreq_rejected), .entry = &bank_payreq_rejected_entry,
     .fold = money_bank_bank_thunk_payreq_rejected},
};

static const ev_selector money_bank_selectors[] = {
    {.name = "money.bank", .offset = offsetof(money_bank_state, bank), .bytes = sizeof(money_bank_bank),
     .folds = money_bank_bank_folds,
     .fold_count = sizeof money_bank_bank_folds / sizeof money_bank_bank_folds[0]},
};

const ev_module money_bank_module = {
    .name = "money.bank",
    .selectors = money_bank_selectors,
    .selector_count = sizeof money_bank_selectors / sizeof money_bank_selectors[0],
    .state_bytes = sizeof(money_bank_state),
};
