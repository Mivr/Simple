#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/shared/money_invoices/tests/money_invoices_bench.h"

enum { BENCH_AREA_BYTES = 65536, BENCH_JOURNAL_BYTES = 8388608, BENCH_TAIL_BYTES = 1024, BENCH_RING = 32, BENCH_RING_BYTES = 640 };

const char bench_supplier[] = "Example Drinks Ltd";
const char bench_supplier_cyrillic[] =
    "Търговска къща Примерен Доставчик за напитки и консумативи-1 ЕООД";
const char bench_number[] = "0000004711";
const char bench_eik[] = "204123454";
const char bench_eik_other[] = "175032867";
const char bench_vat_no[] = "BG204123454";
const char money_invoices_bench_iban[] = "BG31XMPL96611012345678";
const char bench_iban_other[] = "BG70XMPL96611087654321";
const char bench_bic[] = "XMPLBGSF";
const char bench_path[] = "Inbox/2026-06/invoice-4711.pdf";
const char bench_drive_id[] = "1XmplDriveFileId_abcdefghij-0123456";

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static unsigned char bench_buffer[BENCH_TAIL_BYTES];
static unsigned char bench_ring[BENCH_RING][BENCH_RING_BYTES];
static uint32_t bench_ring_next;
enum { BENCH_LOG_FACTS = 128 };

typedef struct bench_logged_fact {
    uint16_t kind;
    uint32_t length;
    int64_t time_us;
    unsigned char bytes[BENCH_TAIL_BYTES];
} bench_logged_fact;

static bench_logged_fact bench_log[BENCH_LOG_FACTS];
static uint32_t bench_log_count;
static money_invoices_state bench_state;
static evtest_kit kit;
static bool refusing;
static int64_t bench_seconds;
static bool bench_unknown;

static void refuser_on_fact(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, INVOICES_RAISE_REFUSED, sizeof(invoices_raise_refused));
}

static const ev_handler refuser_handlers[] = {
    {.kind = INVOICES_FILE_ADDED, .least = sizeof(invoices_file_added), .entry = &invoices_file_added_entry,
     .handle = refuser_on_fact},
    {.kind = INVOICES_READING_SET, .least = sizeof(invoices_reading_set), .entry = &invoices_reading_set_entry,
     .handle = refuser_on_fact},
    {.kind = INVOICES_CORRECTED, .least = sizeof(invoices_corrected), .entry = &invoices_corrected_entry,
     .handle = refuser_on_fact},
    {.kind = INVOICES_TEXT_SET, .least = sizeof(invoices_text_set), .entry = &invoices_text_set_entry,
     .handle = refuser_on_fact},
    {.kind = INVOICES_MARKED, .least = sizeof(invoices_marked), .entry = &invoices_marked_entry,
     .handle = refuser_on_fact},
    {.kind = INVOICES_PAYMENT_SET, .least = sizeof(invoices_payment_set), .entry = &invoices_payment_set_entry,
     .handle = refuser_on_fact},
    {.kind = INVOICES_REJECTED, .least = sizeof(invoices_rejected), .entry = &invoices_rejected_entry,
     .handle = refuser_on_fact},
};

static const ev_module refuser_module = {.name = "invoices.refuser", .handlers = refuser_handlers, .handler_count = 7};

static const ev_instance bench_instances[] = {{.module = &refuser_module}};

static const ev_instance bench_shared[] = {
    {.module = &money_invoices_module, .state = &bench_state, .state_bytes = sizeof bench_state},
};

static const ev_subsystem bench_subsystem = {.name = "invoices", .catalog = &invoices_catalog,
                                             .instances = bench_instances, .instance_count = 1};

static const ev_kind_ref bench_inputs[] = {
    {INVOICES_FILE_ADDED, &invoices_file_added_entry},
    {INVOICES_READING_SET, &invoices_reading_set_entry},
    {INVOICES_CORRECTED, &invoices_corrected_entry},
    {INVOICES_TEXT_SET, &invoices_text_set_entry},
    {INVOICES_MARKED, &invoices_marked_entry},
    {INVOICES_PAYMENT_SET, &invoices_payment_set_entry},
    {INVOICES_REJECTED, &invoices_rejected_entry},
};

