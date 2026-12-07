#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "tools/convert/books/old/old_books.h"
#include "tools/convert/books/old/old_invoices.h"
#include "tools/convert/books/tests/books_fuzz_checks.h"
#include "tools/convert/books/tests/books_fuzz_gen.h"
#include "tools/convert/books/tests/books_kit.h"

enum { FULL_ONE_IN = 8 };

static const char POOL_SUFFIX[] = "_pool_bytes";

void convert_books_fuzz_require(bool holds) {
    if (!holds) abort();
}

bool convert_books_fuzz_full_path(const uint8_t *data, size_t size) {
    uint32_t hash = 2166136261u;
    for (size_t index = 0; index < size; index++) hash = (hash ^ data[index]) * 16777619u;
    return (hash >> 13) % FULL_ONE_IN == 0;
}

bool fuzz_preset(const uint8_t *data, size_t size) {
    uint32_t room;
    uint8_t choice;
    if (size % FUZZ_CHUNK < 2) return false;
    choice = data[size - 1u] % 4u;
    room = (uint32_t)data[size - 2u] * 4u;
    if (choice == 1u) kit_books.invoices.invoices.text_used = MONEY_INVOICES_POOL_BYTES - room;
    if (choice == 2u) kit_books.bankbook.book.pool_used = BANKBOOK_POOL_BYTES - room;
    if (choice == 3u) kit_books.recon.matches.pool_used = RECON_POOL_BYTES - room;
    return choice != 0u;
}

static bool expected(convert_rc result) {
    return result == CONVERT_OK || result == CONVERT_MAPPING || result == CONVERT_UNMAPPED || result == CONVERT_RANGE ||
           result == CONVERT_LAYOUT || result == CONVERT_TIME;
}

static bool pool_stop(const convert_report *report) {
    size_t length = report->field == NULL ? 0 : strlen(report->field);
    if (length < sizeof POOL_SUFFIX - 1u) return false;
    if (strcmp(report->field + length - (sizeof POOL_SUFFIX - 1u), POOL_SUFFIX) != 0) return false;
    return report->in_tail;
}

void convert_books_fuzz_check_result(convert_rc result, const convert_report *report, bool preset) {
    convert_books_fuzz_require(expected(result));
    if (result == CONVERT_MAPPING && report->field != NULL && pool_stop(report)) convert_books_fuzz_require(preset);
    if (fuzz_generated.raw_used) return;
    if (fuzz_generated.must_stop) {
        convert_books_fuzz_require(result == CONVERT_MAPPING);
        return;
    }
    convert_books_fuzz_require(result == CONVERT_OK || (result == CONVERT_MAPPING && pool_stop(report) && preset));
}

static bool letters(const unsigned char *bytes, uint32_t length, uint32_t owner, uint32_t field) {
    for (uint32_t index = 0; index < length; index++) {
        if (bytes[index] != (unsigned char)fuzz_letter(owner, field, index)) return false;
    }
    return true;
}

static bool code_letters(const char *code, uint32_t length, uint32_t owner, uint32_t field) {
    for (uint32_t index = 0; index < length; index++) {
        if (code[index] != fuzz_code_letter(owner, field, index)) return false;
    }
    return true;
}

static void bits(fuzz_seen *seen, uint8_t missing) {
    for (uint32_t bit = 0; bit < 8u; bit++) seen->missing_bits += (missing >> bit) & 1u;
}

typedef struct text_key {
    uint32_t owner;
    uint32_t field;
} text_key;

static void part(fuzz_seen *seen, const unsigned char **tail, uint32_t length, text_key key) {
    convert_books_fuzz_require(letters(*tail, length, key.owner, key.field));
    *tail += length;
    seen->text_bytes += length;
}

