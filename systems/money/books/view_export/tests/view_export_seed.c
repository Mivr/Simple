#include <stddef.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_export/tests/view_export_bench.h"

enum { MICROSECONDS = 1000000, COPY_BYTES = 4096, RECEIPT_AT_S = 39600, OPENED = 10957 };

static size_t length_of(const char *text) {
    return text == NULL ? 0u : strlen(text);
}

static size_t bounded(const char *text, size_t cap) {
    size_t length = length_of(text);
    return length < cap ? length : cap;
}

uint8_t export_account(const char *label, uint16_t currency, const char *iban) {
    bankbook_book *book = export_book();
    books_bankbook_account_set *held = &book->accounts[book->n_accounts];
    memset(held, 0, sizeof *held);
    held->account = (uint8_t)(book->n_accounts + 1u);
    held->currency = currency;
    held->opened_day = OPENED;
    held->label_len = (uint8_t)length_of(label);
    held->iban_len = (uint8_t)length_of(iban);
    if (label != NULL) memcpy(held->label, label, held->label_len);
    if (iban != NULL) memcpy(held->iban, iban, held->iban_len);
    book->n_accounts++;
    return held->account;
}

uint16_t export_statement(uint8_t account, const char *until, int64_t closing_cents, uint32_t file) {
    bankbook_book *book = export_book();
    books_bankbook_statement_set *held = &book->statements[book->n_statements];
    memset(held, 0, sizeof *held);
    held->statement = (uint16_t)(book->n_statements + 1u);
    held->account = account;
    held->source = BOOKS_STATEMENT_TYPED;
    held->to_day = export_day(until);
    held->from_day = eutime_month_first(held->to_day);
    held->closing_cents = closing_cents;
    held->file = file;
    book->n_statements++;
    return held->statement;
}

static uint8_t put_pool(bankbook_book *book, bankbook_line *record, uint8_t field, const char *text) {
    size_t length = length_of(text);
    record->text_at[field - 1u] = book->pool_used;
    if (length > 0u) memcpy(book->pool + book->pool_used, text, length);
    book->pool_used += (uint32_t)length;
    return (uint8_t)length;
}

uint32_t export_line(const export_line_seed *seed) {
    bankbook_book *book = export_book();
    bankbook_line *record = &book->lines[book->n_lines];
    books_bankbook_line_set *held = &record->line;
    memset(record, 0, sizeof *record);
    held->line = book->n_lines + 1u;
    held->account = seed->account;
    held->kind = seed->kind;
    held->rows = seed->rows;
    held->booked_day = export_day(seed->booked);
    held->value_day = export_day(seed->value);
    held->amount_cents = seed->amount_cents;
    held->balance_cents = seed->balance_cents;
    held->name_len = put_pool(book, record, BOOKS_TEXT_NAME, seed->name);
    held->reference_len = put_pool(book, record, BOOKS_TEXT_REFERENCE, seed->reference);
    held->party_account_len = put_pool(book, record, BOOKS_TEXT_PARTY_ACCOUNT, seed->party);
    if (seed->ref != NULL) (void)bankbook_ref_from_text(core_str_from_cstr(seed->ref), held->bank_ref);
    book->n_lines++;
    return held->line;
}

void export_allocate(uint32_t line, int64_t euro_cents) {
    export_matches()->line_allocated[line - 1u] = euro_cents;
}

uint8_t export_device(const export_device_seed *seed) {
    fiscal_book *book = export_fiscal();
    books_fiscal_device_set *held = &book->devices[book->n_devices];
    memset(held, 0, sizeof *held);
    held->device = (uint8_t)(book->n_devices + 1u);
    held->vendor = seed->vendor;
    held->register_kind = seed->register_kind;
    held->mirror = seed->mirror;
    held->pos_register = seed->pos_register;
    held->from_day = export_day(seed->from);
    held->label_len = (uint8_t)length_of(seed->label);
    held->serial_len = (uint8_t)length_of(seed->serial);
    if (seed->label != NULL) memcpy(held->label, seed->label, held->label_len);
    if (seed->serial != NULL) memcpy(held->serial, seed->serial, held->serial_len);
    book->n_devices++;
    return held->device;
}