bool money_invoices_bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &bench_subsystem, .shared = bench_shared,
                            .shared_count = 1, .module = "invoices.refuser", .area = bench_area,
                            .area_bytes = sizeof bench_area, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0]};
    refusing = false;
    bench_log_count = 0;
    bench_unknown = false;
    bench_seconds = BENCH_NOW_S - (int64_t)BENCH_FOUND_AGO_DAYS * BENCH_DAY_S;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *money_invoices_bench_kit(void) {
    return &kit;
}

const money_invoices_slice *bench_slice(void) {
    return evtest_state(&kit.bench, "money.invoices", NULL);
}

money_invoices_slice *bench_slice_to_change(void) {
    return &bench_state.invoices;
}

void money_invoices_bench_refusing(bool value) {
    refusing = value;
}

bool money_invoices_bench_refold(void) {
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

bool money_invoices_bench_preset(const money_invoices_slice *state) {
    return evtest_kit_preset(&kit, "money.invoices", state, sizeof *state) == EVTEST_OK;
}

void money_invoices_bench_time(int64_t seconds) {
    bench_seconds = seconds;
    bench_unknown = false;
}

void bench_time_unknown(void) {
    bench_unknown = true;
}

static int64_t current_time_us(void) {
    return bench_unknown ? INT64_MIN : bench_seconds * 1000000;
}

int32_t bench_today(void) {
    return eutime_local_day(BENCH_NOW_S, MONEY_INVOICES_UTC_OFFSET_S);
}

int32_t bench_found_day(void) {
    return eutime_local_day(BENCH_NOW_S - (int64_t)BENCH_FOUND_AGO_DAYS * BENCH_DAY_S, MONEY_INVOICES_UTC_OFFSET_S);
}

bool bench_is(core_str_t text, const char *expected) {
    size_t length = strlen(expected);
    return text.len == length && (length == 0 || (text.ptr != NULL && memcmp(text.ptr, expected, length) == 0));
}

uint16_t bench_bit(uint8_t field) {
    return (uint16_t)(1u << (field - 1u));
}

static uint32_t compose(const void *fixed, uint32_t fixed_bytes, const bench_tail *tail) {
    memcpy(bench_buffer, fixed, fixed_bytes);
    if (tail->length > 0) memcpy(bench_buffer + fixed_bytes, tail->bytes, tail->length);
    return fixed_bytes + tail->length;
}

static void log_fact(uint16_t kind, uint32_t length) {
    bench_logged_fact *entry;
    if (bench_log_count >= BENCH_LOG_FACTS) return;
    entry = &bench_log[bench_log_count++];
    entry->kind = kind;
    entry->length = length;
    entry->time_us = current_time_us();
    memcpy(entry->bytes, bench_buffer, length);
}

evtest_rc bench_fold_tail(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const bench_tail *tail) {
    uint32_t length = compose(fixed, fixed_bytes, tail);
    log_fact(kind, length);
    evtest_event event = {.kind = kind, .len = length, .payload = bench_buffer, .time_us = current_time_us(),
                          .stored = true};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc bench_step_tail(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const bench_tail *tail) {
    uint32_t length = compose(fixed, fixed_bytes, tail);
    evtest_event event = {.kind = kind, .len = length, .payload = bench_buffer, .time_us = current_time_us(),
                          .stored = true};
    return evtest_kit_step(&kit, &event);
}

void bench_direct_tail_into(money_invoices_slice *state, const bench_fact *fact) {
    const ev_selector *selector = &money_invoices_module.selectors[0];
    uint32_t length = compose(fact->fixed, fact->fixed_bytes, fact->tail);
    ev_head head = {.len = length, .kind = fact->kind, .time_us = current_time_us()};
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == fact->kind && length >= selector->folds[index].least) {
            selector->folds[index].fold(state, &head, bench_buffer);
        }
    }
}

