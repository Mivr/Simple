#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/books/tests/books_build.h"
#include "tools/convert/books/tests/books_oldlog.h"

static uint8_t length_of(const char *text) {
    return text == NULL ? 0 : (uint8_t)strlen(text);
}

void build_text(const build_slot *slot, const char *text) {
    kit_text parts = {slot->type, slot->corr, slot->owner, slot->field, text, 255};
    if (text != NULL) (void)convert_books_kit_log_text(&parts);
}

void build_file(uint32_t corr, uint32_t invoice, const char *path, const char *drive) {
    old_invoices_file_t file;
    memset(&file, 0, sizeof file);
    file.invoice = invoice;
    file.size = 4096;
    file.seen_utc = BUILD_STAMP;
    file.modified_utc = BUILD_STAMP - 3600;
    memset(file.checksum, (int)invoice, sizeof file.checksum);
    file.mime = 1;
    file.path_len = length_of(path);
    file.drive_id_len = length_of(drive);
    convert_books_kit_log(OLD_INVOICES_FILE_ADDED, corr, &file, sizeof file);
    build_text(&(build_slot){OLD_INVOICES_TEXT_SET, corr, invoice, OLD_INVOICES_FIELD_PATH}, path);
    build_text(&(build_slot){OLD_INVOICES_TEXT_SET, corr, invoice, OLD_INVOICES_FIELD_DRIVE_ID}, drive);
}

static uint16_t codes_of(const build_texts *texts) {
    uint16_t codes = 0;
    if (texts->eik != NULL) codes |= 1u << (OLD_INVOICES_FIELD_EIK - 1u);
    if (texts->iban != NULL) codes |= 1u << (OLD_INVOICES_FIELD_IBAN - 1u);
    if (texts->bic != NULL) codes |= 1u << (OLD_INVOICES_FIELD_BIC - 1u);
    return codes;
}

old_invoices_reading_t build_reading_of(uint32_t invoice, const build_texts *texts) {
    old_invoices_reading_t reading;
    memset(&reading, 0, sizeof reading);
    reading.invoice = invoice;
    reading.issued_day = BUILD_DAY;
    reading.tax_day = BUILD_DAY + 1;
    reading.due_day = BUILD_DAY + 30;
    reading.net_cents = 10000;
    reading.vat_cents = 2000;
    reading.gross_cents = 12000;
    reading.currency = 978;
    reading.outcome = 2;
    reading.kind = 1;
    reading.method = 1;
    reading.codes = codes_of(texts);
    reading.supplier_len = length_of(texts->supplier);
    reading.number_len = length_of(texts->number);
    reading.vat_no_len = length_of(texts->vat_no);
    reading.note_len = length_of(texts->note);
    memset(reading.confidence, 90, sizeof reading.confidence);
    return reading;
}

static void send_texts(uint32_t corr, uint32_t invoice, const build_texts *texts) {
    build_text(&(build_slot){OLD_INVOICES_TEXT_SET, corr, invoice, OLD_INVOICES_FIELD_SUPPLIER}, texts->supplier);
    build_text(&(build_slot){OLD_INVOICES_TEXT_SET, corr, invoice, OLD_INVOICES_FIELD_NUMBER}, texts->number);
    build_text(&(build_slot){OLD_INVOICES_TEXT_SET, corr, invoice, OLD_INVOICES_FIELD_VAT_NO}, texts->vat_no);
    build_text(&(build_slot){OLD_INVOICES_TEXT_SET, corr, invoice, OLD_INVOICES_FIELD_READER_NOTE}, texts->note);
    build_text(&(build_slot){OLD_INVOICES_TEXT_SET, corr, invoice, OLD_INVOICES_FIELD_EIK}, texts->eik);
    build_text(&(build_slot){OLD_INVOICES_TEXT_SET, corr, invoice, OLD_INVOICES_FIELD_BIC}, texts->bic);
    build_text(&(build_slot){OLD_INVOICES_TEXT_SET, corr, invoice, OLD_INVOICES_FIELD_IBAN}, texts->iban);
}

void build_reading(uint32_t corr, uint32_t invoice, const build_texts *texts) {
    old_invoices_reading_t reading = build_reading_of(invoice, texts);
    convert_books_kit_log(OLD_INVOICES_READING_SET, corr, &reading, sizeof reading);
    send_texts(corr, invoice, texts);
}

void build_correction(uint32_t corr, uint32_t invoice, uint16_t fields, const build_texts *texts) {
    old_invoices_reading_t correction = build_reading_of(invoice, texts);
    correction.outcome = 0;
    correction.note_len = 0;
    correction.fields = fields;
    correction.person = BUILD_PERSON;
    correction.decided_utc = BUILD_STAMP + 90;
    memset(correction.confidence, 0, sizeof correction.confidence);
    convert_books_kit_log(OLD_INVOICES_CORRECTED, corr, &correction, sizeof correction);
    send_texts(corr, invoice, texts);
}

