#include "systems/money/invoices/view_files/tests/view_files_bench.h"

#include <stdio.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"

enum { FOLD_BYTES = 1024, WORD_BYTES = 64 };

static const ev_fold *fold_of(uint16_t kind) {
    const ev_selector *selector = &money_invoices_module.selectors[0];
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) return &selector->folds[index];
    }
    return NULL;
}

bool vfb_fold_raw(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *tail) {
    static _Alignas(8) unsigned char payload[FOLD_BYTES];
    const ev_fold *fold = fold_of(kind);
    uint32_t tail_bytes = tail == NULL ? 0u : (uint32_t)strlen(tail);
    uint32_t rejected = vfb_invoices()->n_rejected;
    uint32_t refused = vfb_invoices()->n_refused;
    ev_head head = {.kind = kind, .seq = 1, .time_us = vfb_time_us(), .len = fixed_bytes + tail_bytes};
    if (fold == NULL || head.len > sizeof payload) return false;
    memcpy(payload, fixed, fixed_bytes);
    if (tail_bytes > 0u) memcpy(payload + fixed_bytes, tail, tail_bytes);
    if (evcat_layout(fold->entry, payload, head.len) != EVCAT_VALID) return false;
    fold->fold(vfb_invoices(), &head, payload);
    return vfb_invoices()->n_rejected == rejected && vfb_invoices()->n_refused == refused;
}

static bool fold_parts(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *const *parts) {
    static char tail[FOLD_BYTES];
    size_t used = 0;
    memset(tail, 0, sizeof tail);
    for (uint32_t index = 0; parts[index] != NULL; index++) {
        size_t length = strlen(parts[index]);
        if (used + length >= sizeof tail) return false;
        memcpy(tail + used, parts[index], length);
        used += length;
    }
    return vfb_fold_raw(kind, fixed, fixed_bytes, tail);
}

static int hex_value(char symbol) {
    if (symbol >= '0' && symbol <= '9') return symbol - '0';
    if (symbol >= 'a' && symbol <= 'f') return symbol - 'a' + 10;
    if (symbol >= 'A' && symbol <= 'F') return symbol - 'A' + 10;
    return 0;
}

static void checksum_of(const vfb_file *file, uint8_t checksum[INVOICES_CHECKSUM_BYTES]) {
    memset(checksum, 0, INVOICES_CHECKSUM_BYTES);
    if (file->md5 != NULL && strlen(file->md5) == 2u * INVOICES_CHECKSUM_BYTES) {
        for (size_t index = 0; index < INVOICES_CHECKSUM_BYTES; index++) {
            checksum[index] = (uint8_t)(hex_value(file->md5[2u * index]) * 16 + hex_value(file->md5[2u * index + 1u]));
        }
        return;
    }
    for (uint32_t index = 0; index < 4u; index++) checksum[INVOICES_CHECKSUM_BYTES - 1u - index] = (uint8_t)(file->seed >> (8u * index));
}

uint32_t vfb_add_file(const vfb_file *file) {
    invoices_file_added made = {.invoice = vfb_invoices()->n_records + 1u, .size = file->size != 0u ? file->size : 1000u + file->seed,
                                .modified_utc = file->modified_utc, .mime = file->mime == 0 ? INVOICES_MIME_PDF : file->mime,
                                .path_len = (uint16_t)strlen(file->path), .drive_id_len = (uint16_t)strlen(file->drive_id)};
    const char *const parts[] = {file->path, file->drive_id, NULL};
    checksum_of(file, made.checksum);
    return fold_parts(INVOICES_FILE_ADDED, &made, sizeof made, parts) ? made.invoice : 0u;
}

uint32_t vfb_filler(uint32_t seed) {
    char path[WORD_BYTES];
    char drive_id[WORD_BYTES];
    vfb_file file = {.seed = seed, .path = path, .drive_id = drive_id};
    (void)snprintf(path, sizeof path, "inbox/filler_%u.pdf", (unsigned)seed);
    (void)snprintf(drive_id, sizeof drive_id, "1Fill%08X", (unsigned)seed);
    return vfb_add_file(&file);
}

