#include <string.h>

#include "systems/club/money/ledger/src/ledger_internal.h"

void ledger_emit(const ledger_ctx_t *ctx, uint16_t type, const void *payload, size_t bytes) {
    rx_emit_t *out = ctx->out;
    ev_t fact;
    if (!ev_put(&fact, ledger_row(type), payload, bytes)) return;
    fact.h.corr = ctx->command->h.corr;
    fact.h.mono_ms = ctx->command->h.mono_ms;
    if (out->ev != NULL && out->n < out->cap) {
        out->ev[out->n++] = fact;
    } else if (out->n <= out->cap && out->cap < UINT8_MAX) {
        out->n = (uint8_t)(out->cap + 1u);
    }
}

ledger_rejected_t ledger_rejection(uint32_t record, int32_t night, uint32_t import_key) {
    ledger_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.id = record;
    rejected.night = night;
    rejected.import_key = import_key;
    return rejected;
}

void ledger_reject(const ledger_ctx_t *ctx, ledger_rejected_t rejected, uint8_t reason) {
    rejected.command = ctx->command->h.type;
    rejected.reason = reason;
    ledger_emit(ctx, LEDGER_REJECTED, &rejected, sizeof rejected);
}

static void dispatch(const ledger_ctx_t *ctx) {
    switch (ctx->command->h.type) {
    case LEDGER_ADD_ENTRY: ledger_react_add_entry(ctx); break;
    case LEDGER_PUT_TEXT: ledger_react_text(ctx); break;
    case LEDGER_VOID_ENTRY: ledger_react_void(ctx); break;
    case LEDGER_RECORD_COUNT: ledger_react_count(ctx); break;
    case LEDGER_PUT_IMPORTED_ENTRY: ledger_react_imported_entry(ctx); break;
    case LEDGER_PUT_IMPORTED_COUNT: ledger_react_imported_count(ctx); break;
    default: break;
    }
}

void ledger_react(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    ledger_ctx_t ctx;
    if (slices == NULL || slices[0] == NULL || slices[1] == NULL || event == NULL || out == NULL) return;
    ctx.ledger = slices[0];
    ctx.texts = slices[1];
    ctx.command = event;
    ctx.out = out;
    dispatch(&ctx);
}