void build_mark(uint32_t corr, uint32_t invoice, const char *note) {
    old_invoices_mark_t mark;
    memset(&mark, 0, sizeof mark);
    mark.invoice = invoice;
    mark.person = BUILD_PERSON;
    mark.decided_utc = BUILD_STAMP + 120;
    mark.verdict = OLD_INVOICES_VERDICT_NOT_INVOICE;
    mark.note_len = length_of(note);
    convert_books_kit_log(OLD_INVOICES_MARKED, corr, &mark, sizeof mark);
    build_text(&(build_slot){OLD_INVOICES_TEXT_SET, corr, invoice, OLD_INVOICES_FIELD_PERSON_NOTE}, note);
}

void build_payment(uint32_t corr, uint32_t invoice, uint8_t paid_by, const char *note) {
    old_invoices_payment_t payment;
    memset(&payment, 0, sizeof payment);
    payment.invoice = invoice;
    payment.reference = paid_by == OLD_INVOICES_PAID_ELSEWHERE ? 0 : 5;
    payment.person = BUILD_PERSON;
    payment.paid_by = paid_by;
    payment.note_len = length_of(note);
    payment.decided_utc = BUILD_STAMP + 150;
    convert_books_kit_log(OLD_INVOICES_PAYMENT_SET, corr, &payment, sizeof payment);
    build_text(&(build_slot){OLD_INVOICES_TEXT_SET, corr, invoice, OLD_INVOICES_FIELD_PERSON_NOTE}, note);
}

void build_line(uint32_t corr, uint32_t line, const build_texts *texts) {
    old_bankbook_line_t record;
    memset(&record, 0, sizeof record);
    record.line = line;
    record.statement = 1;
    record.account = 1;
    record.kind = 3;
    record.rows = 1;
    record.seq = 1;
    record.booked_day = BUILD_DAY;
    record.value_day = BUILD_DAY;
    record.amount_cents = 12345;
    record.balance_cents = 54321;
    record.name_len = length_of(texts->supplier);
    record.reference_len = length_of(texts->number);
    record.party_account_len = length_of(texts->iban);
    convert_books_kit_log(OLD_BANKBOOK_LINE_SET, corr, &record, sizeof record);
    build_text(&(build_slot){OLD_BANKBOOK_TEXT_SET, corr, line, OLD_BANKBOOK_TEXT_NAME}, texts->supplier);
    build_text(&(build_slot){OLD_BANKBOOK_TEXT_SET, corr, line, OLD_BANKBOOK_TEXT_REFERENCE}, texts->number);
    build_text(&(build_slot){OLD_BANKBOOK_TEXT_SET, corr, line, OLD_BANKBOOK_TEXT_PARTY_ACCOUNT}, texts->iban);
}

void build_member(uint32_t corr, uint32_t match, const char *note) {
    old_recon_member_t member;
    memset(&member, 0, sizeof member);
    member.match = match;
    member.kind = note == NULL ? 1 : 5;
    member.reason = note == NULL ? 0 : 9;
    member.note_len = length_of(note);
    member.ref = note == NULL ? 1 : 0;
    member.person = BUILD_PERSON;
    member.night = BUILD_NIGHT;
    member.amount_cents = note == NULL ? 5000 : -5000;
    member.decided_utc = BUILD_STAMP + 200;
    convert_books_kit_log(OLD_RECON_MEMBER_ADDED, corr, &member, sizeof member);
}

void build_dissolve(uint32_t corr, uint32_t match, const char *reason) {
    old_recon_dissolve_t dissolve;
    memset(&dissolve, 0, sizeof dissolve);
    dissolve.match = match;
    dissolve.person = BUILD_PERSON;
    dissolve.decided_utc = BUILD_STAMP + 250;
    dissolve.reason_len = length_of(reason);
    convert_books_kit_log(OLD_RECON_DISSOLVED, corr, &dissolve, sizeof dissolve);
    build_text(&(build_slot){OLD_RECON_TEXT_SET, corr, match, OLD_RECON_TEXT_DISSOLVE}, reason);
}

void build_base(void) {
    old_bankbook_account_t account;
    old_bankbook_statement_t statement;
    memset(&account, 0, sizeof account);
    account.account = 1;
    account.kind = 1;
    account.currency = 978;
    account.opened_day = BUILD_DAY;
    account.iban_len = 4;
    account.label_len = 3;
    memcpy(account.iban, "XX00", 4);
    memcpy(account.label, "lbl", 3);
    convert_books_kit_log(OLD_BANKBOOK_ACCOUNT_SET, 0, &account, sizeof account);
    memset(&statement, 0, sizeof statement);
    statement.statement = 1;
    statement.account = 1;
    statement.source = 1;
    statement.from_day = BUILD_DAY;
    statement.to_day = BUILD_DAY + 30;
    convert_books_kit_log(OLD_BANKBOOK_STATEMENT_SET, 0, &statement, sizeof statement);
}
