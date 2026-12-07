#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/invoices/invoices/tests/invoices_bench.h"
#include "systems/money/invoices/invoices/tests/invoices_check.h"
#include "systems/money/invoices/invoices/tests/invoices_direct.h"
#include "systems/money/invoices/invoices/tests/invoices_model.h"

enum { STORED_MAX = 10, REQUESTS_MAX = 4, TEXT_BYTES = 300, KIT_ONE_IN = 16, SHARED_MAX = 5 };

static const uint32_t fnv_basis = 2166136261u;
static const uint32_t fnv_prime = 16777619u;

typedef struct reader {
    const uint8_t *data;
    size_t size;
    size_t place;
} reader;

static char texts[4][TEXT_BYTES + 1];
static model_output predicted;
static bench_record record;
static bench_record seen;
static money_invoices_slice kept;
static bool kit_mode;
static uint32_t file_need;

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t next_byte(reader *input) {
    return input->place < input->size ? input->data[input->place++] : 0u;
}

static uint32_t next_u32(reader *input) {
    uint32_t value = 0;
    for (uint32_t index = 0; index < 4u; index++) value |= (uint32_t)next_byte(input) << (8u * index);
    return value;
}

static uint32_t pick_u32(reader *input, uint32_t near, uint32_t cap) {
    static const uint32_t fixed[] = {0, 1, 2, UINT32_MAX, 0x80000000u};
    uint8_t variant = next_byte(input) % 12u;
    if (variant < 5u) return fixed[variant];
    if (variant == 5u) return cap;
    if (variant == 6u) return cap + 1u;
    if (variant < 10u) return near;
    if (variant == 10u) return near + 1u;
    return next_u32(input);
}

static int32_t pick_number(reader *input, int32_t usual) {
    static const int32_t fixed[] = {0, 1, -1, 10957, 47481, 47482, 10956, 100000000, -100000000, 100000001, INT32_MIN,
                                    INT32_MAX, 978};
    uint8_t variant = next_byte(input) % 16u;
    if (variant < 13u) return fixed[variant];
    if (variant < 15u) return usual;
    return (int32_t)next_u32(input);
}

static uint8_t pick_small(reader *input, uint8_t usual, uint8_t top) {
    uint8_t variant = next_byte(input) % 4u;
    if (variant == 0u) return next_byte(input);
    if (variant == 1u) return (uint8_t)(next_byte(input) % (top + 2u));
    return usual;
}

static int64_t pick_time(reader *input) {
    uint8_t variant = next_byte(input) % 12u;
    if (variant == 0u) return INT64_MIN;
    if (variant == 1u) return 0;
    if (variant == 2u) return -(int64_t)BENCH_MICROS;
    if (variant == 3u) return INT64_MAX;
    return invoices_bench_time_of(BENCH_DAY);
}

static const char *fill_text(reader *input, uint32_t slot, uint32_t most) {
    char *text = texts[slot];
    uint8_t variant = next_byte(input) % 7u;
    uint32_t length = variant == 0u ? 0u : next_byte(input) % (most + 2u);
    if (variant == 5u) length = most + (next_byte(input) % 3u) - 1u;
    if (length > TEXT_BYTES) length = TEXT_BYTES;
    for (uint32_t place = 0; place < length; place++) {
        uint8_t byte = variant == 1u ? next_byte(input) : (uint8_t)('A' + place % 26u);
        if (variant == 2u) byte = place % 2u == 0u ? 0xD0u : 0x96u;
        if (variant == 6u) byte = (uint8_t)("BG1234567890ab_-"[next_byte(input) % 16u]);
        text[place] = (char)(byte == 0u ? 'z' : byte);
    }
    text[length] = 0;
    return text;
}

