#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/bank/payreq/payreq.h"
#include "systems/club/invoices/invtool/src/invtool_internal.h"

_Static_assert(INVTOOL_TEXT_BUDGET == 24000, "the answers stay within 24000 bytes");
_Static_assert(INVTOOL_NOT_SHOWN_RESERVE + INVTOOL_TOTALS_RESERVE < INVTOOL_TEXT_BUDGET, "a page keeps room for lines");
_Static_assert(INVTOOL_CANDIDATES == 5, "get_invoice shows at most 5 possible cash entries");
_Static_assert(INVTOOL_GROUPS_SHOWN <= INVTOOL_GROUPS_CAP, "the shown groups are kept groups");
_Static_assert((int)INVOICES_REQUEST_PAID == (int)PAYREQ_PAID, "request statuses are payreq statuses");
_Static_assert((int)INVOICES_REQUEST_CANCELLED == (int)PAYREQ_CANCELLED, "request statuses are payreq statuses");
_Static_assert((int)INVOICES_REQUEST_REQUESTED == (int)PAYREQ_REQUESTED, "request statuses are payreq statuses");

static uint8_t payreq_word(const void *payreq, uint32_t request) {
    return (uint8_t)payreq_status(payreq, request, NULL);
}

invtool_ctx_t *invtool_bound(void *ctx) {
    invtool_ctx_t *bound = ctx;
    if (bound == NULL || bound->invoices == NULL || bound->texts == NULL || bound->ledger == NULL) return NULL;
    if (bound->ledger_texts == NULL || bound->people == NULL || bound->requests.ctx == NULL) return NULL;
    return bound->env.call == NULL ? NULL : bound;
}

static bool invtool_bind(void *ctx, const club_env_t *env) {
    invtool_ctx_t *bound = ctx;
    if (bound == NULL) return false;
    memset(bound, 0, sizeof *bound);
    if (env == NULL || env->call == NULL) return false;
    bound->invoices = club_slice(env, INVOICES_SLICE);
    bound->texts = club_slice(env, INVOICES_TEXTS_SLICE);
    bound->ledger = club_slice(env, LEDGER_SLICE);
    bound->ledger_texts = club_slice(env, LEDGER_TEXTS_SLICE);
    bound->people = club_slice(env, CLUB_SLICE_PEOPLE);
    bound->requests.ctx = club_slice(env, PAYREQ_SLICE);
    bound->requests.status = payreq_word;
    bound->env = *env;
    if (invtool_bound(bound) != NULL) return true;
    memset(bound, 0, sizeof *bound);
    return false;
}

const ev_type_t *invtool_row(uint16_t type) {
    size_t position;
    for (position = 0; position < invoices_n_types; position++) {
        if (invoices_types[position].id == type) return &invoices_types[position];
    }
    return NULL;
}

int32_t invtool_today(const invtool_ctx_t *ctx) {
    return eutime_local_day(ctx->env.call->now_utc, CLUB_UTC_OFFSET_S);
}

uint8_t invtool_request_status(const invtool_ctx_t *ctx, uint32_t request) {
    return ctx->requests.status(ctx->requests.ctx, request);
}

bool invtool_entry_voided(const invtool_ctx_t *ctx, uint32_t entry) {
    const ledger_record_t *record = ledger_entry(ctx->ledger, entry);
    return record == NULL || (record->flags & LEDGER_FLAG_VOIDED) != 0;
}

bool invtool_not_available(core_buf_t *text) {
    return invtool_fail(text, "the invoice list is not available.");
}

bool invtool_finish(const core_buf_t *text, bool *is_error, bool succeeded) {
    *is_error = !succeeded;
    return !core_buf_overflow(text);
}

const club_toolset_t invtool_toolset = {
    "invoices", invtool_tools, INVTOOL_TOOLS, sizeof(invtool_ctx_t), invtool_bind,
};
