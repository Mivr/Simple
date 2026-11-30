#include "systems/club/invoices/invoices/tests/invfx.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"

enum { INVFX_MONO_MS = 4200, INVFX_CORR = 77, INVFX_CONFIDENCE = 90, IBAN_DIGITS = 14, IBAN_MODULUS = 97 };

const char invfx_supplier[] = "Example Drinks Ltd";
const char invfx_supplier_cyrillic[] = "Търговска къща Примерен Доставчик за напитки и консумативи-1 ЕООД";
const char invfx_number[] = "0000004711";
const char invfx_eik[] = "204123454";
const char invfx_eik_other[] = "175032867";
const char invfx_vat_no[] = "BG204123454";
const char invfx_iban[] = "BG31XMPL96611012345678";
const char invfx_iban_other[] = "BG70XMPL96611087654321";
const char invfx_bic[] = "XMPLBGSF";
const char invfx_path[] = "Inbox/2026-06/invoice-4711.pdf";
const char invfx_drive_id[] = "1XmplDriveFileId_abcdefghij-0123456";

static const ev_type_t *row_in(const ev_type_t *rows, size_t count, uint16_t type_id) {
    size_t row;
    for (row = 0; row < count; row++) {
        if (rows[row].id == type_id) return &rows[row];
    }
    return NULL;
}

const ev_type_t *invfx_row(uint16_t type_id) {
    const ev_type_t *found = row_in(invoices_types, invoices_n_types, type_id);
    if (found == NULL) found = row_in(notify_types, notify_n_types, type_id);
    if (found == NULL) found = row_in(payreq_types, payreq_n_types, type_id);
    if (found == NULL) found = row_in(club_root_types, club_root_n_types, type_id);
    return found;
}

ev_t invfx_ev(uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    memset(&event, 0, sizeof event);
    if (!ev_put(&event, invfx_row(type), payload, bytes)) memset(&event, 0xEE, sizeof event);
    event.h.corr = INVFX_CORR;
    event.h.mono_ms = INVFX_MONO_MS;
    return event;
}

ev_t invfx_tick_event(int64_t now_utc) {
    club_tick_t tick = {now_utc, INVFX_MONO_MS};
    return invfx_ev(CLUB_TICK, &tick, sizeof tick);
}

int32_t invfx_today(void) {
    return eutime_local_day(INVFX_NOW_UTC, CLUB_UTC_OFFSET_S);
}

int64_t invfx_noon_utc(int32_t day) {
    return (int64_t)day * INVFX_DAY_S + INVFX_NOON_S;
}

bool invfx_is(core_str_t text, const char *expected) {
    size_t length = strlen(expected);
    return text.len == length && (length == 0 || (text.ptr != NULL && memcmp(text.ptr, expected, length) == 0));
}

unsigned invfx_react(const invfx_world_t *world, const ev_t *command, ev_t *out) {
    const void *slices[5];
    rx_emit_t emit;
    slices[0] = &world->slice;
    slices[1] = &world->texts;
    slices[2] = &world->ledger;
    slices[3] = &world->notify;
    slices[4] = &world->payreq;
    emit.ev = out;
    emit.n = 0;
    emit.cap = INVFX_FACTS_CAP;
    invoices_react(slices, command, &emit);
    return emit.n;
}

void invfx_fold(invfx_world_t *world, const ev_t *fact) {
    invoices_fold(&world->slice, fact);
    invoices_texts_fold(&world->texts, fact);
}

unsigned invfx_run(invfx_world_t *world, uint16_t type, const void *payload, size_t bytes, ev_t *out) {
    ev_t command = invfx_ev(type, payload, bytes);
    unsigned emitted = invfx_react(world, &command, out);
    if (emitted == 1) invfx_fold(world, &out[0]);
    return emitted;
}

invoices_rejected_t invfx_rejected(const ev_t *event) {
    invoices_rejected_t rejected;
    memset(&rejected, 0xFF, sizeof rejected);
    if (!ev_get(event, invfx_row(INVOICES_REJECTED), &rejected, sizeof rejected)) rejected.reason = 0xFF;
    return rejected;
}

bool invfx_refused(unsigned emitted, const ev_t *out, uint8_t reason) {
    return emitted == 1 && out[0].h.type == INVOICES_REJECTED && invfx_rejected(&out[0]).reason == reason;
}

