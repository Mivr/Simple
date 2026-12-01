#include <string.h>

#include "systems/club/books/closetool/src/closetool_internal.h"

static const ev_type_t *row_in(const ev_type_t *rows, size_t count, uint16_t type) {
    size_t position;
    for (position = 0; position < count; position++) {
        if (rows[position].id == type) return &rows[position];
    }
    return NULL;
}

const ev_type_t *closetool_row(uint16_t type) {
    const ev_type_t *found = row_in(monthend_types, monthend_n_types, type);
    return found != NULL ? found : row_in(fiscal_types, fiscal_n_types, type);
}

static bool rejection_reason(const ev_t *fact, uint8_t *reason) {
    monthend_rejected_t month_rejected;
    fiscal_rejected_t fiscal_rejected;
    if (fact->h.type == MONTHEND_REJECTED) {
        if (!ev_get(fact, closetool_row(MONTHEND_REJECTED), &month_rejected, sizeof month_rejected)) return false;
        *reason = month_rejected.reason;
        return true;
    }
    if (fact->h.type != FISCAL_REJECTED) return false;
    if (!ev_get(fact, closetool_row(FISCAL_REJECTED), &fiscal_rejected, sizeof fiscal_rejected)) return false;
    *reason = fiscal_rejected.reason;
    return true;
}

static closetool_result_t judge(const ev_t *facts, size_t n_facts, uint16_t expected) {
    closetool_result_t result = {CLOSETOOL_NO_FACT, 0, 0};
    size_t position;
    for (position = 0; position < n_facts; position++) {
        result.fact = position;
        if (facts[position].h.type == expected) {
            result.outcome = CLOSETOOL_ANSWERED;
            return result;
        }
        if (rejection_reason(&facts[position], &result.reason)) {
            result.outcome = CLOSETOOL_REFUSED;
            return result;
        }
    }
    result.fact = 0;
    return result;
}

closetool_result_t closetool_submit(closetool_ctx_t *ctx, uint16_t type, const void *payload, size_t bytes,
                                    uint16_t expected) {
    closetool_result_t failed = {CLOSETOOL_NOT_RECORDED, 0, 0};
    ev_t command;
    size_t n_facts = 0;
    memset(&command, 0, sizeof command);
    if (!ev_put(&command, closetool_row(type), payload, bytes)) return failed;
    if (club_submit(&ctx->env, &command, ctx->facts, CLOSETOOL_FACTS_CAP, &n_facts) != CLUB_SUBMIT_OK) return failed;
    return judge(ctx->facts, n_facts < CLOSETOOL_FACTS_CAP ? n_facts : CLOSETOOL_FACTS_CAP, expected);
}

bool closetool_fact(const closetool_ctx_t *ctx, const closetool_result_t *result, uint16_t type, void *payload,
                    size_t bytes) {
    if (result->outcome != CLOSETOOL_ANSWERED || result->fact >= CLOSETOOL_FACTS_CAP) return false;
    return ev_get(&ctx->facts[result->fact], closetool_row(type), payload, bytes);
}
