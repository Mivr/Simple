#include <string.h>

#include "tools/convert/books/old/old_books.h"
#include "tools/convert/books/old/old_invoices.h"
#include "tools/dump/new/fixture/dumpfixture.h"

enum {
    MIME_PDF = 1,
    EURO = 978,
    READ = 2,
    KIND_INVOICE = 1,
    METHOD_BANK = 1,
    CODES = 0x1A,
    CONFIDENCE = 90,
    PAID_BY_REQUEST = 1,
    INVOICES_MARK = 0x0E04,
    INVOICES_UNKNOWN = 4,
    ACCOUNT_BANK = 1,
    SOURCE_FILE = 1,
    TRANSFER_IN = 3,
    BOOKS_BAD_FIELD = 1,
    RECORDER = 3,
    DECIDER = 4,
    STATEMENT_FILE = 5,
    CHECKSUM_BYTE = 0x41,
    SUBTYPE = 3
};

static const char example_iban[] = "BG80BNBG96611020345678";

static void invoice_file(uint32_t number, const char *path) {
    old_invoices_file_t payload;
    memset(&payload, 0, sizeof payload);
    payload.invoice = number;
    payload.size = 4096u + number;
    payload.seen_utc = FIXTURE_FIRST_TIME;
    payload.modified_utc = FIXTURE_FIRST_TIME - 600;
    memset(payload.checksum, 0x30 + (int)number, sizeof payload.checksum);
    payload.mime = MIME_PDF;
    payload.path_len = (uint8_t)strlen(path);
    fixture_fact(OLD_INVOICES_FILE_ADDED, &payload, sizeof payload);
    fixture_parts(OLD_INVOICES_TEXT_SET, number, OLD_INVOICES_FIELD_PATH, path);
}

static void reading_amounts(old_invoices_reading_t *payload, uint32_t number) {
    memset(payload, 0, sizeof *payload);
    payload->invoice = number;
    payload->issued_day = FIXTURE_FIRST_DAY - 3;
    payload->tax_day = FIXTURE_FIRST_DAY - 3;
    payload->due_day = FIXTURE_FIRST_DAY + 11;
    payload->net_cents = 10000;
    payload->vat_cents = 2000;
    payload->gross_cents = 12000;
    payload->currency = EURO;
}

static void reading_texts(uint32_t number, const char *supplier, const char *invoice_number) {
    old_invoices_reading_t payload;
    reading_amounts(&payload, number);
    payload.outcome = READ;
    payload.kind = KIND_INVOICE;
    payload.method = METHOD_BANK;
    payload.codes = CODES;
    payload.supplier_len = (uint8_t)strlen(supplier);
    payload.number_len = (uint8_t)strlen(invoice_number);
    memset(payload.confidence, CONFIDENCE, sizeof payload.confidence);
    fixture_fact(OLD_INVOICES_READING_SET, &payload, sizeof payload);
    fixture_parts(OLD_INVOICES_TEXT_SET, number, OLD_INVOICES_FIELD_SUPPLIER, supplier);
    fixture_parts(OLD_INVOICES_TEXT_SET, number, OLD_INVOICES_FIELD_NUMBER, invoice_number);
    fixture_parts(OLD_INVOICES_TEXT_SET, number, OLD_INVOICES_FIELD_EIK, "100000001");
    fixture_parts(OLD_INVOICES_TEXT_SET, number, OLD_INVOICES_FIELD_BIC, "BNBGBGSD");
}

static void invoice_reading(uint32_t number, const char *supplier, const char *invoice_number) {
    reading_texts(number, supplier, invoice_number);
    fixture_parts(OLD_INVOICES_TEXT_SET, number, OLD_INVOICES_FIELD_IBAN, example_iban);
}

static void invoice_mark(uint32_t number, const char *note) {
    old_invoices_mark_t payload;
    memset(&payload, 0, sizeof payload);
    payload.invoice = number;
    payload.person = RECORDER;
    payload.decided_utc = FIXTURE_FIRST_TIME + 100;
    payload.verdict = OLD_INVOICES_VERDICT_NOT_INVOICE;
    payload.note_len = (uint8_t)strlen(note);
    fixture_fact(OLD_INVOICES_MARKED, &payload, sizeof payload);
    fixture_parts(OLD_INVOICES_TEXT_SET, number, OLD_INVOICES_FIELD_PERSON_NOTE, note);
}

static void invoice_payment(uint32_t number, uint32_t request) {
    old_invoices_payment_t payload;
    memset(&payload, 0, sizeof payload);
    payload.invoice = number;
    payload.reference = request;
    payload.person = DECIDER;
    payload.paid_by = PAID_BY_REQUEST;
    payload.decided_utc = FIXTURE_FIRST_TIME + 200;
    fixture_fact(OLD_INVOICES_PAYMENT_SET, &payload, sizeof payload);
}

