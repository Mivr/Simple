#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/view_list/src/view_list_glue.h"

view_list_filter view_list_filter_of(const view_list_subject *subject) {
    const invoices_answered_list *answered = subject->answered;
    return (view_list_filter){.status = answered->status, .from_day = answered->from_day, .to_day = answered->to_day,
                              .supplier = subject->supplier};
}

static bool view_list_all_digits(core_str_t text) {
    for (size_t position = 0; position < text.len; position++) {
        if (text.ptr[position] < '0' || text.ptr[position] > '9') return false;
    }
    return true;
}

static char view_list_lower(char letter) {
    return letter >= 'A' && letter <= 'Z' ? (char)(letter + ('a' - 'A')) : letter;
}

static bool view_list_matches_at(core_str_t text, size_t offset, core_str_t part) {
    for (size_t position = 0; position < part.len; position++) {
        if (view_list_lower(text.ptr[offset + position]) != view_list_lower(part.ptr[position])) return false;
    }
    return true;
}

static bool view_list_contains_folded(core_str_t text, core_str_t part) {
    if (part.len > text.len) return false;
    for (size_t offset = 0; offset + part.len <= text.len; offset++) {
        if (view_list_matches_at(text, offset, part)) return true;
    }
    return false;
}

static bool view_list_supplier_passes(const view_list_subject *subject, const view_list_filter *filter, uint32_t invoice) {
    if (filter->supplier.len == 0) return true;
    if (view_list_all_digits(filter->supplier)) {
        return core_str_eq(money_invoices_code(subject->world.invoices, invoice, INVOICES_FIELD_EIK), filter->supplier);
    }
    return view_list_contains_folded(invoices_lines_text(&subject->world, invoice, INVOICES_FIELD_SUPPLIER), filter->supplier);
}

static bool view_list_status_passes(const view_list_subject *subject, const view_list_filter *filter, uint32_t invoice) {
    uint8_t pay;
    if (filter->status == INVOICES_LIST_ALL) return true;
    if (filter->status == INVOICES_LIST_PROBLEMS) return money_invoices_problems(subject->world.invoices, invoice) != 0;
    pay = invoices_lines_pay_state(&subject->world, invoice);
    if (filter->status == INVOICES_LIST_PAID) return pay == INVOICES_PAY_PAID;
    return pay == INVOICES_PAY_UNPAID || pay == INVOICES_PAY_REQUESTED;
}

bool view_list_matches(const view_list_subject *subject, const view_list_filter *filter, uint32_t invoice) {
    int32_t day = money_invoices_date(subject->world.invoices, invoice);
    if (filter->from_day != 0 && day < filter->from_day) return false;
    if (filter->to_day != 0 && day > filter->to_day) return false;
    return view_list_supplier_passes(subject, filter, invoice) && view_list_status_passes(subject, filter, invoice);
}
