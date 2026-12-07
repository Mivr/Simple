#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/shared/money_invoices/money_invoices.h"
#include "tools/convert/books/tests/books_digest.h"
#include "tools/convert/books/tests/books_invoices_view.h"
#include "tools/convert/books/tests/books_kit.h"

static money_invoices_state fresh;

static const uint8_t TEXT_FIELDS[VIEW_FIELDS] = {INVOICES_FIELD_SUPPLIER, INVOICES_FIELD_EIK, INVOICES_FIELD_VAT_NO,
                                                 INVOICES_FIELD_IBAN, INVOICES_FIELD_BIC, INVOICES_FIELD_NUMBER,
                                                 INVOICES_FIELD_PATH, INVOICES_FIELD_READER_NOTE};

static void fold_record(const kit_record *record) {
    const ev_module *module = &money_invoices_module;
    for (uint16_t place = 0; place < module->selector_count; place++) {
        const ev_selector *selector = &module->selectors[place];
        for (uint16_t fold = 0; fold < selector->fold_count; fold++) {
            if (selector->folds[fold].kind != record->head.kind) continue;
            selector->folds[fold].fold((unsigned char *)&fresh + selector->offset, &record->head, record->copy);
        }
    }
}

void new_invoices_load(int count) {
    memset(&fresh, 0, sizeof fresh);
    for (int index = 0; index < count; index++) fold_record(&convert_books_kit_records[index]);
}

static uint64_t hashed(core_str_t text) {
    digest_state state;
    digest_begin(&state);
    digest_text(&state, text.ptr, text.len);
    return state.value;
}

void new_invoices_view_of(uint32_t invoice, invoices_view *view) {
    const money_invoices_slice *now = &fresh.invoices;
    memset(view, 0, sizeof *view);
    view->exists = money_invoices_exists(now, invoice);
    view->state = money_invoices_state_of(now, invoice);
    view->gross = money_invoices_gross_cents(now, invoice);
    view->date = money_invoices_date(now, invoice);
    view->due = money_invoices_due_day(now, invoice);
    view->found = money_invoices_found_day(now, invoice);
    view->twin = money_invoices_twin(now, invoice);
    view->check = money_invoices_check_fields(now, invoice);
    view->problems = money_invoices_problems(now, invoice);
    view->iban = hashed(money_invoices_iban_of(now, invoice));
    for (uint32_t field = 0; field < VIEW_FIELDS; field++) view->texts[field] = hashed(money_invoices_text_of(now, invoice, TEXT_FIELDS[field]));
}