bool vfb_fillers(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (vfb_filler(0x10000000u + vfb_invoices()->n_records) == 0u) return false;
    }
    return true;
}

vfb_reading vfb_reading_of(uint32_t invoice, const char *eik, const char *issue_date, int32_t gross_cents) {
    vfb_reading reading = {.invoice = invoice, .eik = eik, .issued_day = vfb_day(issue_date), .gross_cents = gross_cents,
                           .currency = MONEY_INVOICES_CURRENCY_EUR, .outcome = INVOICES_READ, .kind = INVOICES_KIND_INVOICE};
    return reading;
}

static size_t put_code(char *target, size_t capacity, const char *code) {
    size_t length = code == NULL ? 0u : strlen(code);
    if (length > capacity) length = capacity;
    if (length > 0u) memcpy(target, code, length);
    return length;
}

bool vfb_read(const vfb_reading *reading) {
    invoices_reading_set made = {.invoice = reading->invoice, .issued_day = reading->issued_day, .tax_day = reading->tax_day,
                                 .due_day = reading->due_day, .net_cents = reading->net_cents, .vat_cents = reading->vat_cents,
                                 .gross_cents = reading->gross_cents, .currency = reading->currency, .review = reading->review,
                                 .outcome = reading->outcome, .kind = reading->kind, .method = reading->method,
                                 .flags = reading->flags};
    char supplier[WORD_BYTES];
    char number[WORD_BYTES];
    const char *const parts[] = {reading->supplier != NULL ? reading->supplier : supplier,
                                 reading->number != NULL ? reading->number : number,
                                 reading->vat_no == NULL ? "" : reading->vat_no, reading->note == NULL ? "" : reading->note, NULL};
    (void)snprintf(supplier, sizeof supplier, "Supplier %u", (unsigned)reading->invoice);
    (void)snprintf(number, sizeof number, "N%u", (unsigned)reading->invoice);
    made.supplier_len = (uint16_t)strlen(parts[0]);
    made.number_len = (uint16_t)strlen(parts[1]);
    made.vat_no_len = (uint16_t)strlen(parts[2]);
    made.note_len = (uint16_t)strlen(parts[3]);
    made.eik_len = (uint8_t)put_code(made.eik, sizeof made.eik, reading->eik);
    made.bic_len = (uint8_t)put_code(made.bic, sizeof made.bic, reading->bic);
    made.iban_len = (uint8_t)put_code(made.iban, sizeof made.iban, reading->iban);
    memcpy(made.confidence, reading->confidence, sizeof made.confidence);
    return fold_parts(INVOICES_READING_SET, &made, sizeof made, parts);
}

uint32_t vfb_invoice(uint32_t seed, const char *eik, const char *issue_date, int32_t gross_cents) {
    uint32_t invoice = vfb_filler(seed);
    vfb_reading reading = vfb_reading_of(invoice, eik, issue_date, gross_cents);
    if (invoice == 0u || !vfb_read(&reading)) return 0u;
    return invoice;
}

bool vfb_correct(const vfb_correction *correction) {
    invoices_corrected made = {.invoice = correction->invoice, .person = correction->person != 0u ? correction->person : VFB_ANA, .fields = correction->fields,
                               .gross_cents = correction->gross_cents, .kind = correction->kind,
                               .issued_day = correction->issued_day, .method = correction->method, .flags = correction->flags,
                               .text_missing = correction->text_missing};
    const char *const parts[] = {correction->supplier == NULL ? "" : correction->supplier,
                                 correction->number == NULL ? "" : correction->number, "", NULL};
    made.supplier_len = (uint16_t)strlen(parts[0]);
    made.number_len = (uint16_t)strlen(parts[1]);
    made.iban_len = (uint8_t)put_code(made.iban, sizeof made.iban, correction->iban);
    return fold_parts(INVOICES_CORRECTED, &made, sizeof made, parts);
}

bool vfb_mark(uint32_t invoice, uint32_t person, const char *note) {
    invoices_marked made = {.invoice = invoice, .person = person, .note_len = (uint16_t)strlen(note)};
    return vfb_fold_raw(INVOICES_MARKED, &made, sizeof made, note);
}