void fixture_invoices(void) {
    old_invoices_rejected_t rejected;
    invoice_file(1, "/inbox/a.pdf");
    invoice_reading(1, "Supplier One", "INV-1");
    invoice_file(2, "/inbox/b.pdf");
    invoice_mark(2, "not an invoice");
    invoice_payment(1, 1);
    invoice_file(3, "/inbox/c.pdf");
    fixture_cut_money_texts(true);
    invoice_reading(3, "Supplier Three with a long registered name that runs past one part of text", "INV-3");
    fixture_cut_money_texts(false);
    invoice_file(4, "/inbox/d.pdf");
    reading_texts(4, "Supplier Four", "INV-4");
    memset(&rejected, 0, sizeof rejected);
    rejected.invoice = 7;
    rejected.command = INVOICES_MARK;
    rejected.reason = INVOICES_UNKNOWN;
    fixture_fact(OLD_INVOICES_REJECTED, &rejected, sizeof rejected);
}

static void account(uint8_t number, const char *label) {
    old_bankbook_account_t payload;
    memset(&payload, 0, sizeof payload);
    payload.account = number;
    payload.kind = ACCOUNT_BANK;
    payload.currency = EURO;
    payload.opened_day = FIXTURE_FIRST_DAY - 300;
    payload.iban_len = (uint8_t)strlen(example_iban);
    memcpy(payload.iban, example_iban, strlen(example_iban));
    payload.label_len = (uint8_t)strlen(label);
    memcpy(payload.label, label, strlen(label));
    fixture_fact(OLD_BANKBOOK_ACCOUNT_SET, &payload, sizeof payload);
}

static void statement(uint16_t number, uint8_t owner, int64_t opening, int64_t closing) {
    old_bankbook_statement_t payload;
    memset(&payload, 0, sizeof payload);
    payload.statement = number;
    payload.account = owner;
    payload.source = SOURCE_FILE;
    payload.from_day = FIXTURE_FIRST_DAY - 30;
    payload.to_day = FIXTURE_FIRST_DAY - 1;
    payload.file = STATEMENT_FILE;
    payload.opening_cents = opening;
    payload.closing_cents = closing;
    payload.n_lines = 2;
    memset(payload.checksum, CHECKSUM_BYTE, sizeof payload.checksum);
    fixture_fact(OLD_BANKBOOK_STATEMENT_SET, &payload, sizeof payload);
}

static void line_payload(old_bankbook_line_t *payload, uint32_t number, int64_t amount) {
    memset(payload, 0, sizeof *payload);
    payload->line = number;
    payload->statement = 1;
    payload->account = 1;
    payload->kind = TRANSFER_IN;
    payload->booked_day = FIXTURE_FIRST_DAY - 20;
    payload->value_day = FIXTURE_FIRST_DAY - 19;
    payload->amount_cents = amount;
    payload->balance_cents = 100000 + amount;
    memset(payload->bank_ref, 0x50 + (int)number, sizeof payload->bank_ref);
    payload->rows = 1;
    payload->seq = (uint16_t)number;
    payload->subtype = SUBTYPE;
}

static void line(uint32_t number, int64_t amount, const char *name, const char *reference) {
    old_bankbook_line_t payload;
    line_payload(&payload, number, amount);
    payload.name_len = (uint8_t)strlen(name);
    payload.reference_len = (uint8_t)strlen(reference);
    fixture_fact(OLD_BANKBOOK_LINE_SET, &payload, sizeof payload);
    fixture_parts(OLD_BANKBOOK_TEXT_SET, number, OLD_BANKBOOK_TEXT_NAME, name);
    fixture_parts(OLD_BANKBOOK_TEXT_SET, number, OLD_BANKBOOK_TEXT_REFERENCE, reference);
}

static void book_rejected(uint32_t number) {
    old_bankbook_rejected_t payload;
    memset(&payload, 0, sizeof payload);
    payload.subject = number;
    payload.day = FIXTURE_FIRST_DAY;
    payload.command = OLD_BANKBOOK_PUT_LINE;
    payload.reason = BOOKS_BAD_FIELD;
    fixture_fact(OLD_BANKBOOK_REJECTED, &payload, sizeof payload);
}

void fixture_books(void) {
    account(1, "main");
    statement(1, 1, 100000, 130000);
    line(1, 20000, "Payer One", "Ref one");
    line(2, 10000, "Payer Two", "Ref two");
    fixture_cut_money_texts(true);
    line(3, 500, "Payer Three, a name long enough to need a second part that is never sent", "Ref three");
    fixture_cut_money_texts(false);
    book_rejected(3);
}