bench_tail bench_tail_of(const char *first, const char *second, const char *third, const char *fourth) {
    const char *parts[4] = {first, second, third, fourth};
    unsigned char *where = bench_ring[bench_ring_next++ % BENCH_RING];
    bench_tail tail = {.bytes = where, .length = 0};
    for (uint32_t index = 0; index < 4; index++) {
        size_t length = parts[index] == NULL ? 0 : strlen(parts[index]);
        if (length > 0) memcpy(where + tail.length, parts[index], length);
        tail.length += (uint32_t)length;
    }
    return tail;
}

bench_words bench_words_all(void) {
    bench_words words = {bench_supplier, bench_number, bench_vat_no, NULL, bench_eik, bench_bic, money_invoices_bench_iban};
    return words;
}

bench_words bench_words_none(void) {
    bench_words words = {NULL, NULL, NULL, NULL, NULL, NULL, NULL};
    return words;
}

void bench_checksum(uint32_t seed, uint8_t checksum[INVOICES_CHECKSUM_BYTES]) {
    for (size_t position = 0; position < INVOICES_CHECKSUM_BYTES; position++) {
        checksum[position] = (uint8_t)((seed >> (8u * (position % 4u))) ^ (0x5Au + position));
    }
}

invoices_file_added bench_file(uint32_t invoice, uint32_t seed) {
    invoices_file_added file;
    memset(&file, 0, sizeof file);
    file.invoice = invoice;
    file.size = 20000u + seed;
    file.modified_utc = BENCH_NOW_S - (int64_t)BENCH_FOUND_AGO_DAYS * BENCH_DAY_S - 3600;
    bench_checksum(seed, file.checksum);
    file.path_len = (uint16_t)strlen(bench_path);
    file.drive_id_len = (uint16_t)strlen(bench_drive_id);
    file.mime = INVOICES_MIME_PDF;
    return file;
}

invoices_reading_set bench_reading(uint32_t invoice, int32_t issued_day, int32_t due_day) {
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
    memset(reading.confidence, BENCH_CONFIDENCE, sizeof reading.confidence);
    return reading;
}

invoices_corrected bench_correction(uint32_t invoice, uint16_t fields) {
    invoices_corrected correction;
    memset(&correction, 0, sizeof correction);
    correction.invoice = invoice;
    correction.person = BENCH_PERSON;
    correction.fields = fields;
    return correction;
}

invoices_marked bench_marked(uint32_t invoice, const char *note) {
    invoices_marked marked;
    memset(&marked, 0, sizeof marked);
    marked.invoice = invoice;
    marked.person = BENCH_PERSON;
    marked.note_len = note == NULL ? 0 : (uint16_t)strlen(note);
    return marked;
}

invoices_payment_set bench_payment(uint32_t invoice, uint8_t paid_by, uint32_t reference) {
    invoices_payment_set payment;
    memset(&payment, 0, sizeof payment);
    payment.invoice = invoice;
    payment.reference = reference;
    payment.person = BENCH_PERSON;
    payment.paid_by = paid_by;
    return payment;
}

invoices_text_set bench_text_set(uint32_t invoice, uint8_t field, const char *text) {
    invoices_text_set made;
    memset(&made, 0, sizeof made);
    made.invoice = invoice;
    made.field = field;
    made.text_bytes = (uint16_t)strlen(text);
    return made;
}

invoices_rejected bench_rejection(uint32_t invoice) {
    invoices_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.invoice = invoice;
    rejected.command = INVOICES_COMMAND_MARK;
    rejected.reason = INVOICES_REJECT_UNKNOWN;
    return rejected;
}

evtest_rc bench_add_file(uint32_t invoice, uint32_t seed) {
    invoices_file_added file = bench_file(invoice, seed);
    bench_tail tail = bench_tail_of(bench_path, bench_drive_id, NULL, NULL);
    return bench_fold_tail(INVOICES_FILE_ADDED, &file, sizeof file, &tail);
}