static void reading(const kit_record *record, fuzz_seen *seen) {
    invoices_reading_set event;
    const unsigned char *tail = record->copy + sizeof event;
    memcpy(&event, record->copy, sizeof event);
    convert_books_fuzz_require(record->bytes == sizeof event + event.supplier_len + event.number_len + event.vat_no_len + event.note_len);
    part(seen, &tail, event.supplier_len, (text_key){event.invoice, OLD_INVOICES_FIELD_SUPPLIER});
    part(seen, &tail, event.number_len, (text_key){event.invoice, OLD_INVOICES_FIELD_NUMBER});
    part(seen, &tail, event.vat_no_len, (text_key){event.invoice, OLD_INVOICES_FIELD_VAT_NO});
    part(seen, &tail, event.note_len, (text_key){event.invoice, OLD_INVOICES_FIELD_READER_NOTE});
    convert_books_fuzz_require(code_letters(event.eik, event.eik_len, event.invoice, OLD_INVOICES_FIELD_EIK));
    convert_books_fuzz_require(code_letters(event.bic, event.bic_len, event.invoice, OLD_INVOICES_FIELD_BIC));
    bits(seen, event.text_missing);
    seen->amounts += (uint64_t)(int64_t)event.net_cents + (uint64_t)(int64_t)event.vat_cents + (uint64_t)(int64_t)event.gross_cents;
}

static void file(const kit_record *record, fuzz_seen *seen) {
    invoices_file_added event;
    const unsigned char *tail = record->copy + sizeof event;
    memcpy(&event, record->copy, sizeof event);
    convert_books_fuzz_require(record->bytes == sizeof event + event.path_len + event.drive_id_len);
    part(seen, &tail, event.path_len, (text_key){event.invoice, OLD_INVOICES_FIELD_PATH});
    part(seen, &tail, event.drive_id_len, (text_key){event.invoice, OLD_INVOICES_FIELD_DRIVE_ID});
    bits(seen, event.text_missing);
}

static void mark(const kit_record *record, fuzz_seen *seen) {
    invoices_marked event;
    const unsigned char *tail = record->copy + sizeof event;
    memcpy(&event, record->copy, sizeof event);
    convert_books_fuzz_require(record->bytes == sizeof event + event.note_len);
    part(seen, &tail, event.note_len, (text_key){event.invoice, OLD_INVOICES_FIELD_PERSON_NOTE});
    bits(seen, event.text_missing);
}

static void line(const kit_record *record, fuzz_seen *seen) {
    books_bankbook_line_set event;
    const unsigned char *tail = record->copy + sizeof event;
    memcpy(&event, record->copy, sizeof event);
    convert_books_fuzz_require(record->bytes == sizeof event + event.name_len + event.reference_len + event.party_account_len);
    part(seen, &tail, event.name_len, (text_key){event.line, OLD_BANKBOOK_TEXT_NAME});
    part(seen, &tail, event.reference_len, (text_key){event.line, OLD_BANKBOOK_TEXT_REFERENCE});
    part(seen, &tail, event.party_account_len, (text_key){event.line, OLD_BANKBOOK_TEXT_PARTY_ACCOUNT});
    bits(seen, event.text_missing);
    seen->amounts += (uint64_t)event.amount_cents + (uint64_t)event.balance_cents;
}

static void member(const kit_record *record, fuzz_seen *seen) {
    books_recon_member_added event;
    const unsigned char *tail = record->copy + sizeof event;
    memcpy(&event, record->copy, sizeof event);
    convert_books_fuzz_require(record->bytes == sizeof event + event.note_len);
    part(seen, &tail, event.note_len, (text_key){event.match, OLD_RECON_TEXT_NOTE});
    bits(seen, event.text_missing);
    seen->amounts += (uint64_t)event.amount_cents;
}

static void dissolved(const kit_record *record, fuzz_seen *seen) {
    books_recon_dissolved event;
    const unsigned char *tail = record->copy + sizeof event;
    memcpy(&event, record->copy, sizeof event);
    convert_books_fuzz_require(record->bytes == sizeof event + event.reason_len);
    part(seen, &tail, event.reason_len, (text_key){event.match, OLD_RECON_TEXT_DISSOLVE});
    bits(seen, event.text_missing);
}

