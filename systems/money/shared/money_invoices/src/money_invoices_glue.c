#include <stddef.h>
#include <string.h>

#include "systems/money/shared/money_invoices/src/money_invoices_glue.h"

static void money_invoices_slice_thunk_file_added(void *state, const ev_head *head, const unsigned char *payload) {
    invoices_file_added event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    money_invoices_slice_on_file_added(state, head, &event, tail);
}

static void money_invoices_slice_thunk_reading_set(void *state, const ev_head *head, const unsigned char *payload) {
    invoices_reading_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    money_invoices_slice_on_reading_set(state, head, &event, tail);
}

static void money_invoices_slice_thunk_corrected(void *state, const ev_head *head, const unsigned char *payload) {
    invoices_corrected event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    money_invoices_slice_on_corrected(state, head, &event, tail);
}

static void money_invoices_slice_thunk_text_set(void *state, const ev_head *head, const unsigned char *payload) {
    invoices_text_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    money_invoices_slice_on_text_set(state, head, &event, tail);
}

static void money_invoices_slice_thunk_marked(void *state, const ev_head *head, const unsigned char *payload) {
    invoices_marked event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    money_invoices_slice_on_marked(state, head, &event, tail);
}

static void money_invoices_slice_thunk_payment_set(void *state, const ev_head *head, const unsigned char *payload) {
    invoices_payment_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    money_invoices_slice_on_payment_set(state, head, &event, tail);
}

static void money_invoices_slice_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    invoices_rejected event;
    memcpy(&event, payload, sizeof event);
    money_invoices_slice_on_rejected(state, head, &event);
}

static const ev_fold money_invoices_slice_folds[] = {
    {.kind = INVOICES_FILE_ADDED, .least = sizeof(invoices_file_added), .entry = &invoices_file_added_entry,
     .fold = money_invoices_slice_thunk_file_added},
    {.kind = INVOICES_READING_SET, .least = sizeof(invoices_reading_set), .entry = &invoices_reading_set_entry,
     .fold = money_invoices_slice_thunk_reading_set},
    {.kind = INVOICES_CORRECTED, .least = sizeof(invoices_corrected), .entry = &invoices_corrected_entry,
     .fold = money_invoices_slice_thunk_corrected},
    {.kind = INVOICES_TEXT_SET, .least = sizeof(invoices_text_set), .entry = &invoices_text_set_entry,
     .fold = money_invoices_slice_thunk_text_set},
    {.kind = INVOICES_MARKED, .least = sizeof(invoices_marked), .entry = &invoices_marked_entry,
     .fold = money_invoices_slice_thunk_marked},
    {.kind = INVOICES_PAYMENT_SET, .least = sizeof(invoices_payment_set), .entry = &invoices_payment_set_entry,
     .fold = money_invoices_slice_thunk_payment_set},
    {.kind = INVOICES_REJECTED, .least = sizeof(invoices_rejected), .entry = &invoices_rejected_entry,
     .fold = money_invoices_slice_thunk_rejected},
};

static const ev_selector money_invoices_selectors[] = {
    {.name = "money.invoices", .offset = offsetof(money_invoices_state, invoices), .bytes = sizeof(money_invoices_slice),
     .folds = money_invoices_slice_folds,
     .fold_count = sizeof money_invoices_slice_folds / sizeof money_invoices_slice_folds[0]},
};

const ev_module money_invoices_module = {
    .name = "money.invoices",
    .selectors = money_invoices_selectors,
    .selector_count = sizeof money_invoices_selectors / sizeof money_invoices_selectors[0],
    .state_bytes = sizeof(money_invoices_state),
};