static void fill_code(reader *input, char *code, uint8_t *length, uint32_t room) {
    static const char *const samples[] = {"201234567", "2012345670001", "TSTBBGSF", "TSTBBGSF001", "BG00TSTB00000000000001",
                                          "BG00TSTB00000000000002", "MT00TSTB0000000000000000000000000Z", "12AB"};
    uint8_t variant = next_byte(input) % 12u;
    memset(code, 0, room);
    *length = 0;
    if (variant < 8u && strlen(samples[variant]) <= room) {
        *length = (uint8_t)strlen(samples[variant]);
        memcpy(code, samples[variant], *length);
    }
    if (variant == 8u) *length = next_byte(input);
    if (variant == 9u) {
        *length = (uint8_t)(next_byte(input) % (room + 1u));
        for (uint32_t place = 0; place < *length; place++) code[place] = (char)next_byte(input);
    }
}

static void mutate_call(reader *input, call_request *call) {
    uint8_t variant = next_byte(input) % 24u;
    if (variant == 1u) call->ticket.tool = CALL_TOOL_MAX + 1u;
    if (variant == 2u) call->ticket.caller = 0;
    if (variant == 3u) call->address.slot = CALL_SLOT_MAX + 1u;
    if (variant == 4u) call->ticket.reserved = 1;
    if (variant == 5u) call->ticket.person = 0;
    if (variant == 6u) call->ticket.person = UINT32_MAX;
    if (variant == 7u) call->args_bytes = CALL_ARGS_MAX + 1u;
}

static uint32_t pick_invoice(reader *input) {
    uint32_t used = money_invoices_count(bench_invoices());
    if (next_byte(input) % 4u != 0u && used > 0u) return 1u + next_byte(input) % used;
    return pick_u32(input, used, INVOICES_ID_MAX);
}

static void pick_checksum(reader *input, uint8_t checksum[INVOICES_CHECKSUM_BYTES]) {
    uint8_t variant = next_byte(input) % 8u;
    memset(checksum, 0, INVOICES_CHECKSUM_BYTES);
    if (variant == 0u) return;
    checksum[0] = 0xC5;
    checksum[1] = (uint8_t)(variant < 6u ? variant : next_byte(input));
}

static void pack(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *const *parts) {
    bench_parts packing = {.kind = kind, .fixed = fixed, .fixed_bytes = fixed_bytes};
    for (uint32_t index = 0; index < 4u; index++) packing.texts[index] = parts[index];
    invoices_bench_pack(&packing, &record);
}

static uint16_t length_of(reader *input, const char *text) {
    uint16_t length = (uint16_t)strlen(text);
    uint8_t variant = next_byte(input) % 16u;
    if (variant == 1u) return (uint16_t)(length + 1u);
    if (variant == 2u && length > 0u) return (uint16_t)(length - 1u);
    return length;
}

static void pick_file(reader *input) {
    bench_file file = bench_file_of(next_byte(input));
    const char *parts[4] = {fill_text(input, 0, INVOICES_PATH_MAX), fill_text(input, 1, INVOICES_DRIVE_ID_MAX)};
    if (next_byte(input) % 3u == 0u) parts[1] = "DriveFile_Alpha-01";
    pick_checksum(input, file.file.checksum);
    file.file.size = pick_u32(input, 1000, UINT32_MAX);
    file.file.modified_utc = next_byte(input) % 4u == 0u ? (int64_t)pick_number(input, 0) * 2 : file.file.modified_utc;
    file.file.mime = pick_small(input, INVOICES_MIME_PDF, INVOICES_MIME_OTHER);
    file.file.reserved[next_byte(input) % 7u] = next_byte(input) % 8u == 0u ? 1u : 0u;
    file.file.path_len = length_of(input, parts[0]);
    file.file.drive_id_len = length_of(input, parts[1]);
    file_need = (uint32_t)file.file.path_len + file.file.drive_id_len;
    mutate_call(input, &file.file.call);
    pack(INVOICES_SUBMIT_FILE, &file.file, sizeof file.file, parts);
}

