#include <string.h>

#include "systems/money/invoices/invoices/tests/invoices_bench.h"

static const char bench_path[] = "Invoices/inbox/scan-0042.pdf";
static const char bench_drive_id[] = "DriveFile_Alpha-01";

call_request invoices_bench_call(uint32_t person) {
    call_request call = {.starts = 1, .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT}};
    call.ticket = (call_ticket){.conn = 0x1122334455667788u, .person = person, .tool = BENCH_TOOL, .caller = CALL_CALLER_PERSON};
    return call;
}

static uint32_t text_length(const char *text) {
    return text == NULL ? 0u : (uint32_t)strlen(text);
}

void invoices_bench_pack(const bench_parts *parts, bench_record *record) {
    uint32_t used = parts->fixed_bytes;
    memset(record, 0, sizeof *record);
    record->kind = parts->kind;
    if (used > BENCH_RECORD_BYTES) return;
    memcpy(record->bytes, parts->fixed, used);
    for (uint32_t part = 0; part < 4; part++) {
        uint32_t length = text_length(parts->texts[part]);
        if (used + length > BENCH_RECORD_BYTES) return;
        if (length > 0u) memcpy(record->bytes + used, parts->texts[part], length);
        used += length;
    }
    record->length = used;
}

evtest_rc bench_send_parts(const bench_parts *parts) {
    static bench_record record;
    invoices_bench_pack(parts, &record);
    return invoices_bench_send(&record);
}

bench_file bench_file_of(uint32_t number) {
    bench_file file;
    memset(&file, 0, sizeof file);
    file.file.call = invoices_bench_call(BENCH_READER);
    file.file.modified_utc = 1780000000 + (int64_t)number;
    file.file.size = 1000u + number;
    file.file.mime = INVOICES_MIME_PDF;
    file.file.checksum[0] = 0xC5;
    file.file.checksum[1] = (uint8_t)(number >> 8);
    file.file.checksum[2] = (uint8_t)number;
    file.path = bench_path;
    file.drive_id = bench_drive_id;
    return file;
}

bench_reading bench_read_of(uint32_t invoice) {
    bench_reading made;
    memset(&made, 0, sizeof made);
    made.reading.call = invoices_bench_call(BENCH_READER);
    made.reading.invoice = invoice;
    made.reading.issued_day = BENCH_DAY - 5;
    made.reading.tax_day = BENCH_DAY - 5;
    made.reading.due_day = BENCH_DAY + 9;
    made.reading.net_cents = 10000;
    made.reading.vat_cents = 2000;
    made.reading.gross_cents = 12000;
    made.reading.currency = BENCH_EURO;
    made.reading.outcome = INVOICES_READ;
    made.reading.kind = INVOICES_KIND_INVOICE;
    made.reading.method = INVOICES_METHOD_BANK;
    made.reading.flags = INVOICES_FLAG_CLAUDE;
    memset(made.reading.confidence, 90, sizeof made.reading.confidence);
    made.reading.eik_len = 9;
    memcpy(made.reading.eik, "201234567", 9);
    made.reading.bic_len = 8;
    memcpy(made.reading.bic, "TSTBBGSF", 8);
    made.reading.iban_len = 22;
    memcpy(made.reading.iban, "BG00TSTB00000000000001", 22);
    made.supplier = "Velvet Supplies Ltd";
    made.number = "VS-2026-0042";
    made.vat_no = "BG201234567";
    made.note = "";
    return made;
}

bench_reading bench_other_of(uint32_t invoice, uint8_t outcome, const char *note) {
    bench_reading made;
    memset(&made, 0, sizeof made);
    made.reading.call = invoices_bench_call(BENCH_READER);
    made.reading.invoice = invoice;
    made.reading.outcome = outcome;
    made.supplier = "";
    made.number = "";
    made.vat_no = "";
    made.note = note;
    return made;
}

bench_correction bench_correction_of(uint32_t invoice, uint16_t fields) {
    bench_correction made;
    memset(&made, 0, sizeof made);
    made.correct.call = invoices_bench_call(BENCH_PERSON);
    made.correct.invoice = invoice;
    made.correct.fields = fields;
    made.supplier = "";
    made.number = "";
    made.vat_no = "";
    return made;
}

