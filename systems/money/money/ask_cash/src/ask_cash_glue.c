#include <stddef.h>
#include <string.h>

#include "systems/money/money/ask_cash/src/ask_cash_glue.h"

static void ask_cash_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    ask_cash_on_call_asked(view, head, &event, out);
}

static const ev_emit ask_cash_call_asked_emits[] = {
    {.kind = MONEY_LEDGER_ADD, .most = 1, .entry = &money_ledger_add_entry},
    {.kind = MONEY_LEDGER_VOID, .most = 1, .entry = &money_ledger_void_entry},
    {.kind = MONEY_LEDGER_COUNT, .most = 1, .entry = &money_ledger_count_entry},
    {.kind = MONEY_ANSWERED_CASH_BOOKS, .most = 1, .entry = &money_answered_cash_books_entry},
    {.kind = MONEY_ANSWERED_CASH_WRITE, .most = 1, .entry = &money_answered_cash_write_entry},
};

static const ev_handler ask_cash_handlers[] = {
    {.kind = MONEY_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = ask_cash_thunk_call_asked, .emits = ask_cash_call_asked_emits,
     .emit_count = sizeof ask_cash_call_asked_emits / sizeof ask_cash_call_asked_emits[0]},
};

static const ev_read ask_cash_reads[] = {
    {.selector = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)},
    {.selector = "money.sales_shared", .bytes = sizeof(money_sales_shared_sales)},
};

const ev_module ask_cash_module = {
    .name = "money.ask_cash",
    .handlers = ask_cash_handlers,
    .handler_count = sizeof ask_cash_handlers / sizeof ask_cash_handlers[0],
    .reads = ask_cash_reads,
    .read_count = sizeof ask_cash_reads / sizeof ask_cash_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(ask_cash_scratch),
};

unsigned char *ask_cash_emit_money_ledger_add(ev_out *out, const money_ledger_add *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONEY_LEDGER_ADD, MONEY_LEDGER_ADD_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *ask_cash_emit_money_ledger_void(ev_out *out, const money_ledger_void *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONEY_LEDGER_VOID, MONEY_LEDGER_VOID_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *ask_cash_emit_money_ledger_count(ev_out *out, const money_ledger_count *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONEY_LEDGER_COUNT, MONEY_LEDGER_COUNT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *ask_cash_emit_money_answered_cash_books(ev_out *out, const money_answered_cash_books *event,
                                                       uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONEY_ANSWERED_CASH_BOOKS, MONEY_ANSWERED_BOOKS_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *ask_cash_emit_money_answered_cash_write(ev_out *out, const money_answered_cash_write *event,
                                                       uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MONEY_ANSWERED_CASH_WRITE, MONEY_ANSWERED_WRITE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const money_ledger_shared_ledger *ask_cash_read_ledger_shared(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(money_ledger_shared_ledger));
}

const money_sales_shared_sales *ask_cash_read_sales_shared(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(money_sales_shared_sales));
}
