#include <string.h>

#include "systems/club/invoices/invtool/src/invtool_internal.h"

static invtool_result_t judge(const ev_t *facts, size_t n_facts, uint16_t expected) {
    invtool_result_t result = {INVTOOL_NO_FACT, 0, NULL};
    invoices_rejected_t rejected;
    size_t position;
    for (position = 0; position < n_facts; position++) {
        if (facts[position].h.type == expected) {
            result.outcome = INVTOOL_ANSWERED;
            result.fact = &facts[position];
            return result;
        }
        if (ev_get(&facts[position], invtool_row(INVOICES_REJECTED), &rejected, sizeof rejected)) {
            result.outcome = INVTOOL_REFUSED;
            result.reason = rejected.reason;
            return result;
        }
    }
    return result;
}

invtool_result_t invtool_submit(invtool_ctx_t *ctx, uint16_t type, const void *payload, size_t bytes,
                                uint16_t expected) {
    invtool_result_t failed = {INVTOOL_NOT_RECORDED, 0, NULL};
    ev_t command;
    size_t n_facts = 0;
    memset(&command, 0, sizeof command);
    if (!ev_put(&command, invtool_row(type), payload, bytes)) return failed;
    if (club_submit(&ctx->env, &command, ctx->facts, INVTOOL_FACTS_CAP, &n_facts) != CLUB_SUBMIT_OK) return failed;
    return judge(ctx->facts, n_facts < INVTOOL_FACTS_CAP ? n_facts : INVTOOL_FACTS_CAP, expected);
}

static uint8_t part_failure(invtool_result_t result, bool nothing_ok) {
    if (result.outcome == INVTOOL_ANSWERED) return INVTOOL_SENT;
    if (result.outcome == INVTOOL_NO_FACT && nothing_ok) return INVTOOL_SENT;
    if (result.outcome == INVTOOL_REFUSED && result.reason != 0) return result.reason;
    return INVTOOL_SEND_FAILED;
}

uint8_t invtool_send_text(invtool_ctx_t *ctx, uint32_t invoice, uint8_t field, core_str_t value, bool nothing_ok) {
    size_t parts = textparts_count(value), part;
    textparts_part_t made;
    if (parts == 0) return INVTOOL_SEND_FAILED;
    for (part = 0; part < parts; part++) {
        uint8_t failure;
        if (!textparts_make(value, part, &made)) return INVTOOL_SEND_FAILED;
        club_id_from_u32(made.owner, invoice);
        made.field = field;
        failure = part_failure(invtool_submit(ctx, INVOICES_PUT_TEXT, &made, sizeof made, INVOICES_TEXT_SET),
                               nothing_ok);
        if (failure != INVTOOL_SENT) return failure;
    }
    return INVTOOL_SENT;
}

bool invtool_put_refusal(core_buf_t *text, invtool_result_t result, const char *what) {
    if (result.outcome != INVTOOL_REFUSED) {
        return invtool_fail(text, "Not recorded: the change could not be recorded.");
    }
    if (result.reason == INVOICES_REJECT_TEXTS_FULL) {
        return invtool_fail(text, "Refused: the invoice text space is full; nothing changed.");
    }
    invtool_put(text, "Refused: ");
    invtool_put(text, what);
    invtool_put(text, " is not valid (reason ");
    invtool_put_u64(text, result.reason);
    return invtool_fail(text, "); nothing changed.");
}
