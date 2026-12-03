#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/bank/cardpay/src/cardpay_glue.h"

static void cardpay_thunk_put_sale(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    bank_cardpay_sale event;
    memcpy(&event, payload, sizeof event);
    cardpay_on_put_sale(view, head, &event, out);
}

static void cardpay_thunk_put_taken_up_to(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                          ev_out *out) {
    bank_cardpay_mark event;
    memcpy(&event, payload, sizeof event);
    cardpay_on_put_taken_up_to(view, head, &event, out);
}

static const ev_emit cardpay_put_sale_emits[] = {
    {.kind = BANK_CARDPAY_SALE_SET, .most = 1, .entry = &bank_cardpay_sale_set_entry},
    {.kind = BANK_CARDPAY_REJECTED, .most = 1, .entry = &bank_cardpay_rejected_entry},
};

static const ev_emit cardpay_put_taken_up_to_emits[] = {
    {.kind = BANK_CARDPAY_TAKEN_UP_TO, .most = 1, .entry = &bank_cardpay_taken_up_to_entry},
    {.kind = BANK_CARDPAY_REJECTED, .most = 1, .entry = &bank_cardpay_rejected_entry},
};

static const ev_handler cardpay_handlers[] = {
    {.kind = BANK_CARDPAY_PUT_SALE, .least = sizeof(bank_cardpay_sale), .entry = &bank_cardpay_put_sale_entry,
     .handle = cardpay_thunk_put_sale, .emits = cardpay_put_sale_emits,
     .emit_count = sizeof cardpay_put_sale_emits / sizeof cardpay_put_sale_emits[0]},
    {.kind = BANK_CARDPAY_PUT_TAKEN_UP_TO, .least = sizeof(bank_cardpay_mark),
     .entry = &bank_cardpay_put_taken_up_to_entry, .handle = cardpay_thunk_put_taken_up_to,
     .emits = cardpay_put_taken_up_to_emits,
     .emit_count = sizeof cardpay_put_taken_up_to_emits / sizeof cardpay_put_taken_up_to_emits[0]},
};

static const ev_read cardpay_reads[] = {
    {.selector = "money.bank", .bytes = sizeof(money_bank_bank)},
};

const ev_module cardpay_module = {
    .name = "bank.cardpay",
    .handlers = cardpay_handlers,
    .handler_count = sizeof cardpay_handlers / sizeof cardpay_handlers[0],
    .reads = cardpay_reads,
    .read_count = sizeof cardpay_reads / sizeof cardpay_reads[0],
    .state_bytes = 0,
    .scratch_bytes = 0,
};

const money_bank_bank *cardpay_read_bank(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(money_bank_bank));
}

bool cardpay_emit_sale_set(ev_out *out, const bank_cardpay_sale *event) {
    unsigned char *payload = ev_reserve(out, BANK_CARDPAY_SALE_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool cardpay_emit_taken_up_to(ev_out *out, const bank_cardpay_mark *event) {
    unsigned char *payload = ev_reserve(out, BANK_CARDPAY_TAKEN_UP_TO, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool cardpay_emit_rejected(ev_out *out, const bank_cardpay_rejected *event) {
    unsigned char *payload = ev_reserve(out, BANK_CARDPAY_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
