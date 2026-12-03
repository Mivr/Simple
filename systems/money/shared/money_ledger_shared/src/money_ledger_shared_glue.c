#include <stddef.h>
#include <string.h>

#include "systems/money/shared/money_ledger_shared/src/money_ledger_shared_glue.h"

static void money_ledger_shared_ledger_thunk_entry_added(void *state, const ev_head *head, const unsigned char *payload) {
    money_ledger_entry_added event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    money_ledger_shared_ledger_on_entry_added(state, head, &event, tail);
}

static void money_ledger_shared_ledger_thunk_entry_voided(void *state, const ev_head *head, const unsigned char *payload) {
    money_ledger_entry_voided event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    money_ledger_shared_ledger_on_entry_voided(state, head, &event, tail);
}

static void money_ledger_shared_ledger_thunk_count_recorded(void *state, const ev_head *head, const unsigned char *payload) {
    money_ledger_count_recorded event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    money_ledger_shared_ledger_on_count_recorded(state, head, &event, tail);
}

static void money_ledger_shared_ledger_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    money_ledger_rejected event;
    memcpy(&event, payload, sizeof event);
    money_ledger_shared_ledger_on_rejected(state, head, &event);
}

static const ev_fold money_ledger_shared_ledger_folds[] = {
    {.kind = MONEY_LEDGER_ENTRY_ADDED, .least = sizeof(money_ledger_entry_added), .entry = &money_ledger_entry_added_entry,
     .fold = money_ledger_shared_ledger_thunk_entry_added},
    {.kind = MONEY_LEDGER_ENTRY_VOIDED, .least = sizeof(money_ledger_entry_voided), .entry = &money_ledger_entry_voided_entry,
     .fold = money_ledger_shared_ledger_thunk_entry_voided},
    {.kind = MONEY_LEDGER_COUNT_RECORDED, .least = sizeof(money_ledger_count_recorded),
     .entry = &money_ledger_count_recorded_entry, .fold = money_ledger_shared_ledger_thunk_count_recorded},
    {.kind = MONEY_LEDGER_REJECTED, .least = sizeof(money_ledger_rejected), .entry = &money_ledger_rejected_entry,
     .fold = money_ledger_shared_ledger_thunk_rejected},
};

static const ev_selector money_ledger_shared_selectors[] = {
    {.name = "money.ledger_shared", .offset = offsetof(money_ledger_shared_state, ledger),
     .bytes = sizeof(money_ledger_shared_ledger), .folds = money_ledger_shared_ledger_folds,
     .fold_count = sizeof money_ledger_shared_ledger_folds / sizeof money_ledger_shared_ledger_folds[0]},
};

const ev_module money_ledger_shared_module = {
    .name = "money.ledger_shared",
    .selectors = money_ledger_shared_selectors,
    .selector_count = sizeof money_ledger_shared_selectors / sizeof money_ledger_shared_selectors[0],
    .state_bytes = sizeof(money_ledger_shared_state),
};