invoices_link_payment bench_link_of(uint32_t invoice, uint8_t paid_by, uint32_t entry, uint16_t note_len) {
    invoices_link_payment link;
    memset(&link, 0, sizeof link);
    link.call = invoices_bench_call(BENCH_PERSON);
    link.invoice = invoice;
    link.entry = entry;
    link.paid_by = paid_by;
    link.note_len = note_len;
    return link;
}

evtest_rc bench_send_file(const bench_file *file) {
    invoices_submit_file fixed = file->file;
    bench_parts parts = {.kind = INVOICES_SUBMIT_FILE, .fixed = &fixed, .fixed_bytes = sizeof fixed,
                         .texts = {file->path, file->drive_id}};
    fixed.path_len = (uint16_t)text_length(file->path);
    fixed.drive_id_len = (uint16_t)text_length(file->drive_id);
    return bench_send_parts(&parts);
}

evtest_rc bench_send_reading(const bench_reading *reading) {
    invoices_submit_reading fixed = reading->reading;
    bench_parts parts = {.kind = INVOICES_SUBMIT_READING, .fixed = &fixed, .fixed_bytes = sizeof fixed,
                         .texts = {reading->supplier, reading->number, reading->vat_no, reading->note}};
    fixed.supplier_len = (uint16_t)text_length(reading->supplier);
    fixed.number_len = (uint16_t)text_length(reading->number);
    fixed.vat_no_len = (uint16_t)text_length(reading->vat_no);
    fixed.note_len = (uint16_t)text_length(reading->note);
    return bench_send_parts(&parts);
}

evtest_rc bench_send_correction(const bench_correction *correction) {
    invoices_correct fixed = correction->correct;
    bench_parts parts = {.kind = INVOICES_CORRECT, .fixed = &fixed, .fixed_bytes = sizeof fixed,
                         .texts = {correction->supplier, correction->number, correction->vat_no}};
    fixed.supplier_len = (uint16_t)text_length(correction->supplier);
    fixed.number_len = (uint16_t)text_length(correction->number);
    fixed.vat_no_len = (uint16_t)text_length(correction->vat_no);
    return bench_send_parts(&parts);
}

evtest_rc bench_send_link(const invoices_link_payment *link, const char *note) {
    bench_parts parts = {.kind = INVOICES_LINK_PAYMENT, .fixed = link, .fixed_bytes = sizeof *link, .texts = {note}};
    return bench_send_parts(&parts);
}

evtest_rc bench_send_unlink(uint32_t invoice) {
    invoices_unlink_payment unlink = {.call = invoices_bench_call(BENCH_PERSON), .invoice = invoice};
    bench_parts parts = {.kind = INVOICES_UNLINK_PAYMENT, .fixed = &unlink, .fixed_bytes = sizeof unlink};
    return bench_send_parts(&parts);
}

evtest_rc bench_send_mark(uint32_t invoice, const char *note) {
    invoices_mark_not_invoice mark = {.call = invoices_bench_call(BENCH_PERSON), .invoice = invoice,
                                      .note_len = (uint16_t)text_length(note)};
    bench_parts parts = {.kind = INVOICES_MARK_NOT_INVOICE, .fixed = &mark, .fixed_bytes = sizeof mark, .texts = {note}};
    return bench_send_parts(&parts);
}

evtest_rc bench_send_set(const invoices_set_payment *set, const char *note) {
    bench_parts parts = {.kind = INVOICES_SET_PAYMENT, .fixed = set, .fixed_bytes = sizeof *set, .texts = {note}};
    return bench_send_parts(&parts);
}

const char *invoices_bench_repeat(const char *unit, uint32_t times) {
    static char text[BENCH_RECORD_BYTES];
    size_t used = 0;
    size_t length = strlen(unit);
    text[0] = 0;
    for (uint32_t round = 0; round < times && used + length < sizeof text; round++) {
        memcpy(text + used, unit, length);
        used += length;
    }
    text[used] = 0;
    return text;
}

bool bench_text_is(core_str_t text, const char *expected) {
    size_t length = strlen(expected);
    if (text.len != length) return false;
    return length == 0 || memcmp(text.ptr, expected, length) == 0;
}
