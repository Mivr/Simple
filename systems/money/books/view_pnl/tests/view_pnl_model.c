#include "systems/money/books/view_pnl/tests/view_pnl_model.h"

#include <stdio.h>
#include <string.h>

#include "lib/fmt/euro/euro.h"
#include "lib/fmt/eutime/eutime.h"

static char buffer[MODEL_TEXT_BYTES];

static const char *const broken_text = "the month-end tools are not available.\n";

char *model_buffer(void) {
    return buffer;
}

int64_t model_add(int64_t first, int64_t second) {
    int64_t sum;
    if (!__builtin_add_overflow(first, second, &sum)) return sum;
    return second > 0 ? INT64_MAX : INT64_MIN;
}

int64_t model_negate(int64_t value) {
    return value == INT64_MIN ? INT64_MAX : -value;
}

int64_t model_sub(int64_t first, int64_t second) {
    return model_add(first, model_negate(second));
}

void view_pnl_model_put(model_text *out, const char *text) {
    size_t length = strlen(text);
    if (out->used + length >= MODEL_TEXT_BYTES) length = MODEL_TEXT_BYTES - out->used - 1u;
    memcpy(out->text + out->used, text, length);
    out->used += length;
}

void model_put_cents(model_text *out, int64_t cents) {
    char shown[40];
    uint64_t magnitude = cents < 0 ? (uint64_t)0 - (uint64_t)cents : (uint64_t)cents;
    (void)snprintf(shown, sizeof shown, "%s%llu.%02u", cents < 0 ? "-" : "", (unsigned long long)(magnitude / 100u),
                   (unsigned)(magnitude % 100u));
    view_pnl_model_put(out, shown);
}

void view_pnl_model_put_number(model_text *out, uint64_t value) {
    char shown[24];
    (void)snprintf(shown, sizeof shown, "%llu", (unsigned long long)value);
    view_pnl_model_put(out, shown);
}

void model_put_month(model_text *out, int64_t day) {
    char shown[16];
    int32_t held = day < 0 ? 0 : (day > VIEW_PNL_LAST_DAY ? VIEW_PNL_LAST_DAY : (int32_t)day);
    size_t length = eutime_month_to_text(eutime_month_first(held), shown, sizeof shown);
    shown[length] = 0;
    view_pnl_model_put(out, shown);
}

size_t model_eik_length(const money_invoices_record *record) {
    size_t length = 0;
    while (length < sizeof record->eik && record->eik[length] != 0) length++;
    return length;
}

uint8_t model_class_of(const model_state *state, const money_invoices_record *record) {
    size_t length = model_eik_length(record);
    uint8_t found;
    if (length == 0u) return BOOKS_CLASS_NONE;
    found = monthend_class_of(state->months, (core_str_t){record->eik, length});
    return found > BOOKS_CLASS_MAX ? (uint8_t)BOOKS_CLASS_NONE : found;
}

bool model_counted(const model_state *state, uint32_t invoice, int32_t month) {
    const money_invoices_record *record = money_invoices_record_of(state->invoices, invoice);
    if (record == NULL || money_invoices_state_of(state->invoices, invoice) != INVOICES_READ) return false;
    return record->kind != INVOICES_KIND_PROFORMA && monthcheck_invoice_month_issued(state->invoices, invoice) == month;
}

bool view_pnl_model_euro(const money_invoices_record *record, bool gross, int64_t *euro) {
    return euro_from_cents(gross ? record->gross_cents : record->net_cents, record->currency, euro);
}

static bool eik_text_ok(core_str_t eik) {
    if (eik.len != 9u && eik.len != 13u) return false;
    for (size_t place = 0; place < eik.len; place++) {
        if (eik.ptr[place] < '0' || eik.ptr[place] > '9') return false;
    }
    return true;
}

static model_reply reply_of(model_text *out, bool is_error) {
    return (model_reply){.is_error = is_error, .text = {.ptr = out->text, .len = out->used}};
}

static model_reply broken(void) {
    model_text out = {buffer, 0};
    view_pnl_model_put(&out, broken_text);
    return reply_of(&out, true);
}

static model_reply echoed(const model_call *call) {
    model_text out = {buffer, 0};
    if (call->tail_bytes == 0u) return broken();
    memcpy(buffer, call->tail, call->tail_bytes);
    out.used = call->tail_bytes;
    view_pnl_model_put(&out, "\n");
    return reply_of(&out, true);
}

static bool month_asked_ok(const books_answered *answered) {
    int32_t day = answered->month_day;
    return answered->view >= BOOKS_VIEW_ACCOUNTING && answered->view <= BOOKS_VIEW_BOTH && day >= BOOKS_DAY_MIN &&
           day <= BOOKS_DAY_MAX && eutime_month_first(day) == day;
}

static model_reply owned(const model_state *state, const model_call *call, uint16_t tool) {
    const books_answered *answered = call->answered;
    core_str_t tail = {(const char *)call->tail, call->tail_bytes};
    uint8_t outcome = answered->outcome;
    if (tool == VIEW_PNL_TOOL_PNL) {
        return outcome == BOOKS_OUTCOME_READ && call->tail_bytes == 0u && month_asked_ok(answered) ? view_pnl_model_month(state, answered)
                                                                                                    : broken();
    }
    if (outcome != BOOKS_OUTCOME_DONE && outcome != BOOKS_OUTCOME_UNCHANGED && outcome != BOOKS_OUTCOME_REFUSED) return broken();
    if (!eik_text_ok(tail) || answered->supplier_class > BOOKS_CLASS_MAX) return broken();
    return model_class(state, answered, tail);
}

model_reply view_pnl_model_answered(const model_state *state, const model_call *call) {
    const books_answered *answered = call->answered;
    uint16_t tool = answered->call.ticket.tool;
    bool text = answered->outcome == BOOKS_OUTCOME_BAD_ARGUMENTS || answered->outcome == BOOKS_OUTCOME_BROKEN;
    if (tool != VIEW_PNL_TOOL_CLASS && tool != VIEW_PNL_TOOL_PNL) return (model_reply){.silent = true};
    if (answered->text_bytes != call->tail_bytes) return broken();
    if (text) return echoed(call);
    if (!state->complete) return broken();
    return owned(state, call, tool);
}
