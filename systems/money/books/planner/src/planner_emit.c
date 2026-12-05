#include <stdint.h>
#include <string.h>

#include "systems/money/books/planner/src/planner_glue.h"

typedef struct {
    const void *fixed;
    uint32_t fixed_bytes;
    uint32_t reserved;
    core_str_t tail;
} planner_record;

static bool planner_put(ev_out *out, uint16_t kind, planner_record record) {
    uint32_t bytes = record.tail.ptr == NULL ? 0u : (uint32_t)record.tail.len;
    unsigned char *payload = ev_reserve(out, kind, record.fixed_bytes + bytes);
    if (payload == NULL) return false;
    memcpy(payload, record.fixed, record.fixed_bytes);
    if (bytes > 0u) memcpy(payload + record.fixed_bytes, record.tail.ptr, bytes);
    ev_commit(out);
    return true;
}

static planner_record planner_record_of(const void *fixed, uint32_t fixed_bytes, core_str_t tail) {
    planner_record record = {.fixed = fixed, .fixed_bytes = fixed_bytes, .reserved = 0, .tail = tail};
    return record;
}

static const core_str_t planner_no_tail = {NULL, 0};

bool planner_emit_member_added(ev_out *out, const books_recon_member_added *event, core_str_t note) {
    return planner_put(out, BOOKS_RECON_MEMBER_ADDED, planner_record_of(event, sizeof *event, note));
}

bool planner_emit_recon_rejected(ev_out *out, const books_recon_rejected *event) {
    return planner_put(out, BOOKS_RECON_REJECTED, planner_record_of(event, sizeof *event, planner_no_tail));
}

bool planner_emit_dissolved(ev_out *out, const books_recon_dissolved *event, core_str_t reason) {
    return planner_put(out, BOOKS_RECON_DISSOLVED, planner_record_of(event, sizeof *event, reason));
}

bool planner_emit_voided(ev_out *out, const books_bankbook_voided *event) {
    return planner_put(out, BOOKS_BANKBOOK_VOIDED, planner_record_of(event, sizeof *event, planner_no_tail));
}

bool planner_emit_bankbook_rejected(ev_out *out, const books_bankbook_rejected *event) {
    return planner_put(out, BOOKS_BANKBOOK_REJECTED, planner_record_of(event, sizeof *event, planner_no_tail));
}

bool planner_emit_set_payment(ev_out *out, const invoices_set_payment *event, core_str_t note) {
    return planner_put(out, INVOICES_SET_PAYMENT, planner_record_of(event, sizeof *event, note));
}

bool planner_emit_payment_marked(ev_out *out, const bank_payreq_payment_marked *event) {
    return planner_put(out, BANK_PAYREQ_PAYMENT_MARKED, planner_record_of(event, sizeof *event, planner_no_tail));
}

bool planner_emit_payreq_rejected(ev_out *out, const bank_payreq_rejected *event) {
    return planner_put(out, BANK_PAYREQ_REJECTED, planner_record_of(event, sizeof *event, planner_no_tail));
}

bool planner_emit_answered_match(ev_out *out, const books_answered *event, core_str_t text) {
    return planner_put(out, BOOKS_ANSWERED_MATCH, planner_record_of(event, sizeof *event, text));
}