static void pick_reading_values(reader *input, invoices_submit_reading *reading) {
    reading->issued_day = pick_number(input, BENCH_DAY);
    reading->due_day = pick_number(input, BENCH_DAY + 9);
    reading->gross_cents = pick_number(input, 12000);
    reading->net_cents = next_byte(input) % 2u == 0u ? reading->net_cents : pick_number(input, 0);
    reading->currency = (uint16_t)pick_u32(input, BENCH_EURO, INVOICES_CURRENCY_MAX);
    reading->review = (uint16_t)(next_byte(input) % 3u == 0u ? next_u32(input) : 0u);
    reading->kind = pick_small(input, reading->kind, INVOICES_KIND_PROFORMA);
    reading->method = pick_small(input, reading->method, INVOICES_METHOD_OTHER);
    reading->flags = pick_small(input, reading->flags, INVOICES_FLAGS_ALL);
    reading->confidence[next_byte(input) % INVOICES_FIELDS] = pick_small(input, 90, INVOICES_CONFIDENCE_MAX);
    fill_code(input, reading->eik, &reading->eik_len, sizeof reading->eik);
    fill_code(input, reading->bic, &reading->bic_len, sizeof reading->bic);
    fill_code(input, reading->iban, &reading->iban_len, sizeof reading->iban);
}

static void pack_clean_reading(const bench_reading *reading) {
    static invoices_submit_reading fixed;
    const char *parts[4] = {reading->supplier, reading->number, reading->vat_no, "torn"};
    fixed = reading->reading;
    fixed.supplier_len = (uint16_t)strlen(parts[0]);
    fixed.number_len = (uint16_t)strlen(parts[1]);
    fixed.vat_no_len = (uint16_t)strlen(parts[2]);
    fixed.note_len = (uint16_t)strlen(parts[3]);
    pack(INVOICES_SUBMIT_READING, &fixed, sizeof fixed, parts);
}

static void pick_reading(reader *input) {
    static bench_reading reading;
    const char *parts[4] = {fill_text(input, 0, INVOICES_SUPPLIER_MAX), fill_text(input, 1, INVOICES_NUMBER_MAX),
                            fill_text(input, 2, INVOICES_VAT_NO_MAX), fill_text(input, 3, INVOICES_NOTE_MAX)};
    uint8_t outcome = (uint8_t)(1u + next_byte(input) % 6u);
    reading = outcome == INVOICES_READ ? bench_read_of(pick_invoice(input)) : bench_other_of(pick_invoice(input), outcome, "");
    if (next_byte(input) % 3u == 0u) {
        pack_clean_reading(&reading);
        return;
    }
    if (outcome == INVOICES_READ || next_byte(input) % 8u == 0u) pick_reading_values(input, &reading.reading);
    if (outcome != INVOICES_READ && next_byte(input) % 2u == 0u) parts[0] = parts[1] = parts[2] = "";
    reading.reading.reserved = next_byte(input) % 16u == 0u ? 1u : 0u;
    reading.reading.supplier_len = length_of(input, parts[0]);
    reading.reading.number_len = length_of(input, parts[1]);
    reading.reading.vat_no_len = length_of(input, parts[2]);
    reading.reading.note_len = length_of(input, parts[3]);
    mutate_call(input, &reading.reading.call);
    pack(INVOICES_SUBMIT_READING, &reading.reading, sizeof reading.reading, parts);
}

static uint16_t pick_fields(reader *input) {
    static const uint16_t payment_bits[] = {0x0002u, 0x0008u, 0x0800u, 0x1000u, 0x4000u};
    uint8_t variant = next_byte(input) % 3u;
    if (variant == 0u) return (uint16_t)(1u << (next_byte(input) % 16u));
    if (variant == 1u) return payment_bits[next_byte(input) % 5u];
    return (uint16_t)next_u32(input);
}

