#include <stddef.h>
#include <string.h>

#include "systems/money/shared/money_sales_shared/src/money_sales_shared_glue.h"

static void money_sales_shared_sales_thunk_receipt_set(void *state, const ev_head *head, const unsigned char *payload) {
    money_sales_receipt event;
    memcpy(&event, payload, sizeof event);
    money_sales_shared_sales_on_receipt_set(state, head, &event);
}

static void money_sales_shared_sales_thunk_night_totals_set(void *state, const ev_head *head, const unsigned char *payload) {
    money_sales_night_totals event;
    memcpy(&event, payload, sizeof event);
    money_sales_shared_sales_on_night_totals_set(state, head, &event);
}

static void money_sales_shared_sales_thunk_night_totals_dropped(void *state, const ev_head *head,
                                                                const unsigned char *payload) {
    money_sales_night_totals event;
    memcpy(&event, payload, sizeof event);
    money_sales_shared_sales_on_night_totals_dropped(state, head, &event);
}

static void money_sales_shared_sales_thunk_taken_up_to(void *state, const ev_head *head, const unsigned char *payload) {
    money_sales_mark event;
    memcpy(&event, payload, sizeof event);
    money_sales_shared_sales_on_taken_up_to(state, head, &event);
}

static void money_sales_shared_sales_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    money_sales_rejected event;
    memcpy(&event, payload, sizeof event);
    money_sales_shared_sales_on_rejected(state, head, &event);
}

static const ev_fold money_sales_shared_sales_folds[] = {
    {.kind = MONEY_SALES_RECEIPT_SET, .least = sizeof(money_sales_receipt), .entry = &money_sales_receipt_set_entry,
     .fold = money_sales_shared_sales_thunk_receipt_set},
    {.kind = MONEY_SALES_NIGHT_TOTALS_SET, .least = sizeof(money_sales_night_totals),
     .entry = &money_sales_night_totals_set_entry, .fold = money_sales_shared_sales_thunk_night_totals_set},
    {.kind = MONEY_SALES_NIGHT_TOTALS_DROPPED, .least = sizeof(money_sales_night_totals),
     .entry = &money_sales_night_totals_dropped_entry, .fold = money_sales_shared_sales_thunk_night_totals_dropped},
    {.kind = MONEY_SALES_TAKEN_UP_TO, .least = sizeof(money_sales_mark), .entry = &money_sales_taken_up_to_entry,
     .fold = money_sales_shared_sales_thunk_taken_up_to},
    {.kind = MONEY_SALES_REJECTED, .least = sizeof(money_sales_rejected), .entry = &money_sales_rejected_entry,
     .fold = money_sales_shared_sales_thunk_rejected},
};

static const ev_selector money_sales_shared_selectors[] = {
    {.name = "money.sales_shared", .offset = offsetof(money_sales_shared_state, sales),
     .bytes = sizeof(money_sales_shared_sales), .folds = money_sales_shared_sales_folds,
     .fold_count = sizeof money_sales_shared_sales_folds / sizeof money_sales_shared_sales_folds[0]},
};

const ev_module money_sales_shared_module = {
    .name = "money.sales_shared",
    .selectors = money_sales_shared_selectors,
    .selector_count = sizeof money_sales_shared_selectors / sizeof money_sales_shared_selectors[0],
    .state_bytes = sizeof(money_sales_shared_state),
};
