#include <string.h>

#include "systems/money/books/view_pnl/src/view_pnl_glue.h"

typedef struct view_pnl_supplier {
    uint32_t latest;
    uint32_t count;
} view_pnl_supplier;

static view_pnl_supplier view_pnl_supplier_of(const view_pnl_inputs *reads, core_str_t eik) {
    view_pnl_supplier found = {0, 0};
    int32_t latest_day = 0;
    for (uint32_t invoice = 1; money_invoices_record_of(reads->invoices, invoice) != NULL; invoice++) {
        const money_invoices_record *record = money_invoices_record_of(reads->invoices, invoice);
        if (money_invoices_state_of(reads->invoices, invoice) != INVOICES_READ || !view_pnl_eik_is(record, eik)) continue;
        found.count++;
        if (found.latest != 0u && record->issued_day < latest_day) continue;
        found.latest = invoice;
        latest_day = record->issued_day;
    }
    return found;
}

static void view_pnl_put_supplier(rows *builder, const view_pnl_inputs *reads, core_str_t eik) {
    view_pnl_supplier found = view_pnl_supplier_of(reads, eik);
    core_str_t name = {NULL, 0};
    if (found.latest != 0u) name = money_invoices_text_of(reads->invoices, found.latest, INVOICES_FIELD_SUPPLIER);
    rows_text(builder, VIEW_PNL_KEY_TEXT, eik);
    rows_literal(builder, " (");
    if (name.len > 0u) {
        rows_text(builder, VIEW_PNL_KEY_NAME, name);
    } else {
        rows_literal(builder, found.latest == 0u ? "no invoice yet" : "no name read");
    }
    rows_literal(builder, ")");
}

static bool view_pnl_listed_before(const view_pnl_inputs *reads, core_str_t eik, uint32_t upto, int32_t month) {
    for (uint32_t invoice = 1; invoice < upto && money_invoices_record_of(reads->invoices, invoice) != NULL; invoice++) {
        const money_invoices_record *record = money_invoices_record_of(reads->invoices, invoice);
        if (money_invoices_state_of(reads->invoices, invoice) != INVOICES_READ || !view_pnl_eik_is(record, eik)) continue;
        if (monthcheck_invoice_month_issued(reads->invoices, invoice) == month) return true;
    }
    return false;
}

static void view_pnl_put_affected(rows *builder, const view_pnl_inputs *reads, core_str_t eik) {
    const char *separator = "; closed months affected: ";
    rows_literal(builder, "Invoices of this supplier: ");
    rows_unsigned(builder, VIEW_PNL_KEY_NUMBER, view_pnl_supplier_of(reads, eik).count);
    for (uint32_t invoice = 1; money_invoices_record_of(reads->invoices, invoice) != NULL; invoice++) {
        const money_invoices_record *record = money_invoices_record_of(reads->invoices, invoice);
        int32_t month = monthcheck_invoice_month_issued(reads->invoices, invoice);
        if (money_invoices_state_of(reads->invoices, invoice) != INVOICES_READ || !view_pnl_eik_is(record, eik)) continue;
        if (!monthend_month_closed(reads->months, month) || view_pnl_listed_before(reads, eik, invoice, month)) continue;
        rows_literal(builder, separator);
        words_put_month(builder, VIEW_PNL_KEY_DATE, month);
        separator = ", ";
    }
    if (separator[0] == ';') rows_literal(builder, "; closed months affected: none");
    rows_literal(builder, ".\n");
}

static void view_pnl_put_class_name(rows *builder, uint8_t class_kind) {
    rows_text(builder, VIEW_PNL_KEY_NAME, monthend_class_name(class_kind));
}

static void view_pnl_put_unchanged(rows *builder, const view_pnl_subject *subject) {
    uint8_t class_kind = subject->answered->supplier_class;
    rows_literal(builder, "Unchanged: ");
    view_pnl_put_supplier(builder, &subject->reads, subject->text);
    rows_literal(builder, " is already ");
    if (class_kind == BOOKS_CLASS_NONE) {
        rows_literal(builder, "without a class");
    } else {
        view_pnl_put_class_name(builder, class_kind);
    }
    rows_literal(builder, ".\n");
}

static void view_pnl_put_done(rows *builder, const view_pnl_subject *subject) {
    uint8_t class_kind = subject->answered->supplier_class;
    rows_literal(builder, class_kind == BOOKS_CLASS_NONE ? "Removed the class of " : "Set ");
    view_pnl_put_supplier(builder, &subject->reads, subject->text);
    if (class_kind != BOOKS_CLASS_NONE) {
        rows_literal(builder, " to ");
        view_pnl_put_class_name(builder, class_kind);
    }
    rows_literal(builder, ".\n");
    view_pnl_put_affected(builder, &subject->reads, subject->text);
}

void view_pnl_put_refusal(rows *builder, uint8_t reason) {
    rows_literal(builder, "Refused: ");
    if (reason == BOOKS_MONTHEND_REJECT_BAD_FIELD) {
        rows_literal(builder, "the class is not valid (a field outside its limits)");
    } else if (reason == BOOKS_MONTHEND_REJECT_FULL) {
        rows_literal(builder, "the month-end store is full (240 months, 2048 marks or 512 classes)");
    } else {
        rows_literal(builder, "the change is not valid (reason ");
        rows_unsigned(builder, VIEW_PNL_KEY_NUMBER, reason);
        rows_literal(builder, ")");
    }
    rows_literal(builder, "; nothing changed.\n");
}

void view_pnl_fill_class(rows *builder, const void *subject) {
    const view_pnl_subject *held = subject;
    uint8_t outcome = held->answered->outcome;
    rows_begin(builder, VIEW_PNL_SHAPE_TEXT);
    if (outcome == BOOKS_OUTCOME_REFUSED) {
        view_pnl_put_refusal(builder, held->answered->reason);
    } else if (outcome == BOOKS_OUTCOME_UNCHANGED) {
        view_pnl_put_unchanged(builder, held);
    } else {
        view_pnl_put_done(builder, held);
    }
}