bool vfb_pay(uint32_t invoice, uint8_t paid_by, uint32_t reference, const char *note) {
    invoices_payment_set made = {.invoice = invoice, .reference = reference, .person = VFB_BORIS, .paid_by = paid_by,
                                 .note_len = note == NULL ? 0u : (uint16_t)strlen(note)};
    return vfb_fold_raw(INVOICES_PAYMENT_SET, &made, sizeof made, note);
}

bool vfb_text_set(uint32_t invoice, uint8_t field, const char *text) {
    invoices_text_set made = {.invoice = invoice, .field = field, .text_bytes = (uint16_t)strlen(text)};
    return vfb_fold_raw(INVOICES_TEXT_SET, &made, sizeof made, text);
}

money_invoices_record *vfb_record(uint32_t invoice) {
    if (invoice == 0u || invoice > vfb_invoices()->n_records || invoice > MONEY_INVOICES_CAP) return NULL;
    return &vfb_invoices()->records[invoice - 1u];
}

uint32_t vfb_cash(const vfb_cash_entry *made) {
    uint32_t entry = vfb_ledger()->n_entries + 1u;
    size_t length = strlen(made->counterparty);
    money_ledger_shared_record *record;
    if (entry > LEDGER_SHARED_ENTRIES_CAP || vfb_ledger()->pool_used + length > LEDGER_SHARED_TEXT_POOL) return 0u;
    record = &vfb_ledger()->entries[entry - 1u];
    *record = (money_ledger_shared_record){.night = made->night, .amount_cents = made->cents, .recorded_by = VFB_BORIS,
                                           .direction = made->direction, .kind = made->kind, .category = 1};
    vfb_ledger()->entry_text[entry - 1u] = (money_ledger_shared_text){.offset = vfb_ledger()->pool_used,
                                                                       .counterparty_len = (uint8_t)length,
                                                                       .state = LEDGER_SHARED_TEXT_STORED};
    memcpy(&vfb_ledger()->pool[vfb_ledger()->pool_used], made->counterparty, length);
    vfb_ledger()->pool_used += (uint32_t)length;
    vfb_ledger()->n_entries = entry;
    return entry;
}

bool vfb_void_cash(uint32_t entry) {
    if (entry == 0u || entry > vfb_ledger()->n_entries) return false;
    vfb_ledger()->entries[entry - 1u].flags |= LEDGER_SHARED_FLAG_VOIDED;
    return true;
}

uint32_t vfb_request(uint8_t status) {
    uint32_t request = vfb_bank()->n_requests + 1u;
    if (request > MONEY_BANK_REQUESTS_CAP) return 0u;
    vfb_bank()->request[request - 1u] = (money_bank_request){.request = request, .status = status, .amount_cents = 1000};
    vfb_bank()->n_requests = request;
    return request;
}

bool vfb_set_request(uint32_t request, uint8_t status) {
    if (request == 0u || request > vfb_bank()->n_requests) return false;
    vfb_bank()->request[request - 1u].status = status;
    return true;
}

bool vfb_person(uint32_t number, const char *name) {
    money_venue_person *person;
    if (number == 0u || number > PEOPLE_CAP || strlen(name) >= sizeof person->name) return false;
    person = &vfb_venue()->people.person[number - 1u];
    memset(person, 0, sizeof *person);
    person->number = number;
    person->active = 1;
    memcpy(person->name, name, strlen(name));
    if (vfb_venue()->people.n_people < number) vfb_venue()->people.n_people = number;
    return true;
}

bool vfb_seed_people(void) {
    return vfb_person(VFB_ANA, "Ana Petrova") && vfb_person(VFB_BORIS, "Boris Kolev") &&
           vfb_person(VFB_VERA, "\xD0\x92\xD0\xB5\xD1\x80\xD0\xB0 \xD0\x98\xD0\xB2\xD0\xB0\xD0\xBD\xD0\xBE\xD0\xB2\xD0\xB0");
}