static void set_code(char *field, uint8_t *length, size_t capacity, const char *text) {
    memset(field, 0, capacity);
    *length = text == NULL ? 0 : (uint8_t)strlen(text);
    if (text != NULL) memcpy(field, text, *length);
}

void bench_fill_reading(invoices_reading_set *reading, const bench_words *words) {
    reading->supplier_len = words->supplier == NULL ? 0 : (uint16_t)strlen(words->supplier);
    reading->number_len = words->number == NULL ? 0 : (uint16_t)strlen(words->number);
    reading->vat_no_len = words->vat_no == NULL ? 0 : (uint16_t)strlen(words->vat_no);
    reading->note_len = words->note == NULL ? 0 : (uint16_t)strlen(words->note);
    set_code(reading->eik, &reading->eik_len, sizeof reading->eik, words->eik);
    set_code(reading->bic, &reading->bic_len, sizeof reading->bic, words->bic);
    set_code(reading->iban, &reading->iban_len, sizeof reading->iban, words->iban);
}

bench_tail bench_reading_tail(const bench_words *words) {
    return bench_tail_of(words->supplier, words->number, words->vat_no, words->note);
}

evtest_rc bench_read(const invoices_reading_set *reading, const bench_words *words) {
    invoices_reading_set worded = *reading;
    bench_tail tail = bench_reading_tail(words);
    bench_fill_reading(&worded, words);
    return bench_fold_tail(INVOICES_READING_SET, &worded, sizeof worded, &tail);
}

void bench_fill_correction(invoices_corrected *correction, const bench_words *words) {
    correction->supplier_len = words->supplier == NULL ? 0 : (uint16_t)strlen(words->supplier);
    correction->number_len = words->number == NULL ? 0 : (uint16_t)strlen(words->number);
    correction->vat_no_len = words->vat_no == NULL ? 0 : (uint16_t)strlen(words->vat_no);
    set_code(correction->eik, &correction->eik_len, sizeof correction->eik, words->eik);
    set_code(correction->bic, &correction->bic_len, sizeof correction->bic, words->bic);
    set_code(correction->iban, &correction->iban_len, sizeof correction->iban, words->iban);
}

bench_tail bench_correction_tail(const bench_words *words) {
    return bench_tail_of(words->supplier, words->number, words->vat_no, NULL);
}

evtest_rc bench_correct(const invoices_corrected *correction, const bench_words *words) {
    invoices_corrected worded = *correction;
    bench_tail tail = bench_correction_tail(words);
    bench_fill_correction(&worded, words);
    return bench_fold_tail(INVOICES_CORRECTED, &worded, sizeof worded, &tail);
}

evtest_rc money_invoices_bench_outcome(uint32_t invoice, uint8_t outcome, const char *note) {
    invoices_reading_set reading;
    bench_words words = bench_words_none();
    memset(&reading, 0, sizeof reading);
    reading.invoice = invoice;
    reading.outcome = outcome;
    words.note = note;
    return bench_read(&reading, &words);
}

evtest_rc money_invoices_bench_mark(uint32_t invoice, const char *note) {
    invoices_marked marked = bench_marked(invoice, note);
    bench_tail tail = bench_tail_of(note, NULL, NULL, NULL);
    return bench_fold_tail(INVOICES_MARKED, &marked, sizeof marked, &tail);
}

evtest_rc bench_pay(uint32_t invoice, uint8_t paid_by, uint32_t reference, const char *note) {
    invoices_payment_set payment = bench_payment(invoice, paid_by, reference);
    bench_tail tail = bench_tail_of(note, NULL, NULL, NULL);
    payment.note_len = note == NULL ? 0 : (uint16_t)strlen(note);
    return bench_fold_tail(INVOICES_PAYMENT_SET, &payment, sizeof payment, &tail);
}