bool invfx_answered(unsigned emitted, const ev_t *out, uint16_t type) {
    return emitted == 1 && out[0].h.type == type;
}

void invfx_checksum(uint32_t seed, uint8_t checksum[INVOICES_CHECKSUM_BYTES]) {
    size_t position;
    for (position = 0; position < INVOICES_CHECKSUM_BYTES; position++) {
        checksum[position] = (uint8_t)((seed >> (8u * (position % 4u))) ^ (0x5Au + position));
    }
}

invoices_file_t invfx_file(uint32_t seed, int64_t seen_utc) {
    invoices_file_t file;
    memset(&file, 0, sizeof file);
    file.size = 20000u + seed;
    file.seen_utc = seen_utc;
    file.modified_utc = seen_utc - 3600;
    invfx_checksum(seed, file.checksum);
    file.mime = INVOICES_MIME_PDF;
    file.path_len = (uint8_t)strlen(invfx_path);
    file.drive_id_len = (uint8_t)strlen(invfx_drive_id);
    return file;
}

textparts_part_t invfx_part(uint32_t invoice, uint8_t field, const char *text, size_t part) {
    textparts_part_t made;
    memset(&made, 0, sizeof made);
    if (!textparts_make(core_str_from_cstr(text), part, &made)) memset(&made, 0xEE, sizeof made);
    club_id_from_u32(made.owner, invoice);
    made.field = field;
    return made;
}

bool invfx_send(invfx_world_t *world, uint32_t invoice, uint8_t field, const char *text) {
    size_t parts = textparts_count(core_str_from_cstr(text)), part;
    ev_t out[INVFX_FACTS_CAP];
    for (part = 0; part < parts; part++) {
        textparts_part_t piece = invfx_part(invoice, field, text, part);
        if (!invfx_answered(invfx_run(world, INVOICES_PUT_TEXT, &piece, sizeof piece, out), out, INVOICES_TEXT_SET)) {
            return false;
        }
    }
    return parts > 0;
}

uint32_t invfx_add_at(invfx_world_t *world, uint32_t seed, int64_t seen_utc) {
    invoices_file_t file = invfx_file(seed, seen_utc);
    ev_t out[INVFX_FACTS_CAP];
    uint32_t made;
    if (!invfx_answered(invfx_run(world, INVOICES_ADD_FILE, &file, sizeof file, out), out, INVOICES_FILE_ADDED)) {
        return 0;
    }
    made = world->slice.n_records;
    if (!invfx_send(world, made, INVOICES_FIELD_PATH, invfx_path)) return 0;
    if (!invfx_send(world, made, INVOICES_FIELD_DRIVE_ID, invfx_drive_id)) return 0;
    return made;
}

uint32_t invfx_add(invfx_world_t *world, uint32_t seed) {
    return invfx_add_at(world, seed, INVFX_NOW_UTC - 20 * INVFX_DAY_S);
}

invfx_words_t invfx_words(void) {
    invfx_words_t words = {invfx_supplier, invfx_eik, invfx_vat_no, invfx_iban, invfx_bic, invfx_number, NULL};
    return words;
}

invoices_reading_t invfx_reading(uint32_t invoice, int32_t issued_day, int32_t due_day) {
    invoices_reading_t reading;
    memset(&reading, 0, sizeof reading);
    reading.invoice = invoice;
    reading.issued_day = issued_day;
    reading.tax_day = issued_day;
    reading.due_day = due_day;
    reading.net_cents = INVFX_NET;
    reading.vat_cents = INVFX_VAT;
    reading.gross_cents = INVFX_GROSS;
    reading.currency = INVOICES_CURRENCY_EUR;
    reading.outcome = INVOICES_READ;
    reading.kind = INVOICES_KIND_INVOICE;
    reading.method = INVOICES_METHOD_BANK;
    memset(reading.confidence, INVFX_CONFIDENCE, sizeof reading.confidence);
    return reading;
}

static uint8_t length_of(const char *text) {
    return text == NULL ? 0 : (uint8_t)strlen(text);
}

static uint16_t code_bit(const char *text, uint8_t field) {
    return text == NULL ? 0 : (uint16_t)(1u << (field - 1u));
}