static void pick_correct(reader *input) {
    static bench_correction correction;
    const char *parts[4] = {fill_text(input, 0, INVOICES_SUPPLIER_MAX), fill_text(input, 1, INVOICES_NUMBER_MAX),
                            fill_text(input, 2, INVOICES_VAT_NO_MAX)};
    uint16_t fields = pick_fields(input);
    correction = bench_correction_of(pick_invoice(input), fields);
    if ((fields & 0x0025u) == 0u && next_byte(input) % 4u != 0u) parts[0] = parts[1] = parts[2] = "";
    correction.correct.gross_cents = (fields & 0x0800u) != 0u ? pick_number(input, 15000) : 0;
    correction.correct.issued_day = (fields & 0x0040u) != 0u ? pick_number(input, BENCH_DAY) : 0;
    correction.correct.kind = (fields & 0x4000u) != 0u ? pick_small(input, 1, INVOICES_KIND_PROFORMA) : 0u;
    correction.correct.flags = (fields & 0x8000u) != 0u ? pick_small(input, 1, 2) : 0u;
    correction.correct.currency = (fields & 0x1000u) != 0u ? (uint16_t)pick_u32(input, 975, 999) : 0u;
    if ((fields & 0x0002u) != 0u) fill_code(input, correction.correct.eik, &correction.correct.eik_len, INVOICES_EIK_MAX);
    if ((fields & 0x0008u) != 0u) fill_code(input, correction.correct.iban, &correction.correct.iban_len, INVOICES_IBAN_MAX);
    correction.correct.supplier_len = length_of(input, parts[0]);
    correction.correct.number_len = length_of(input, parts[1]);
    correction.correct.vat_no_len = length_of(input, parts[2]);
    mutate_call(input, &correction.correct.call);
    pack(INVOICES_CORRECT, &correction.correct, sizeof correction.correct, parts);
}

static uint32_t pick_reference(reader *input, uint8_t paid_by) {
    uint32_t near = paid_by == INVOICES_PAID_BY_REQUEST ? invoices_bench_bank()->n_requests : invoices_bench_ledger()->n_entries;
    if (next_byte(input) % 3u != 0u && near > 0u && near < 64u) return 1u + next_byte(input) % near;
    return pick_u32(input, near, paid_by == INVOICES_PAID_BY_REQUEST ? MONEY_BANK_REQUESTS_CAP : INVOICES_LEDGER_ENTRY_MAX);
}

static void pick_payment(reader *input, uint8_t which) {
    const char *parts[4] = {fill_text(input, 0, INVOICES_NOTE_MAX)};
    uint8_t paid_by = pick_small(input, (uint8_t)(next_byte(input) % 4u), INVOICES_PAID_ELSEWHERE);
    invoices_link_payment link = bench_link_of(pick_invoice(input), paid_by, pick_reference(input, paid_by), 0);
    invoices_set_payment set = {.invoice = link.invoice, .reference = link.entry, .person = pick_u32(input, BENCH_PERSON, 9),
                                .paid_by = paid_by, .reserved = (uint8_t)(next_byte(input) % 16u == 0u)};
    invoices_unlink_payment unlink = {.call = link.call, .invoice = link.invoice, .reserved = next_byte(input) % 16u == 0u};
    if (next_byte(input) % 2u == 0u && paid_by != INVOICES_PAID_ELSEWHERE) parts[0] = "";
    link.note_len = set.note_len = length_of(input, parts[0]);
    mutate_call(input, &link.call);
    if (which == 0u) pack(INVOICES_LINK_PAYMENT, &link, sizeof link, parts);
    if (which == 1u) pack(INVOICES_SET_PAYMENT, &set, sizeof set, parts);
    if (which == 2u) pack(INVOICES_UNLINK_PAYMENT, &unlink, sizeof unlink, parts);
}

