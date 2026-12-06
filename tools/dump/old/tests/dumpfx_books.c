#include <string.h>

#include "lib/ds/textparts/textparts.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/bankbook/bankbook.h"
#include "systems/club/books/fiscal/fiscal.h"
#include "systems/club/books/monthend/monthend.h"
#include "systems/club/books/recon/recon.h"
#include "systems/club/invoices/invoices/invoices.h"
#include "tools/dump/old/tests/dumpfx.h"

static const char example_iban[] = "BG80BNBG96611020345678";

static void text_parts(uint16_t type, uint32_t owner, uint8_t field, const char *words) {
    textparts_part_t part;
    core_str_t text = {words, strlen(words)};
    for (size_t index = 0; index < textparts_count(text); index++) {
        memset(&part, 0, sizeof part);
        textparts_make(text, index, &part);
        club_id_from_u32(part.owner, owner);
        part.field = field;
        fx_fact(type, &part, sizeof part);
    }
}

void fx_invoice_file(uint32_t number, const char *path) {
    invoices_file_t payload;
    memset(&payload, 0, sizeof payload);
    payload.invoice = number;
    payload.size = 4096u + number;
    payload.seen_utc = FX_FIRST_NIGHT;
    payload.modified_utc = FX_FIRST_NIGHT - 600;
    memset(payload.checksum, 0x30 + (int)number, sizeof payload.checksum);
    payload.mime = INVOICES_MIME_PDF;
    payload.path_len = (uint8_t)strlen(path);
    fx_fact(INVOICES_FILE_ADDED, &payload, sizeof payload);
    text_parts(INVOICES_TEXT_SET, number, INVOICES_FIELD_PATH, path);
}

void fx_invoice_reading(uint32_t number, const char *supplier, const char *invoice_number) {
    invoices_reading_t payload;
    memset(&payload, 0, sizeof payload);
    payload.invoice = number;
    payload.issued_day = FX_FIRST_DAY - 3;
    payload.tax_day = FX_FIRST_DAY - 3;
    payload.due_day = FX_FIRST_DAY + 11;
    payload.net_cents = 10000;
    payload.vat_cents = 2000;
    payload.gross_cents = 12000;
    payload.currency = INVOICES_CURRENCY_EUR;
    payload.outcome = INVOICES_READ;
    payload.kind = INVOICES_KIND_INVOICE;
    payload.method = INVOICES_METHOD_BANK;
    payload.codes = 0x1A;
    payload.supplier_len = (uint8_t)strlen(supplier);
    payload.number_len = (uint8_t)strlen(invoice_number);
    memset(payload.confidence, 90, sizeof payload.confidence);
    fx_fact(INVOICES_READING_SET, &payload, sizeof payload);
    text_parts(INVOICES_TEXT_SET, number, INVOICES_FIELD_SUPPLIER, supplier);
    text_parts(INVOICES_TEXT_SET, number, INVOICES_FIELD_NUMBER, invoice_number);
    text_parts(INVOICES_TEXT_SET, number, INVOICES_FIELD_EIK, "100000001");
    text_parts(INVOICES_TEXT_SET, number, INVOICES_FIELD_IBAN, example_iban);
}

void fx_invoice_mark(uint32_t number, const char *note) {
    invoices_mark_t payload;
    memset(&payload, 0, sizeof payload);
    payload.invoice = number;
    payload.person = 3;
    payload.decided_utc = FX_FIRST_NIGHT + 100;
    payload.verdict = INVOICES_VERDICT_NOT_INVOICE;
    payload.note_len = (uint8_t)strlen(note);
    fx_fact(INVOICES_MARKED, &payload, sizeof payload);
    text_parts(INVOICES_TEXT_SET, number, INVOICES_FIELD_PERSON_NOTE, note);
}

void fx_invoice_payment(uint32_t number, uint32_t request) {
    invoices_payment_t payload;
    memset(&payload, 0, sizeof payload);
    payload.invoice = number;
    payload.reference = request;
    payload.person = 4;
    payload.paid_by = INVOICES_PAID_BY_REQUEST;
    payload.decided_utc = FX_FIRST_NIGHT + 200;
    fx_fact(INVOICES_PAYMENT_SET, &payload, sizeof payload);
}

void fx_invoice_rejected(uint32_t number) {
    invoices_rejected_t payload;
    memset(&payload, 0, sizeof payload);
    payload.invoice = number;
    payload.command = INVOICES_MARK;
    payload.reason = INVOICES_REJECT_UNKNOWN;
    fx_fact(INVOICES_REJECTED, &payload, sizeof payload);
}

