#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/club/invoices/invoices/invoices.h"
#include "tools/convert/books/old/old_invoices.h"
#include "tools/convert/books/tests/books_digest.h"
#include "tools/convert/books/tests/books_invoices_view.h"

enum { LOG_HEADER = 32, RECORD_BYTES = 104, PAYLOAD_AT = 24, FIRST_FACT = 0x0E40 };

static invoices_slice_t slice;
static invoices_texts_t texts;

static const uint8_t TEXT_FIELDS[VIEW_FIELDS] = {OLD_INVOICES_FIELD_SUPPLIER, OLD_INVOICES_FIELD_EIK,
                                                 OLD_INVOICES_FIELD_VAT_NO, OLD_INVOICES_FIELD_IBAN,
                                                 OLD_INVOICES_FIELD_BIC, OLD_INVOICES_FIELD_NUMBER,
                                                 OLD_INVOICES_FIELD_PATH, OLD_INVOICES_FIELD_READER_NOTE};

static void apply(const unsigned char *record) {
    uint16_t type = (uint16_t)(record[0] | (record[1] << 8));
    for (size_t row = 0; row < invoices_n_types; row++) {
        ev_t event;
        if (invoices_types[row].id != type || type < FIRST_FACT) continue;
        memset(&event, 0, sizeof event);
        if (!ev_put(&event, &invoices_types[row], record + PAYLOAD_AT, invoices_types[row].payload)) continue;
        invoices_fold(&slice, &event);
        invoices_texts_fold(&texts, &event);
    }
}

void old_invoices_load(const unsigned char *log, uint64_t size) {
    memset(&slice, 0, sizeof slice);
    memset(&texts, 0, sizeof texts);
    for (uint64_t place = LOG_HEADER; place + RECORD_BYTES <= size; place += RECORD_BYTES) apply(log + place);
}

static uint64_t hashed(core_str_t text) {
    digest_state state;
    digest_begin(&state);
    digest_text(&state, text.ptr, text.len);
    return state.value;
}

void old_invoices_view_of(uint32_t invoice, invoices_view *view) {
    memset(view, 0, sizeof *view);
    view->exists = invoices_exists(&slice, invoice);
    view->state = invoices_state(&slice, invoice);
    view->gross = invoices_gross_cents(&slice, invoice);
    view->date = invoices_date(&slice, invoice);
    view->due = invoices_due_day(&slice, invoice);
    view->found = invoices_found_day(&slice, invoice);
    view->twin = invoices_twin(&slice, &texts, invoice);
    view->check = invoices_check_fields(&slice, &texts, invoice);
    view->problems = invoices_problems(&slice, &texts, invoice);
    view->iban = hashed(invoices_iban(&slice, invoice));
    for (uint32_t field = 0; field < VIEW_FIELDS; field++) view->texts[field] = hashed(invoices_text(&texts, invoice, TEXT_FIELDS[field]));
}
