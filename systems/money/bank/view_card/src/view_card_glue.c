#include <stddef.h>
#include <string.h>

#include "systems/money/bank/view_card/src/view_card_glue.h"

static void view_card_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    bank_answered_card event;
    memcpy(&event, payload, sizeof event);
    view_card_on_answered(view, head, &event, out);
}

static const ev_emit view_card_answered_emits[] = {
    {.kind = BANK_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler view_card_handlers[] = {
    {.kind = BANK_ANSWERED_CARD, .least = sizeof(bank_answered_card), .entry = &bank_answered_card_entry,
     .handle = view_card_thunk_answered, .emits = view_card_answered_emits,
     .emit_count = sizeof view_card_answered_emits / sizeof view_card_answered_emits[0]},
};

static const ev_read view_card_reads[] = {
    {.selector = "money.bank", .bytes = sizeof(money_bank_bank)},
    {.selector = "money.sales_shared", .bytes = sizeof(money_sales_shared_sales)},
    {.selector = "bank.wallet", .bytes = sizeof(wallet_book)},
};

const ev_module view_card_module = {
    .name = "bank.view_card",
    .handlers = view_card_handlers,
    .handler_count = sizeof view_card_handlers / sizeof view_card_handlers[0],
    .reads = view_card_reads,
    .read_count = sizeof view_card_reads / sizeof view_card_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(view_card_scratch),
};

unsigned char *view_card_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, BANK_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const money_bank_bank *view_card_read_bank(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(money_bank_bank));
}

const money_sales_shared_sales *view_card_read_sales(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(money_sales_shared_sales));
}

const wallet_book *view_card_read_wallet(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(wallet_book));
}