void fx_book_account(uint8_t number, const char *label) {
    bankbook_account_t payload;
    memset(&payload, 0, sizeof payload);
    payload.account = number;
    payload.kind = BANKBOOK_ACCOUNT_BANK;
    payload.currency = 978;
    payload.opened_day = FX_FIRST_DAY - 300;
    payload.iban_len = (uint8_t)strlen(example_iban);
    memcpy(payload.iban, example_iban, strlen(example_iban));
    payload.label_len = (uint8_t)strlen(label);
    memcpy(payload.label, label, strlen(label));
    fx_fact(BANKBOOK_ACCOUNT_SET, &payload, sizeof payload);
}

void fx_book_statement(uint16_t number, uint8_t account, int64_t opening, int64_t closing) {
    bankbook_statement_t payload;
    memset(&payload, 0, sizeof payload);
    payload.statement = number;
    payload.account = account;
    payload.source = BANKBOOK_SOURCE_FILE;
    payload.from_day = FX_FIRST_DAY - 30;
    payload.to_day = FX_FIRST_DAY - 1;
    payload.file = 5;
    payload.opening_cents = opening;
    payload.closing_cents = closing;
    payload.n_lines = 2;
    memset(payload.checksum, 0x41, sizeof payload.checksum);
    fx_fact(BANKBOOK_STATEMENT_SET, &payload, sizeof payload);
}

void fx_book_line(uint32_t number, int64_t amount, const char *name, const char *reference) {
    bankbook_line_t payload;
    memset(&payload, 0, sizeof payload);
    payload.line = number;
    payload.statement = 1;
    payload.account = 1;
    payload.kind = BANKBOOK_KIND_TRANSFER_IN;
    payload.booked_day = FX_FIRST_DAY - 20;
    payload.value_day = FX_FIRST_DAY - 19;
    payload.amount_cents = amount;
    payload.balance_cents = 100000 + amount;
    memset(payload.bank_ref, 0x50 + (int)number, sizeof payload.bank_ref);
    payload.rows = 1;
    payload.seq = (uint16_t)number;
    payload.subtype = 3;
    payload.name_len = (uint8_t)strlen(name);
    payload.reference_len = (uint8_t)strlen(reference);
    fx_fact(BANKBOOK_LINE_SET, &payload, sizeof payload);
    text_parts(BANKBOOK_TEXT_SET, number, BANKBOOK_TEXT_NAME, name);
    text_parts(BANKBOOK_TEXT_SET, number, BANKBOOK_TEXT_REFERENCE, reference);
}

void fx_book_rejected(uint32_t number) {
    bankbook_rejected_t payload;
    memset(&payload, 0, sizeof payload);
    payload.id = number;
    payload.day = FX_FIRST_DAY;
    payload.command = BANKBOOK_PUT_LINE;
    payload.reason = BANKBOOK_REJECT_BAD_FIELD;
    fx_fact(BANKBOOK_REJECTED, &payload, sizeof payload);
}

static const char *next_note = "";

void fx_recon_next_note(const char *note) {
    next_note = note;
}

void fx_recon_member(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount) {
    const char *note = next_note;
    recon_member_t payload;
    memset(&payload, 0, sizeof payload);
    payload.match = match;
    payload.kind = kind;
    payload.ref = ref;
    payload.person = 3;
    payload.night = FX_FIRST_DAY - 10;
    payload.amount_cents = amount;
    payload.decided_utc = FX_FIRST_NIGHT;
    payload.note_len = (uint8_t)strlen(note);
    fx_fact(RECON_MEMBER_ADDED, &payload, sizeof payload);
    text_parts(RECON_TEXT_SET, match, RECON_TEXT_NOTE, note);
    next_note = "";
}

void fx_recon_reason(uint32_t match, uint8_t reason, int64_t amount) {
    recon_member_t payload;
    memset(&payload, 0, sizeof payload);
    payload.match = match;
    payload.kind = RECON_REASON;
    payload.reason = reason;
    payload.person = 3;
    payload.night = FX_FIRST_DAY - 10;
    payload.amount_cents = amount;
    payload.decided_utc = FX_FIRST_NIGHT;
    fx_fact(RECON_MEMBER_ADDED, &payload, sizeof payload);
}