evtest_rc money_invoices_bench_text(uint32_t invoice, uint8_t field, const char *text) {
    invoices_text_set made = bench_text_set(invoice, field, text);
    bench_tail tail = bench_tail_of(text, NULL, NULL, NULL);
    return bench_fold_tail(INVOICES_TEXT_SET, &made, sizeof made, &tail);
}

evtest_rc bench_reject(uint32_t invoice) {
    invoices_rejected rejected = bench_rejection(invoice);
    bench_tail tail = {.bytes = NULL, .length = 0};
    return bench_fold_tail(INVOICES_REJECTED, &rejected, sizeof rejected, &tail);
}

uint32_t bench_invoice_worded(uint32_t seed, const invoices_reading_set *reading, const bench_words *words) {
    uint32_t invoice = bench_slice()->n_records + 1u;
    invoices_reading_set worded = *reading;
    worded.invoice = invoice;
    if (bench_add_file(invoice, seed) != EVTEST_OK) return 0;
    return bench_read(&worded, words) == EVTEST_OK ? invoice : 0;
}

uint32_t bench_invoice(uint32_t seed, int32_t issued_day, int32_t due_day) {
    invoices_reading_set reading = bench_reading(0, issued_day, due_day);
    bench_words words = bench_words_all();
    return bench_invoice_worded(seed, &reading, &words);
}

void bench_direct_tail(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const bench_tail *tail) {
    bench_fact fact = {.kind = kind, .fixed = fixed, .fixed_bytes = fixed_bytes, .tail = tail};
    bench_direct_tail_into(&bench_state.invoices, &fact);
}

void bench_direct_files(uint32_t count) {
    bench_tail tail = bench_tail_of(bench_path, bench_drive_id, NULL, NULL);
    for (uint32_t invoice = bench_state.invoices.n_records + 1u; invoice <= count; invoice++) {
        invoices_file_added file = bench_file(invoice, invoice);
        bench_direct_tail(INVOICES_FILE_ADDED, &file, sizeof file, &tail);
    }
}

bool bench_twice_same(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const bench_tail *tail) {
    static money_invoices_slice once;
    if (bench_fold_tail(kind, fixed, fixed_bytes, tail) != EVTEST_OK) return false;
    memcpy(&once, bench_slice(), sizeof once);
    if (bench_fold_tail(kind, fixed, fixed_bytes, tail) != EVTEST_OK) return false;
    return memcmp(&once, bench_slice(), sizeof once) == 0;
}

uint32_t bench_logged(void) {
    return bench_log_count;
}

void money_invoices_bench_replay_into(money_invoices_slice *state) {
    const ev_selector *selector = &money_invoices_module.selectors[0];
    for (uint32_t fact = 0; fact < bench_log_count; fact++) {
        ev_head head = {.len = bench_log[fact].length, .kind = bench_log[fact].kind, .time_us = bench_log[fact].time_us};
        for (uint32_t index = 0; index < selector->fold_count; index++) {
            if (selector->folds[index].kind == head.kind) selector->folds[index].fold(state, &head, bench_log[fact].bytes);
        }
    }
}

bool bench_only_counted(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const bench_tail *tail) {
    static money_invoices_slice before;
    memcpy(&before, bench_slice(), sizeof before);
    before.n_rejected++;
    bench_direct_tail(kind, fixed, fixed_bytes, tail);
    return memcmp(&before, bench_slice(), sizeof before) == 0;
}

evtest_rc bench_fold_raw(uint16_t kind, const unsigned char *bytes, uint32_t length, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = time_us, .stored = true};
    return evtest_kit_fold(&kit, &event);
}

void bench_direct_raw_into(money_invoices_slice *state, const bench_raw *raw) {
    const ev_selector *selector = &money_invoices_module.selectors[0];
    ev_head head = {.len = raw->length, .kind = raw->kind, .time_us = raw->time_us};
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == raw->kind && raw->length >= selector->folds[index].least) {
            selector->folds[index].fold(state, &head, raw->bytes);
        }
    }
}