void export_report(const books_fiscal_report_set *report) {
    fiscal_book *book = export_fiscal();
    book->reports[book->n_reports++] = *report;
}

uint32_t export_entry(const export_entry_seed *seed) {
    money_ledger_shared_ledger *ledger = export_ledger();
    money_ledger_shared_record *held = &ledger->entries[ledger->n_entries];
    money_ledger_shared_text *text = &ledger->entry_text[ledger->n_entries];
    size_t length = length_of(seed->counterparty);
    memset(held, 0, sizeof *held);
    held->night = export_day(seed->night);
    held->amount_cents = seed->amount_cents;
    held->direction = seed->direction;
    held->kind = seed->kind;
    held->category = seed->category;
    held->flags = seed->flags;
    *text = (money_ledger_shared_text){.offset = ledger->pool_used, .counterparty_len = (uint8_t)length,
                                       .state = LEDGER_SHARED_TEXT_STORED};
    if (length > 0u) memcpy(ledger->pool + ledger->pool_used, seed->counterparty, length);
    ledger->pool_used += (uint32_t)length;
    return ++ledger->n_entries;
}

uint32_t export_count(const char *night, int32_t counted_cents, int64_t book_cents) {
    money_ledger_shared_ledger *ledger = export_ledger();
    money_ledger_shared_count *held = &ledger->counts[ledger->n_counts];
    memset(held, 0, sizeof *held);
    held->count = ledger->n_counts + 1u;
    held->night = export_day(night);
    held->counted_cents = counted_cents;
    held->book_cents = book_cents;
    return ++ledger->n_counts;
}

static void put_invoice_text(money_invoices_slice *slice, money_invoices_record *record, uint8_t slot, const char *text) {
    size_t length = length_of(text);
    record->text[slot] = (money_invoices_text){.offset = slice->text_used, .length = (uint16_t)length,
                                               .capacity = (uint16_t)length};
    if (length > 0u) memcpy(slice->pool + slice->text_used, text, length);
    slice->text_used += (uint32_t)length;
}

static void put_invoice_texts(money_invoices_slice *slice, money_invoices_record *record, const export_invoice_seed *seed) {
    put_invoice_text(slice, record, MONEY_INVOICES_SLOT_SUPPLIER, seed->supplier);
    put_invoice_text(slice, record, MONEY_INVOICES_SLOT_VAT_NO, seed->vat_no);
    put_invoice_text(slice, record, MONEY_INVOICES_SLOT_NUMBER, seed->number);
    put_invoice_text(slice, record, MONEY_INVOICES_SLOT_PATH, seed->path);
    put_invoice_text(slice, record, MONEY_INVOICES_SLOT_DRIVE_ID, seed->drive_id);
    if (seed->eik != NULL) memcpy(record->eik, seed->eik, bounded(seed->eik, sizeof record->eik));
}

uint32_t export_invoice(const export_invoice_seed *seed) {
    money_invoices_slice *slice = export_invoices();
    money_invoices_record *record = &slice->records[slice->n_records];
    memset(record, 0, sizeof *record);
    record->verdict = MONEY_INVOICES_VERDICT_INVOICE;
    record->issued_day = export_day(seed->issued);
    record->tax_day = export_day(seed->tax);
    record->due_day = export_day(seed->due);
    record->net_cents = seed->net_cents;
    record->vat_cents = seed->vat_cents;
    record->gross_cents = seed->gross_cents;
    record->currency = seed->currency;
    record->kind = seed->kind;
    record->mime = seed->mime;
    record->paid_by = seed->paid_by;
    record->paid_ref = seed->paid_ref;
    put_invoice_texts(slice, record, seed);
    return ++slice->n_records;
}

uint32_t export_match(const char *month, uint16_t flags) {
    recon_matches *matches = export_matches();
    recon_match *held = &matches->matches[matches->n_matches];
    memset(held, 0, sizeof *held);
    held->month_day = export_day(month);
    held->flags = flags;
    return ++matches->n_matches;
}

