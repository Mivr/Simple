#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/invoices/watch/tests/watch_bench.h"

enum { MICROSECONDS = 1000000, PACKED_BYTES = 1024, FILE_BYTES = 20000, CONFIDENCE = 90, FOUND_DAYS_AGO = 20 };

const char watch_bench_number[] = "0000004711";

static const char bench_supplier[] = "Example Drinks Ltd";
static const char bench_vat_no[] = "BG204123454";
static const char bench_eik[] = "204123454";
static const char bench_path[] = "Invoices/2026/drinks-4711.pdf";
static const char bench_drive_id[] = "1xExampleDriveFileId0000000000";

static _Alignas(8) unsigned char packed[PACKED_BYTES];

int64_t watch_bench_us(int64_t seconds) {
    return seconds * MICROSECONDS;
}

int32_t watch_bench_today(void) {
    return eutime_local_day(BENCH_NOW_S, WATCH_UTC_OFFSET_S);
}

int32_t bench_due(void) {
    return watch_bench_today() - 15;
}

int64_t bench_day_start(int32_t day) {
    return eutime_local_to_utc(day, 0, WATCH_UTC_OFFSET_S);
}

bench_words bench_words_of(void) {
    bench_words words = {bench_supplier, watch_bench_number, bench_vat_no, bench_eik};
    return words;
}

invoices_reading_set watch_bench_reading(uint32_t invoice, int32_t issued_day, int32_t due_day) {
    invoices_reading_set reading;
    memset(&reading, 0, sizeof reading);
    reading.invoice = invoice;
    reading.issued_day = issued_day;
    reading.tax_day = issued_day;
    reading.due_day = due_day;
    reading.net_cents = BENCH_NET;
    reading.vat_cents = BENCH_VAT;
    reading.gross_cents = BENCH_GROSS;
    reading.currency = MONEY_INVOICES_CURRENCY_EUR;
    reading.outcome = INVOICES_READ;
    reading.kind = INVOICES_KIND_INVOICE;
    reading.method = INVOICES_METHOD_BANK;
    memset(reading.confidence, CONFIDENCE, sizeof reading.confidence);
    return reading;
}

static uint32_t next_invoice(void) {
    const money_invoices_slice *slice = watch_bench_invoices();
    return (slice == NULL ? 0u : money_invoices_count(slice)) + 1u;
}

static uint32_t pack_file(uint32_t invoice, int64_t seen_s) {
    invoices_file_added file;
    memset(&file, 0, sizeof file);
    file.invoice = invoice;
    file.size = FILE_BYTES + invoice;
    file.modified_utc = seen_s - 3600;
    file.checksum[0] = (uint8_t)invoice;
    file.checksum[1] = (uint8_t)(invoice >> 8);
    file.mime = INVOICES_MIME_PDF;
    file.path_len = (uint16_t)strlen(bench_path);
    file.drive_id_len = (uint16_t)strlen(bench_drive_id);
    memcpy(packed, &file, sizeof file);
    memcpy(packed + sizeof file, bench_path, file.path_len);
    memcpy(packed + sizeof file + file.path_len, bench_drive_id, file.drive_id_len);
    return (uint32_t)sizeof file + file.path_len + file.drive_id_len;
}

uint32_t bench_add_at(int64_t seen_s) {
    uint32_t invoice = next_invoice();
    evtest_event event = {.kind = INVOICES_FILE_ADDED, .payload = packed, .time_us = watch_bench_us(seen_s), .stored = true};
    event.len = pack_file(invoice, seen_s);
    if (evtest_kit_fold(bench_kit(), &event) != EVTEST_OK) return 0;
    return money_invoices_count(watch_bench_invoices()) == invoice ? invoice : 0u;
}

uint32_t watch_bench_add(void) {
    return bench_add_at(BENCH_NOW_S - FOUND_DAYS_AGO * BENCH_DAY_S);
}

static uint16_t put_word(uint32_t *place, const char *word) {
    size_t length = word == NULL ? 0u : strlen(word);
    if (length != 0) memcpy(packed + *place, word, length);
    *place += (uint32_t)length;
    return (uint16_t)length;
}

static void put_eik(invoices_reading_set *reading, const char *eik) {
    size_t length = eik == NULL ? 0u : strlen(eik);
    reading->eik_len = (uint8_t)length;
    if (length != 0) memcpy(reading->eik, eik, length);
}

bool watch_bench_read(const invoices_reading_set *reading, const bench_words *words) {
    invoices_reading_set made = *reading;
    uint32_t place = sizeof made;
    evtest_event event = {.kind = INVOICES_READING_SET, .payload = packed, .time_us = watch_bench_us(BENCH_NOW_S),
                          .stored = true};
    put_eik(&made, words->eik);
    made.supplier_len = put_word(&place, words->supplier);
    made.number_len = put_word(&place, words->number);
    made.vat_no_len = put_word(&place, words->vat_no);
    memcpy(packed, &made, sizeof made);
    event.len = place;
    return evtest_kit_fold(bench_kit(), &event) == EVTEST_OK;
}

uint32_t watch_bench_invoice(int32_t issued_day, int32_t due_day) {
    uint32_t made = watch_bench_add();
    invoices_reading_set reading = watch_bench_reading(made, issued_day, due_day);
    bench_words words = bench_words_of();
    if (made == 0 || !watch_bench_read(&reading, &words)) return 0;
    return made;
}

uint32_t bench_overdue(void) {
    return watch_bench_invoice(bench_due() - 10, bench_due());
}

bool watch_bench_link(uint32_t invoice, uint8_t paid_by, uint32_t reference) {
    invoices_payment_set payment = {.invoice = invoice, .reference = reference, .person = 7, .paid_by = paid_by};
    evtest_event event = {.kind = INVOICES_PAYMENT_SET, .len = sizeof payment, .payload = &payment,
                          .time_us = watch_bench_us(BENCH_NOW_S), .stored = true};
    return evtest_kit_fold(bench_kit(), &event) == EVTEST_OK;
}

void bench_put_overdue(money_invoices_slice *slice, uint32_t invoice) {
    money_invoices_record *record = &slice->records[invoice - 1u];
    memset(record, 0, sizeof *record);
    record->seen_utc = BENCH_NOW_S - FOUND_DAYS_AGO * BENCH_DAY_S;
    record->reader_state = INVOICES_READ;
    record->verdict = MONEY_INVOICES_VERDICT_INVOICE;
    record->kind = INVOICES_KIND_INVOICE;
    record->issued_day = bench_due() - 10;
    record->due_day = bench_due();
    record->gross_cents = BENCH_GROSS;
    record->currency = MONEY_INVOICES_CURRENCY_EUR;
    if (slice->n_records < invoice) slice->n_records = invoice;
}