static void pick_mark(reader *input) {
    const char *parts[4] = {fill_text(input, 0, INVOICES_NOTE_MAX)};
    invoices_mark_not_invoice mark = {.call = invoices_bench_call(BENCH_PERSON), .invoice = pick_invoice(input)};
    mark.reserved[1] = next_byte(input) % 16u == 0u ? 1u : 0u;
    mark.note_len = length_of(input, parts[0]);
    mutate_call(input, &mark.call);
    pack(INVOICES_MARK_NOT_INVOICE, &mark, sizeof mark, parts);
}

static void spoil_record(reader *input) {
    uint8_t variant = next_byte(input) % 16u;
    if (variant == 1u && record.length < BENCH_RECORD_BYTES) record.length++;
    if (variant == 2u && record.length > 0u) record.length--;
    if (variant == 3u && record.length > 0u) record.bytes[next_u32(input) % record.length] = next_byte(input);
}

static void pick_request(reader *input) {
    uint8_t kind = next_byte(input) % 8u;
    file_need = 0;
    if (kind == 0u) pick_file(input);
    if (kind == 1u || kind == 2u) pick_reading(input);
    if (kind == 3u) pick_correct(input);
    if (kind >= 4u && kind <= 6u) pick_payment(input, (uint8_t)(kind - 4u));
    if (kind == 7u) pick_mark(input);
    if (!kit_mode) spoil_record(input);
}

static void compare_outputs(void) {
    require(invoices_bench_outputs() == predicted.count);
    for (uint32_t index = 0; index < predicted.count; index++) {
        const bench_record *expected = &predicted.record[index];
        require(invoices_bench_output_at(index, &seen));
        require(seen.kind == expected->kind && seen.length == expected->length);
        require(memcmp(seen.bytes, expected->bytes, seen.length) == 0);
    }
}

static void fit_pool(reader *input) {
    const money_invoices_slice *slice = bench_invoices();
    uint32_t room = file_need - 1u + next_byte(input) % 3u;
    uint32_t used = room < MONEY_INVOICES_POOL_BYTES ? MONEY_INVOICES_POOL_BYTES - room : 0u;
    if (used >= slice->text_used) direct_counters(slice->n_records, slice->n_ibans, used);
}

static void run_request(reader *input) {
    int64_t time_us = pick_time(input);
    model_world world = {.invoices = bench_invoices(), .ledger = invoices_bench_ledger(), .bank = invoices_bench_bank()};
    evtest_rc sent;
    pick_request(input);
    if (!kit_mode && file_need != 0u && next_byte(input) % 4u == 0u) fit_pool(input);
    invoices_model_handle(&world, &record, time_us, &predicted);
    invoices_bench_at(time_us);
    sent = invoices_bench_send(&record);
    if (kit_mode && sent == EVTEST_INVALID) return;
    require(sent == EVTEST_OK);
    compare_outputs();
}

static void stored_file(reader *input) {
    const char *parts[4] = {fill_text(input, 0, INVOICES_PATH_MAX), fill_text(input, 1, INVOICES_DRIVE_ID_MAX)};
    invoices_file_added added = {.invoice = pick_u32(input, money_invoices_count(bench_invoices()) + 1u, INVOICES_ID_MAX),
                                 .size = 1u + next_byte(input), .mime = INVOICES_MIME_PDF,
                                 .text_missing = (uint8_t)(next_byte(input) % 4u)};
    pick_checksum(input, added.checksum);
    added.path_len = (uint16_t)strlen(parts[0]);
    added.drive_id_len = (uint16_t)strlen(parts[1]);
    pack(INVOICES_FILE_ADDED, &added, sizeof added, parts);
}

