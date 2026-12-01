#include <string.h>

#include "systems/club/books/booktool/src/booktool_internal.h"

enum { REJECTED_BYTES = 16, REJECTED_REASON_AT = 10, PAYREQ_REJECTED_REASON_AT = 6 };

typedef struct {
    const ev_type_t *rows;
    const size_t *count;
} booktool_rows_t;

typedef struct {
    uint16_t type;
    uint8_t reason_at;
} booktool_rejection_t;

static const booktool_rejection_t rejections[] = {
    {BANKBOOK_REJECTED, REJECTED_REASON_AT},
    {RECON_REJECTED, REJECTED_REASON_AT},
    {INVOICES_REJECTED, REJECTED_REASON_AT},
    {PAYREQ_REJECTED, PAYREQ_REJECTED_REASON_AT},
};

_Static_assert(sizeof(bankbook_rejected_t) == REJECTED_BYTES, "every rejection fact is 16 bytes");
_Static_assert(sizeof(recon_rejected_t) == REJECTED_BYTES, "every rejection fact is 16 bytes");
_Static_assert(sizeof(invoices_rejected_t) == REJECTED_BYTES, "every rejection fact is 16 bytes");
_Static_assert(sizeof(payreq_rejected_t) == REJECTED_BYTES, "every rejection fact is 16 bytes");
_Static_assert(offsetof(bankbook_rejected_t, reason) == REJECTED_REASON_AT, "the reason is read at its offset");
_Static_assert(offsetof(recon_rejected_t, reason) == REJECTED_REASON_AT, "the reason is read at its offset");
_Static_assert(offsetof(invoices_rejected_t, reason) == REJECTED_REASON_AT, "the reason is read at its offset");
_Static_assert(offsetof(payreq_rejected_t, reason) == PAYREQ_REJECTED_REASON_AT, "the reason is read at its offset");

static const ev_type_t *row_in(const ev_type_t *rows, size_t count, uint16_t type) {
    size_t position;
    for (position = 0; position < count; position++) {
        if (rows[position].id == type) return &rows[position];
    }
    return NULL;
}

const ev_type_t *booktool_row(uint16_t type) {
    const ev_type_t *found = row_in(bankbook_types, bankbook_n_types, type);
    if (found == NULL) found = row_in(recon_types, recon_n_types, type);
    if (found == NULL) found = row_in(invoices_types, invoices_n_types, type);
    if (found == NULL) found = row_in(payreq_types, payreq_n_types, type);
    return found;
}

static bool rejection_reason(const ev_t *fact, uint8_t *reason) {
    uint8_t raw[REJECTED_BYTES];
    size_t position;
    for (position = 0; position < sizeof rejections / sizeof rejections[0]; position++) {
        if (fact->h.type != rejections[position].type) continue;
        if (!ev_get(fact, booktool_row(fact->h.type), raw, sizeof raw)) return false;
        *reason = raw[rejections[position].reason_at];
        return true;
    }
    return false;
}

static booktool_result_t judge(const ev_t *facts, size_t n_facts, uint16_t expected) {
    booktool_result_t result = {BOOKTOOL_NO_FACT, 0, 0};
    size_t position;
    for (position = 0; position < n_facts; position++) {
        result.fact = position;
        if (facts[position].h.type == expected) {
            result.outcome = BOOKTOOL_ANSWERED;
            return result;
        }
        if (rejection_reason(&facts[position], &result.reason)) {
            result.outcome = BOOKTOOL_REFUSED;
            return result;
        }
    }
    result.fact = 0;
    return result;
}

booktool_result_t booktool_submit(booktool_ctx_t *ctx, uint16_t type, const void *payload, size_t bytes,
                                  uint16_t expected) {
    booktool_result_t failed = {BOOKTOOL_NOT_RECORDED, 0, 0};
    ev_t command;
    size_t n_facts = 0;
    memset(&command, 0, sizeof command);
    if (!ev_put(&command, booktool_row(type), payload, bytes)) return failed;
    if (club_submit(&ctx->env, &command, ctx->facts, BOOKTOOL_FACTS_CAP, &n_facts) != CLUB_SUBMIT_OK) return failed;
    return judge(ctx->facts, n_facts < BOOKTOOL_FACTS_CAP ? n_facts : BOOKTOOL_FACTS_CAP, expected);
}

bool booktool_fact(const booktool_ctx_t *ctx, const booktool_result_t *result, uint16_t type, void *payload,
                   size_t bytes) {
    if (result->outcome != BOOKTOOL_ANSWERED || result->fact >= BOOKTOOL_FACTS_CAP) return false;
    return ev_get(&ctx->facts[result->fact], booktool_row(type), payload, bytes);
}

bool booktool_send_parts(booktool_ctx_t *ctx, const booktool_text_target_t *target, core_str_t value,
                         booktool_result_t *stopped) {
    size_t n_parts = textparts_count(value), part;
    textparts_part_t made;
    for (part = 0; part < n_parts; part++) {
        if (!textparts_make(value, part, &made)) {
            stopped->outcome = BOOKTOOL_NOT_RECORDED;
            return false;
        }
        club_id_from_u32(made.owner, target->owner);
        made.field = target->field;
        *stopped = booktool_submit(ctx, target->command, &made, sizeof made, target->fact);
        if (stopped->outcome != BOOKTOOL_ANSWERED) return false;
    }
    return true;
}

bool booktool_send_text(booktool_ctx_t *ctx, uint32_t line, uint8_t field, core_str_t value,
                        booktool_result_t *stopped) {
    booktool_text_target_t target = {BANKBOOK_PUT_TEXT, BANKBOOK_TEXT_SET, line, field};
    return booktool_send_parts(ctx, &target, value, stopped);
}