void export_member(uint32_t match, const recon_member *given) {
    recon_matches *matches = export_matches();
    recon_member *member = &matches->members[matches->n_members];
    recon_match *owner = &matches->matches[match - 1u];
    *member = *given;
    member->match = match;
    member->next = 0;
    matches->n_members++;
    if (owner->first == 0) owner->first = matches->n_members;
    if (owner->last != 0) matches->members[owner->last - 1u].next = matches->n_members;
    owner->last = matches->n_members;
    owner->n_members++;
}

void export_note(uint32_t match, const char *note) {
    recon_matches *matches = export_matches();
    size_t length = length_of(note);
    matches->texts[match - 1u][BOOKS_RECON_TEXT_NOTE - 1u] =
        (recon_text_ref){.start = matches->pool_used, .length = (uint8_t)length, .state = RECON_TEXT_STORED};
    memcpy(matches->pool + matches->pool_used, note, length);
    matches->pool_used += (uint32_t)length;
}

void export_person(uint32_t number, const char *name) {
    money_venue_people *people = &export_venue()->people;
    money_venue_person *held = &people->person[number - 1u];
    memset(held, 0, sizeof *held);
    held->number = number;
    held->active = 1;
    memcpy(held->name, name, strlen(name));
    if (people->n_people < number) people->n_people = number;
}

void export_waive(const char *month, const monthend_mark_row *mark) {
    monthend_months *months = export_months();
    monthend_mark_row *held = &months->marks[months->n_marks++];
    *held = *mark;
    held->month_day = export_day(month);
    held->action = BOOKS_MARK_WAIVE;
}

void export_closed(const char *month, int64_t closed_utc, const books_month_figures *figures) {
    monthend_months *months = export_months();
    monthend_month_row *held = &months->months[months->n_months++];
    memset(held, 0, sizeof *held);
    held->month_day = export_day(month);
    held->state = MONTHEND_STATE_CLOSED;
    held->closes = 1;
    held->closed_by = EXPORT_PERSON;
    held->closed_utc = closed_utc;
    if (figures != NULL) held->figures = *figures;
}

void export_class(const char *eik, uint8_t class_kind) {
    monthend_months *months = export_months();
    monthend_class_row *held = &months->classes[months->n_classes++];
    memset(held, 0, sizeof *held);
    memcpy(held->eik, eik, bounded(eik, sizeof held->eik));
    held->supplier_class = class_kind;
}

static bool fold_sales(uint16_t kind, const void *payload, uint32_t length) {
    static _Alignas(8) unsigned char copy[COPY_BYTES];
    static uint64_t seq = 1;
    const ev_selector *selector = &money_sales_shared_module.selectors[0];
    ev_head head = {.len = length, .kind = kind, .seq = seq++, .time_us = (int64_t)1796112000 * MICROSECONDS};
    if (length > sizeof copy) return false;
    memcpy(copy, payload, length);
    for (uint16_t fold = 0; fold < selector->fold_count; fold++) {
        if (selector->folds[fold].kind != kind || length < selector->folds[fold].least) continue;
        selector->folds[fold].fold((unsigned char *)export_sales() + selector->offset, &head, copy);
        return true;
    }
    return false;
}

bool export_receipt(const char *night, uint8_t reg, int32_t cash_cents, int32_t card_cents) {
    money_sales_receipt receipt;
    const money_sales_shared_sales *sales = export_sales();
    memset(&receipt, 0, sizeof receipt);
    receipt.receipt = sales->kept_next + sales->n_kept + 1u;
    receipt.night = export_day(night);
    receipt.complete_utc = eutime_night_start_utc(receipt.night, VIEW_EXPORT_UTC_OFFSET_S) + RECEIPT_AT_S;
    receipt.cash_cents = cash_cents;
    receipt.card_cents = card_cents;
    receipt.reg = reg;
    receipt.status = MONEY_RECEIPT_COMPLETE;
    receipt.kind = MONEY_RECEIPT_SALE;
    if (!fold_sales(MONEY_SALES_RECEIPT_SET, &receipt, sizeof receipt)) return false;
    return money_sales_shared_receipt(sales, receipt.receipt) != NULL;
}