invoices_reading_t invfx_worded(const invoices_reading_t *reading, const invfx_words_t *words) {
    invoices_reading_t worded = *reading;
    worded.supplier_len = length_of(words->supplier);
    worded.number_len = length_of(words->number);
    worded.vat_no_len = length_of(words->vat_no);
    worded.note_len = length_of(words->note);
    worded.codes = (uint16_t)(code_bit(words->eik, INVOICES_FIELD_EIK) | code_bit(words->iban, INVOICES_FIELD_IBAN) |
                              code_bit(words->bic, INVOICES_FIELD_BIC));
    return worded;
}

invoices_reading_t invfx_correction(uint32_t invoice, uint16_t fields) {
    invoices_reading_t correction;
    memset(&correction, 0, sizeof correction);
    correction.invoice = invoice;
    correction.fields = fields;
    correction.person = INVFX_PERSON;
    correction.decided_utc = INVFX_NOW_UTC;
    return correction;
}

static bool send_if(invfx_world_t *world, uint32_t invoice, uint8_t field, const char *text) {
    return text == NULL || invfx_send(world, invoice, field, text);
}

bool invfx_send_words(invfx_world_t *world, uint32_t invoice, const invfx_words_t *words) {
    return send_if(world, invoice, INVOICES_FIELD_SUPPLIER, words->supplier) &&
           send_if(world, invoice, INVOICES_FIELD_NUMBER, words->number) &&
           send_if(world, invoice, INVOICES_FIELD_VAT_NO, words->vat_no) &&
           send_if(world, invoice, INVOICES_FIELD_READER_NOTE, words->note) &&
           send_if(world, invoice, INVOICES_FIELD_EIK, words->eik) &&
           send_if(world, invoice, INVOICES_FIELD_IBAN, words->iban) &&
           send_if(world, invoice, INVOICES_FIELD_BIC, words->bic);
}

bool invfx_read(invfx_world_t *world, const invoices_reading_t *reading, const invfx_words_t *words) {
    invoices_reading_t worded = invfx_worded(reading, words);
    ev_t out[INVFX_FACTS_CAP];
    unsigned emitted = invfx_run(world, INVOICES_PUT_READING, &worded, sizeof worded, out);
    return invfx_answered(emitted, out, INVOICES_READING_SET) && invfx_send_words(world, reading->invoice, words);
}

uint32_t invfx_invoice(invfx_world_t *world, uint32_t seed, int32_t issued_day, int32_t due_day) {
    uint32_t made = invfx_add(world, seed);
    invoices_reading_t reading = invfx_reading(made, issued_day, due_day);
    invfx_words_t words = invfx_words();
    if (made == 0 || !invfx_read(world, &reading, &words)) return 0;
    return made;
}

invoices_mark_t invfx_mark(uint32_t invoice, uint8_t note_len) {
    invoices_mark_t mark;
    memset(&mark, 0, sizeof mark);
    mark.invoice = invoice;
    mark.person = INVFX_PERSON;
    mark.decided_utc = INVFX_NOW_UTC;
    mark.verdict = INVOICES_VERDICT_NOT_INVOICE;
    mark.note_len = note_len;
    return mark;
}

invoices_payment_t invfx_payment(uint32_t invoice, uint8_t paid_by, uint32_t reference) {
    invoices_payment_t payment;
    memset(&payment, 0, sizeof payment);
    payment.invoice = invoice;
    payment.reference = reference;
    payment.person = INVFX_PERSON;
    payment.paid_by = paid_by;
    payment.decided_utc = INVFX_NOW_UTC;
    return payment;
}

uint32_t invfx_cash(invfx_world_t *world, int32_t night, int32_t amount_cents, uint8_t direction, uint8_t kind) {
    ledger_record_t *record;
    if (world->ledger.n_entries >= LEDGER_ENTRIES_CAP) return 0;
    record = &world->ledger.entries[world->ledger.n_entries];
    memset(record, 0, sizeof *record);
    record->night = night;
    record->amount_cents = amount_cents;
    record->recorded_by = INVFX_PERSON;
    record->recorded_utc = invfx_noon_utc(night);
    record->direction = direction;
    record->kind = kind;
    world->ledger.n_entries++;
    return world->ledger.n_entries;
}

void invfx_void_cash(invfx_world_t *world, uint32_t entry) {
    world->ledger.entries[entry - 1u].flags |= LEDGER_FLAG_VOIDED;
}