static void stored_reading(reader *input) {
    static invoices_reading_set made;
    const char *parts[4] = {fill_text(input, 0, INVOICES_SUPPLIER_MAX), fill_text(input, 1, INVOICES_NUMBER_MAX),
                            fill_text(input, 2, INVOICES_VAT_NO_MAX), fill_text(input, 3, INVOICES_NOTE_MAX)};
    memset(&made, 0, sizeof made);
    made.invoice = pick_invoice(input);
    made.issued_day = pick_number(input, BENCH_DAY);
    made.gross_cents = pick_number(input, 12000);
    made.outcome = next_byte(input);
    made.kind = next_byte(input);
    made.flags = next_byte(input);
    made.review = (uint16_t)next_u32(input);
    made.text_missing = (uint8_t)(next_byte(input) % 32u);
    made.confidence[0] = next_byte(input);
    fill_code(input, made.iban, &made.iban_len, sizeof made.iban);
    made.supplier_len = (uint16_t)strlen(parts[0]);
    made.number_len = (uint16_t)strlen(parts[1]);
    made.vat_no_len = (uint16_t)strlen(parts[2]);
    made.note_len = (uint16_t)strlen(parts[3]);
    pack(INVOICES_READING_SET, &made, sizeof made, parts);
}

static void stored_correction(reader *input) {
    static invoices_corrected made;
    const char *parts[4] = {fill_text(input, 0, INVOICES_SUPPLIER_MAX)};
    memset(&made, 0, sizeof made);
    made.invoice = pick_invoice(input);
    made.person = next_byte(input);
    made.fields = pick_fields(input);
    made.gross_cents = pick_number(input, 1);
    made.kind = next_byte(input);
    made.flags = next_byte(input);
    made.supplier_len = (uint16_t)strlen(parts[0]);
    pack(INVOICES_CORRECTED, &made, sizeof made, parts);
}

static void stored_small(reader *input, uint8_t kind) {
    const char *parts[4] = {fill_text(input, 0, INVOICES_NOTE_MAX)};
    uint32_t invoice = pick_invoice(input);
    invoices_text_set set = {.invoice = invoice, .text_bytes = (uint16_t)strlen(parts[0]), .field = next_byte(input)};
    invoices_marked marked = {.invoice = invoice, .person = 1, .note_len = (uint16_t)strlen(parts[0])};
    invoices_payment_set paid = {.invoice = invoice, .reference = pick_u32(input, 1, 8), .person = 1,
                                 .note_len = (uint16_t)strlen(parts[0]), .paid_by = (uint8_t)(next_byte(input) % 5u)};
    invoices_rejected rejected = {.invoice = invoice, .command = 1, .reason = 1};
    const char *none[4] = {NULL};
    if (kind == 0u) pack(INVOICES_TEXT_SET, &set, sizeof set, parts);
    if (kind == 1u) pack(INVOICES_MARKED, &marked, sizeof marked, parts);
    if (kind == 2u) pack(INVOICES_PAYMENT_SET, &paid, sizeof paid, parts);
    if (kind == 3u) pack(INVOICES_REJECTED, &rejected, sizeof rejected, none);
}

static void stored_fact(reader *input) {
    uint8_t kind = next_byte(input) % 8u;
    if (kind <= 1u) stored_file(input);
    if (kind == 2u || kind == 3u) stored_reading(input);
    if (kind == 4u) stored_correction(input);
    if (kind >= 5u) stored_small(input, (uint8_t)(kind - 4u - next_byte(input) % 2u));
    invoices_bench_at(pick_time(input));
    (void)invoices_bench_fold(&record);
}

static void preset_shared(reader *input) {
    money_ledger_shared_ledger *ledger = kit_mode ? bench_ledger_image() : direct_ledger_entries();
    money_bank_bank *bank = kit_mode ? bench_bank_image() : direct_bank_requests();
    uint32_t entries = next_byte(input) % SHARED_MAX;
    uint32_t requests = next_byte(input) % SHARED_MAX;
    for (uint32_t index = 0; index < entries; index++) {
        ledger->entries[index].direction = (uint8_t)(next_byte(input) % 3u);
        ledger->entries[index].flags = next_byte(input) % 2u == 0u ? LEDGER_SHARED_FLAG_VOIDED : next_byte(input);
    }
    for (uint32_t index = 0; index < requests; index++) bank->request[index].status = (uint8_t)(next_byte(input) % 5u);
    ledger->n_entries = next_byte(input) % 8u == 0u ? pick_u32(input, entries, LEDGER_SHARED_ENTRIES_CAP) : entries;
    bank->n_requests = next_byte(input) % 8u == 0u ? pick_u32(input, requests, MONEY_BANK_REQUESTS_CAP) : requests;
    if (kit_mode) require(bench_push());
}

