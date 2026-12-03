#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/ledger/src/ledger_glue.h"

static void ledger_thunk_add(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    money_ledger_add event;
    memcpy(&event, payload, sizeof event);
    ledger_on_add(view, head, &event, out);
}

static void ledger_thunk_void(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    money_ledger_void event;
    memcpy(&event, payload, sizeof event);
    ledger_on_void(view, head, &event, out);
}

static void ledger_thunk_count(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    money_ledger_count event;
    memcpy(&event, payload, sizeof event);
    ledger_on_count(view, head, &event, out);
}

static const ev_emit ledger_add_emits[] = {
    {.kind = MONEY_LEDGER_ENTRY_ADDED, .most = 1, .entry = &money_ledger_entry_added_entry},
    {.kind = MONEY_LEDGER_REJECTED, .most = 1, .entry = &money_ledger_rejected_entry},
    {.kind = MONEY_ANSWERED_CASH_WRITE, .most = 1, .entry = &money_answered_cash_write_entry},
};

static const ev_emit ledger_void_emits[] = {
    {.kind = MONEY_LEDGER_ENTRY_VOIDED, .most = 1, .entry = &money_ledger_entry_voided_entry},
    {.kind = MONEY_LEDGER_REJECTED, .most = 1, .entry = &money_ledger_rejected_entry},
    {.kind = MONEY_ANSWERED_CASH_WRITE, .most = 1, .entry = &money_answered_cash_write_entry},
};

static const ev_emit ledger_count_emits[] = {
    {.kind = MONEY_LEDGER_COUNT_RECORDED, .most = 1, .entry = &money_ledger_count_recorded_entry},
    {.kind = MONEY_LEDGER_ENTRY_ADDED, .most = 1, .entry = &money_ledger_entry_added_entry},
    {.kind = MONEY_LEDGER_REJECTED, .most = 1, .entry = &money_ledger_rejected_entry},
    {.kind = MONEY_ANSWERED_CASH_WRITE, .most = 1, .entry = &money_answered_cash_write_entry},
};

static const ev_handler ledger_handlers[] = {
    {.kind = MONEY_LEDGER_ADD, .least = sizeof(money_ledger_add), .entry = &money_ledger_add_entry,
     .handle = ledger_thunk_add, .emits = ledger_add_emits,
     .emit_count = sizeof ledger_add_emits / sizeof ledger_add_emits[0]},
    {.kind = MONEY_LEDGER_VOID, .least = sizeof(money_ledger_void), .entry = &money_ledger_void_entry,
     .handle = ledger_thunk_void, .emits = ledger_void_emits,
     .emit_count = sizeof ledger_void_emits / sizeof ledger_void_emits[0]},
    {.kind = MONEY_LEDGER_COUNT, .least = sizeof(money_ledger_count), .entry = &money_ledger_count_entry,
     .handle = ledger_thunk_count, .emits = ledger_count_emits,
     .emit_count = sizeof ledger_count_emits / sizeof ledger_count_emits[0]},
};

static const ev_read ledger_reads[] = {
    {.selector = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)},
};

const ev_module ledger_module = {
    .name = "money.ledger",
    .handlers = ledger_handlers,
    .handler_count = sizeof ledger_handlers / sizeof ledger_handlers[0],
    .reads = ledger_reads,
    .read_count = sizeof ledger_reads / sizeof ledger_reads[0],
    .state_bytes = 0,
};

const money_ledger_shared_ledger *ledger_read_ledger(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(money_ledger_shared_ledger));
}

unsigned char *ledger_emit_money_ledger_entry_added(ev_out *out, const money_ledger_entry_added *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONEY_LEDGER_ENTRY_ADDED, MONEY_ENTRY_ADDED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *ledger_emit_money_ledger_entry_voided(ev_out *out, const money_ledger_entry_voided *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONEY_LEDGER_ENTRY_VOIDED, MONEY_ENTRY_VOIDED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *ledger_emit_money_ledger_count_recorded(ev_out *out, const money_ledger_count_recorded *event,
                                                       uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONEY_LEDGER_COUNT_RECORDED, MONEY_COUNT_RECORDED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool ledger_emit_money_ledger_rejected(ev_out *out, const money_ledger_rejected *event) {
    unsigned char *payload = ev_reserve(out, MONEY_LEDGER_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool ledger_emit_money_answered_cash_write(ev_out *out, const money_answered_cash_write *event) {
    unsigned char *payload = ev_reserve(out, MONEY_ANSWERED_CASH_WRITE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