void fx_recon_dissolve(uint32_t match, const char *reason) {
    recon_dissolve_t payload;
    memset(&payload, 0, sizeof payload);
    payload.match = match;
    payload.person = 4;
    payload.decided_utc = FX_FIRST_NIGHT + 50;
    payload.reason_len = (uint8_t)strlen(reason);
    fx_fact(RECON_DISSOLVED, &payload, sizeof payload);
    text_parts(RECON_TEXT_SET, match, RECON_TEXT_DISSOLVE, reason);
}

void fx_recon_rejected(uint32_t match) {
    recon_rejected_t payload;
    memset(&payload, 0, sizeof payload);
    payload.match = match;
    payload.command = RECON_ADD_MEMBER;
    payload.reason = RECON_REJECT_UNKNOWN;
    fx_fact(RECON_REJECTED, &payload, sizeof payload);
}

void fx_fiscal_device(uint8_t number, const char *serial) {
    fiscal_device_t payload;
    memset(&payload, 0, sizeof payload);
    payload.device = number;
    payload.register_kind = SALES_REG_BAR;
    payload.pos_register = 2;
    payload.from_day = FX_FIRST_DAY - 400;
    payload.vendor = FISCAL_VENDOR_DATECS;
    payload.mirror = FISCAL_MIRROR_POS;
    payload.serial_len = (uint8_t)strlen(serial);
    memcpy(payload.serial, serial, strlen(serial));
    payload.label_len = 3;
    memcpy(payload.label, "bar", 3);
    fx_fact(FISCAL_DEVICE_SET, &payload, sizeof payload);
}

void fx_fiscal_report(uint8_t device, uint8_t kind, int64_t cash, int64_t card) {
    fiscal_report_t payload;
    memset(&payload, 0, sizeof payload);
    payload.device = device;
    payload.kind = kind;
    payload.currency = 978;
    payload.month_day = FX_FIRST_MONTH;
    payload.source = FISCAL_SOURCE_PRINTED;
    payload.first_z = 10;
    payload.last_z = 40;
    payload.z_count = 31;
    payload.amounts[FISCAL_PAY_CASH] = cash;
    payload.amounts[FISCAL_PAY_CARD] = card;
    payload.amounts[FISCAL_PAY_TOTAL] = cash + card;
    if (kind == FISCAL_REPORT_VAT) payload.rates[FISCAL_GROUP_B] = FISCAL_RATE_STANDARD;
    fx_fact(FISCAL_REPORT_SET, &payload, sizeof payload);
}

void fx_fiscal_rejected(int32_t month) {
    fiscal_rejected_t payload;
    memset(&payload, 0, sizeof payload);
    payload.month_day = month;
    payload.command = FISCAL_PUT_REPORT;
    payload.reason = FISCAL_REJECT_BAD_DATE;
    fx_fact(FISCAL_REJECTED, &payload, sizeof payload);
}

void fx_monthend_mark(int32_t month, uint8_t item, uint8_t action, const char *note) {
    monthend_mark_t payload;
    memset(&payload, 0, sizeof payload);
    payload.month_day = month;
    payload.item = item;
    payload.action = action;
    payload.person = 3;
    payload.decided_utc = FX_FIRST_NIGHT;
    memcpy(payload.note, note, strlen(note));
    fx_fact(MONTHEND_MARKED, &payload, sizeof payload);
}

void fx_monthend_close(int32_t month, int64_t bank_net, int64_t cash_net) {
    monthend_close_t payload;
    memset(&payload, 0, sizeof payload);
    payload.month_day = month;
    payload.person = 4;
    payload.decided_utc = FX_FIRST_NIGHT + 900;
    payload.figures.bank_net_cents = bank_net;
    payload.figures.cash_net_cents = cash_net;
    payload.figures.receipts_cents = bank_net + cash_net;
    fx_fact(MONTHEND_CLOSED, &payload, sizeof payload);
}

void fx_monthend_class(const char *eik, uint8_t class_kind) {
    monthend_class_t payload;
    memset(&payload, 0, sizeof payload);
    memcpy(payload.eik, eik, strlen(eik));
    payload.class = class_kind;
    payload.person = 3;
    fx_fact(MONTHEND_CLASS_SET, &payload, sizeof payload);
}

void fx_monthend_rejected(int32_t month) {
    monthend_rejected_t payload;
    memset(&payload, 0, sizeof payload);
    payload.month_day = month;
    payload.command = MONTHEND_CLOSE;
    payload.reason = MONTHEND_REJECT_NOT_MARKED;
    fx_fact(MONTHEND_REJECTED, &payload, sizeof payload);
}
