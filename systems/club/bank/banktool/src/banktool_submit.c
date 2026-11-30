#include <string.h>

#include "systems/club/bank/banktool/src/banktool_internal.h"

static const ev_type_t *row_in(const ev_type_t *rows, size_t count, uint16_t type) {
    size_t position;
    for (position = 0; position < count; position++) {
        if (rows[position].id == type) return &rows[position];
    }
    return NULL;
}

const ev_type_t *banktool_row(uint16_t type) {
    const ev_type_t *found = row_in(payreq_types, payreq_n_types, type);
    return found != NULL ? found : row_in(invoices_types, invoices_n_types, type);
}

static bool rejection_reason(const ev_t *fact, uint8_t *reason) {
    payreq_rejected_t payreq_rejected;
    invoices_rejected_t invoices_rejected;
    if (ev_get(fact, banktool_row(PAYREQ_REJECTED), &payreq_rejected, sizeof payreq_rejected)) {
        *reason = payreq_rejected.reason;
        return true;
    }
    if (ev_get(fact, banktool_row(INVOICES_REJECTED), &invoices_rejected, sizeof invoices_rejected)) {
        *reason = invoices_rejected.reason;
        return true;
    }
    return false;
}

static banktool_result_t judge(const ev_t *facts, size_t n_facts, uint16_t expected) {
    banktool_result_t result = {BANKTOOL_NO_FACT, 0, 0};
    size_t position;
    for (position = 0; position < n_facts; position++) {
        result.fact = position;
        if (facts[position].h.type == expected) {
            result.outcome = BANKTOOL_ANSWERED;
            return result;
        }
        if (rejection_reason(&facts[position], &result.reason)) {
            result.outcome = BANKTOOL_REFUSED;
            return result;
        }
    }
    result.fact = 0;
    return result;
}

banktool_result_t banktool_submit(banktool_ctx_t *ctx, uint16_t type, const void *payload, size_t bytes,
                                  uint16_t expected) {
    banktool_result_t failed = {BANKTOOL_NOT_RECORDED, 0, 0};
    ev_t command;
    size_t n_facts = 0;
    memset(&command, 0, sizeof command);
    if (!ev_put(&command, banktool_row(type), payload, bytes)) return failed;
    if (club_submit(&ctx->env, &command, ctx->facts, BANKTOOL_FACTS_CAP, &n_facts) != CLUB_SUBMIT_OK) return failed;
    return judge(ctx->facts, n_facts < BANKTOOL_FACTS_CAP ? n_facts : BANKTOOL_FACTS_CAP, expected);
}

bool banktool_send_reason(banktool_ctx_t *ctx, uint32_t request, core_str_t reason) {
    size_t n_parts = textparts_count(reason), part;
    textparts_part_t made;
    if (n_parts == 0) return false;
    for (part = 0; part < n_parts; part++) {
        if (!textparts_make(reason, part, &made)) return false;
        club_id_from_u32(made.owner, request);
        made.field = PAYREQ_FIELD_REASON;
        if (banktool_submit(ctx, PAYREQ_PUT_REASON, &made, sizeof made, PAYREQ_REASON_SET).outcome !=
            BANKTOOL_ANSWERED) {
            return false;
        }
    }
    return true;
}
