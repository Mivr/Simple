#include <string.h>

#include "systems/money/books/view_pnl/tests/view_pnl_model.h"

static bool eik_of(const money_invoices_record *record, core_str_t eik) {
    return model_eik_length(record) == eik.len && memcmp(record->eik, eik.ptr, eik.len) == 0;
}

static bool mine(const model_state *state, uint32_t invoice, core_str_t eik) {
    const money_invoices_record *record = money_invoices_record_of(state->invoices, invoice);
    return record != NULL && money_invoices_state_of(state->invoices, invoice) == INVOICES_READ && eik_of(record, eik);
}

static void put_supplier(const model_state *state, model_text *out, core_str_t eik) {
    uint32_t latest = 0;
    int32_t latest_day = 0;
    core_str_t name = {NULL, 0};
    for (uint32_t invoice = 1; money_invoices_record_of(state->invoices, invoice) != NULL; invoice++) {
        int32_t day = money_invoices_record_of(state->invoices, invoice)->issued_day;
        if (!mine(state, invoice, eik) || (latest != 0u && day < latest_day)) continue;
        latest = invoice;
        latest_day = day;
    }
    if (latest != 0u) name = money_invoices_text_of(state->invoices, latest, INVOICES_FIELD_SUPPLIER);
    memcpy(out->text + out->used, eik.ptr, eik.len);
    out->used += eik.len;
    view_pnl_model_put(out, " (");
    if (name.len > 0u) {
        memcpy(out->text + out->used, name.ptr, name.len);
        out->used += name.len;
    } else {
        view_pnl_model_put(out, latest == 0u ? "no invoice yet" : "no name read");
    }
    view_pnl_model_put(out, ")");
}

static bool listed_before(const model_state *state, core_str_t eik, uint32_t upto, int32_t month) {
    for (uint32_t invoice = 1; invoice < upto; invoice++) {
        if (mine(state, invoice, eik) && monthcheck_invoice_month_issued(state->invoices, invoice) == month) return true;
    }
    return false;
}

static void put_affected(const model_state *state, model_text *out, core_str_t eik) {
    uint32_t count = 0;
    const char *separator = "; closed months affected: ";
    for (uint32_t invoice = 1; money_invoices_record_of(state->invoices, invoice) != NULL; invoice++) {
        count += mine(state, invoice, eik) ? 1u : 0u;
    }
    view_pnl_model_put(out, "Invoices of this supplier: ");
    view_pnl_model_put_number(out, count);
    for (uint32_t invoice = 1; money_invoices_record_of(state->invoices, invoice) != NULL; invoice++) {
        int32_t month = monthcheck_invoice_month_issued(state->invoices, invoice);
        if (!mine(state, invoice, eik) || !monthend_month_closed(state->months, month)) continue;
        if (listed_before(state, eik, invoice, month)) continue;
        view_pnl_model_put(out, separator);
        model_put_month(out, month);
        separator = ", ";
    }
    view_pnl_model_put(out, strcmp(separator, ", ") == 0 ? ".\n" : "; closed months affected: none.\n");
}

static void put_class(model_text *out, uint8_t class_kind) {
    core_str_t name = monthend_class_name(class_kind);
    memcpy(out->text + out->used, name.ptr, name.len);
    out->used += name.len;
}

static void put_refusal(model_text *out, uint8_t reason) {
    view_pnl_model_put(out, "Refused: ");
    if (reason == BOOKS_MONTHEND_REJECT_BAD_FIELD) {
        view_pnl_model_put(out, "the class is not valid (a field outside its limits)");
    } else if (reason == BOOKS_MONTHEND_REJECT_FULL) {
        view_pnl_model_put(out, "the month-end store is full (240 months, 2048 marks or 512 classes)");
    } else {
        view_pnl_model_put(out, "the change is not valid (reason ");
        view_pnl_model_put_number(out, reason);
        view_pnl_model_put(out, ")");
    }
    view_pnl_model_put(out, "; nothing changed.\n");
}

static void put_changed(const model_state *state, model_text *out, const books_answered *answered, core_str_t eik) {
    bool none = answered->supplier_class == BOOKS_CLASS_NONE;
    bool unchanged = answered->outcome == BOOKS_OUTCOME_UNCHANGED;
    view_pnl_model_put(out, unchanged ? "Unchanged: " : (none ? "Removed the class of " : "Set "));
    put_supplier(state, out, eik);
    view_pnl_model_put(out, unchanged ? " is already " : (none ? "" : " to "));
    if (!none) put_class(out, answered->supplier_class);
    if (none && unchanged) view_pnl_model_put(out, "without a class");
    view_pnl_model_put(out, ".\n");
    if (!unchanged) put_affected(state, out, eik);
}

model_reply model_class(const model_state *state, const books_answered *answered, core_str_t eik) {
    static model_text out;
    out = (model_text){model_buffer(), 0};
    if (answered->outcome == BOOKS_OUTCOME_REFUSED) {
        put_refusal(&out, answered->reason);
    } else {
        put_changed(state, &out, answered, eik);
    }
    return (model_reply){.is_error = answered->outcome == BOOKS_OUTCOME_REFUSED, .text = {out.text, out.used}};
}