uint32_t invfx_request(invfx_world_t *world, uint8_t status) {
    payreq_record_t *record = &world->payreq.records[world->payreq.n_requests];
    memset(record, 0, sizeof *record);
    world->payreq.n_requests++;
    record->request = world->payreq.n_requests;
    record->requested_by = INVFX_PERSON;
    record->requested_utc = INVFX_NOW_UTC;
    record->amount_cents = INVFX_GROSS;
    record->due_day = invfx_today();
    record->status = status;
    return world->payreq.n_requests;
}

void invfx_set_request(invfx_world_t *world, uint32_t request, uint8_t status) {
    world->payreq.records[request - 1u].status = status;
}

static uint8_t world_status(const void *ctx, uint32_t request) {
    return (uint8_t)payreq_status(ctx, request, NULL);
}

invoices_requests_t invfx_requests(const invfx_world_t *world) {
    invoices_requests_t requests = {&world->payreq, world_status};
    return requests;
}

static uint8_t fake_status(const void *ctx, uint32_t request) {
    const invfx_fake_requests_t *fake = ctx;
    if (fake->calls != NULL) (*fake->calls)++;
    return request < INVFX_FAKE_REQUESTS ? fake->status[request] : INVOICES_REQUEST_UNKNOWN;
}

invoices_requests_t invfx_fake(const invfx_fake_requests_t *fake) {
    invoices_requests_t requests = {fake, fake_status};
    return requests;
}

static unsigned iban_remainder(const char *iban, size_t length) {
    unsigned remainder = 0;
    size_t position;
    for (position = 0; position < length; position++) {
        char letter = iban[(position + 4u) % length];
        if (letter >= 'A' && letter <= 'Z') {
            remainder = (remainder * 100u + (unsigned)(letter - 'A') + 10u) % IBAN_MODULUS;
        } else {
            remainder = (remainder * 10u + (unsigned)(letter - '0')) % IBAN_MODULUS;
        }
    }
    return remainder;
}

void invfx_make_iban(uint32_t number, char out[INVFX_IBAN_BYTES]) {
    size_t position;
    unsigned check;
    memcpy(out, "BG00XMPL", 8);
    for (position = 0; position < IBAN_DIGITS; position++) {
        out[8 + IBAN_DIGITS - 1u - position] = (char)('0' + number % 10u);
        number /= 10u;
    }
    out[INVFX_IBAN_BYTES - 1u] = 0;
    check = 98u - iban_remainder(out, INVFX_IBAN_BYTES - 1u);
    out[2] = (char)('0' + check / 10u);
    out[3] = (char)('0' + check % 10u);
}

unsigned invfx_tick(const invfx_world_t *world, int64_t now_utc, ev_t *out) {
    const void *slices[5];
    ev_t tick = invfx_tick_event(now_utc);
    rx_emit_t emit;
    slices[0] = &world->slice;
    slices[1] = &world->texts;
    slices[2] = &world->ledger;
    slices[3] = &world->notify;
    slices[4] = &world->payreq;
    emit.ev = out;
    emit.n = 0;
    emit.cap = INVOICES_RAISE_PER_TICK;
    invoices_tick(slices, &tick, &emit);
    return emit.n;
}

static void open_notice(invfx_world_t *world, const ev_t *raise) {
    const void *slices[2];
    ev_t opened[NOTIFY_MAX_EMIT];
    rx_emit_t emit;
    slices[0] = &world->notify;
    slices[1] = &world->notes;
    emit.ev = opened;
    emit.n = 0;
    emit.cap = NOTIFY_MAX_EMIT;
    notify_react(slices, raise, &emit);
    if (emit.n == 1) notify_fold(&world->notify, &opened[0]);
}

unsigned invfx_tick_open(invfx_world_t *world, int64_t now_utc, notify_raise_t *raised) {
    ev_t out[INVOICES_RAISE_PER_TICK];
    unsigned emitted = invfx_tick(world, now_utc, out);
    memset(raised, 0, sizeof *raised);
    if (emitted != 1) return emitted;
    if (!ev_get(&out[0], invfx_row(NOTIFY_RAISE), raised, sizeof *raised)) return 1000;
    open_notice(world, &out[0]);
    return emitted;
}