static void closed(const kit_record *record, fuzz_seen *seen) {
    books_monthend_closed event;
    int64_t figures[7];
    memcpy(&event, record->copy, sizeof event);
    memcpy(figures, &event.figures, sizeof figures);
    convert_books_fuzz_require(record->bytes == sizeof event);
    for (uint32_t index = 0; index < 7u; index++) seen->amounts += (uint64_t)figures[index];
}

static void report(const kit_record *record, fuzz_seen *seen) {
    books_fiscal_report_set event;
    memcpy(&event, record->copy, sizeof event);
    for (uint32_t index = 0; index < BOOKS_AMOUNTS; index++) seen->amounts += (uint64_t)event.amounts[index];
}

static void rejected(const kit_record *record, fuzz_seen *seen) {
    books_monthend_rejected event;
    memcpy(&event, record->copy, sizeof event);
    seen->requests += event.request;
}

typedef struct kind_check {
    uint16_t kind;
    void (*check)(const kit_record *record, fuzz_seen *seen);
} kind_check;

static const kind_check CHECKS[] = {
    {INVOICES_READING_SET, reading}, {INVOICES_FILE_ADDED, file}, {INVOICES_MARKED, mark}, {BOOKS_BANKBOOK_LINE_SET, line},
    {BOOKS_RECON_MEMBER_ADDED, member}, {BOOKS_RECON_DISSOLVED, dissolved}, {BOOKS_MONTHEND_CLOSED, closed},
    {BOOKS_FISCAL_REPORT_SET, report}, {BOOKS_MONTHEND_REJECTED, rejected},
};

static void one(const kit_record *record, fuzz_seen *seen) {
    if (record->type != RAWFILE_EVENT || record->system != KIT_BOOKS + 1u) return;
    for (uint32_t index = 0; index < sizeof CHECKS / sizeof CHECKS[0]; index++) {
        if (record->head.kind == CHECKS[index].kind) CHECKS[index].check(record, seen);
    }
}

static void check_counts(void) {
    const fuzz_model *model = &fuzz_generated;
    convert_books_fuzz_require(convert_books_kit_count(INVOICES_READING_SET) == (int)model->counts[0]);
    convert_books_fuzz_require(convert_books_kit_count(INVOICES_FILE_ADDED) == (int)model->counts[1]);
    convert_books_fuzz_require(convert_books_kit_count(INVOICES_MARKED) == (int)model->counts[2]);
    convert_books_fuzz_require(convert_books_kit_count(BOOKS_BANKBOOK_LINE_SET) == (int)model->counts[3]);
    convert_books_fuzz_require(convert_books_kit_count(BOOKS_RECON_MEMBER_ADDED) == (int)model->counts[4]);
    convert_books_fuzz_require(convert_books_kit_count(BOOKS_RECON_DISSOLVED) == (int)model->counts[5]);
    convert_books_fuzz_require(convert_books_kit_count(BOOKS_MONTHEND_CLOSED) == (int)model->counts[6]);
    convert_books_fuzz_require(convert_books_kit_count(BOOKS_FISCAL_REPORT_SET) == (int)model->counts[7]);
    convert_books_fuzz_require(convert_books_kit_count(BOOKS_MONTHEND_REJECTED) == (int)model->counts[8]);
}

void convert_books_fuzz_check_records(bool raw_used) {
    fuzz_seen seen;
    memset(&seen, 0, sizeof seen);
    for (uint32_t index = 0; index < KIT_RECORDS; index++) one(&convert_books_kit_records[index], &seen);
    if (raw_used) return;
    convert_books_fuzz_require(kit_books.invoices.invoices.n_refused == 0);
    convert_books_fuzz_require(kit_books.bankbook.book.n_refused == 0);
    convert_books_fuzz_require(kit_books.recon.matches.n_refused == 0);
    check_counts();
    convert_books_fuzz_require(seen.text_bytes == fuzz_generated.text_bytes);
    convert_books_fuzz_require(seen.amounts == fuzz_generated.amounts);
    convert_books_fuzz_require(seen.requests == fuzz_generated.requests);
    convert_books_fuzz_require(seen.missing_bits == fuzz_generated.cut);
}