static void preset_counters(reader *input) {
    const money_invoices_slice *slice = bench_invoices();
    uint8_t choice = next_byte(input);
    uint32_t records = (choice & 1u) != 0u ? pick_u32(input, INVOICES_ID_MAX - 1u, INVOICES_ID_MAX) : slice->n_records;
    uint32_t ibans = (choice & 2u) != 0u ? pick_u32(input, MONEY_INVOICES_IBANS_CAP - 1u, MONEY_INVOICES_IBANS_CAP)
                                         : slice->n_ibans;
    uint32_t used = slice->text_used;
    if ((choice & 4u) != 0u) used = MONEY_INVOICES_POOL_BYTES - next_byte(input) % 64u;
    if ((choice & 8u) != 0u) used = pick_u32(input, MONEY_INVOICES_POOL_BYTES, MONEY_INVOICES_POOL_BYTES);
    if (records < slice->n_records) records = slice->n_records;
    if (used < slice->text_used) used = slice->text_used;
    direct_counters(records, ibans, used);
}

static void preset_record(reader *input) {
    uint32_t used = money_invoices_count(bench_invoices());
    money_invoices_record *chosen;
    if (used == 0u) direct_counters(1u, bench_invoices()->n_ibans, bench_invoices()->text_used);
    used = money_invoices_count(bench_invoices());
    chosen = &direct_invoices()->records[next_byte(input) % used];
    chosen->reader_state = (uint8_t)(INVOICES_NEW + next_byte(input) % 5u);
    chosen->verdict = (uint8_t)(next_byte(input) % 3u);
    chosen->corrected = (uint16_t)(next_byte(input) % 2u);
    chosen->kind = (uint8_t)(next_byte(input) % 2u == 0u ? INVOICES_KIND_INVOICE : chosen->kind);
    chosen->paid_by = (uint8_t)(next_byte(input) % 4u);
    chosen->paid_ref = 1u + next_byte(input) % SHARED_MAX;
}

static void presets(reader *input, uint8_t header) {
    if ((header & 0x10u) != 0u) preset_shared(input);
    if (kit_mode) return;
    if ((header & 0x20u) != 0u) preset_counters(input);
    if ((header & 0x08u) != 0u) preset_record(input);
}

static void refold_case(void) {
    memcpy(&kept, bench_invoices(), sizeof kept);
    require(evtest_kit_refold(invoices_bench_kit()) == EVTEST_OK);
    require(memcmp(bench_invoices(), &kept, sizeof kept) == 0);
}

static uint32_t input_hash(const uint8_t *data, size_t size) {
    uint32_t hash = fnv_basis;
    for (size_t place = 0; place < size; place++) hash = (hash ^ data[place]) * fnv_prime;
    return hash;
}

int invoices_check_input(const uint8_t *data, size_t size) {
    reader input = {data, size, 0};
    uint8_t header = next_byte(&input);
    uint32_t stored = next_byte(&input) % (STORED_MAX + 1u);
    kit_mode = input_hash(data, size) % KIT_ONE_IN == 0u;
    require(kit_mode ? invoices_bench_open() : bench_open_direct());
    for (uint32_t index = 0; index < stored; index++) stored_fact(&input);
    presets(&input, header);
    for (uint32_t index = 0; index <= (uint32_t)(header >> 6) % REQUESTS_MAX; index++) run_request(&input);
    if (kit_mode) refold_case();
    return 0;
}
