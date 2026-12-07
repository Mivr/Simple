#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/euro/euro.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/shared/money_invoices/tests/money_invoices_model.h"

enum {
    POOL = 524288,
    RECORDS = 8192,
    IBANS = 1024,
    SLOT_COUNT = 7,
    MICRO = 1000000,
    BIT_SUPPLIER = 1,
    BIT_VAT = 2,
    BIT_NUMBER = 4,
    BIT_PATH = 8,
    BIT_DRIVE = 16,
    BIT_READER = 32,
    BIT_PERSON = 64,
    BIT_IBAN = 128
};

static money_invoices_slice image;

static const uint32_t slot_max[SLOT_COUNT] = {120, 14, 32, 255, 64, 160, 160};

void money_invoices_model_start(const money_invoices_slice *preset) {
    memcpy(&image, preset, sizeof image);
}

const money_invoices_slice *model_image(void) {
    return &image;
}

static void reject(void) {
    if (image.n_rejected != UINT32_MAX) image.n_rejected += 1;
}

static uint32_t held(void) {
    return image.n_records > RECORDS ? RECORDS : image.n_records;
}

static money_invoices_record *find(uint32_t invoice) {
    if (invoice < 1 || invoice > held()) return NULL;
    return &image.records[invoice - 1];
}

static uint32_t free_bytes(void) {
    return image.text_used >= POOL ? 0 : POOL - image.text_used;
}

static uint16_t refuse_text(money_invoices_text *ref, uint32_t slot) {
    ref->length = 0;
    if (image.n_refused != UINT32_MAX) image.n_refused += 1;
    return (uint16_t)(1u << slot);
}

static bool room_in_place(const money_invoices_text *ref, uint32_t length) {
    if (ref->capacity < length) return false;
    if (ref->offset > POOL) return false;
    return (uint32_t)ref->capacity <= POOL - ref->offset;
}

static uint16_t store_text(money_invoices_record *record, uint32_t slot, const unsigned char *bytes, uint32_t length) {
    money_invoices_text *ref = &record->text[slot];
    if (length == 0) {
        ref->length = 0;
        return 0;
    }
    if (!room_in_place(ref, length)) {
        if (free_bytes() < length) return refuse_text(ref, slot);
        ref->offset = image.text_used;
        ref->capacity = (uint16_t)length;
        image.text_used += length;
    }
    memcpy(image.pool + ref->offset, bytes, length);
    ref->length = (uint16_t)length;
    return 0;
}

static bool is_digit(char letter) {
    return letter >= '0' && letter <= '9';
}

static bool is_upper(char letter) {
    return letter >= 'A' && letter <= 'Z';
}

static bool tail_ok(uint32_t length, bool upper_digits, uint32_t from, const char *text) {
    for (uint32_t index = from; index < length; index++) {
        bool digit = is_digit(text[index]);
        if (upper_digits ? (!digit && !is_upper(text[index])) : !digit) return false;
    }
    return true;
}

static bool eik_shape(const char *text, uint32_t length) {
    return (length == 9 || length == 13) && tail_ok(length, false, 0, text);
}

static bool bic_shape(const char *text, uint32_t length) {
    if (length != 8 && length != 11) return false;
    for (uint32_t index = 0; index < 4; index++) {
        if (!is_upper(text[index])) return false;
    }
    return tail_ok(length, true, 4, text);
}

static bool iban_shape(const char *text, uint32_t length) {
    if (length < 15 || length > 34) return false;
    return is_upper(text[0]) && is_upper(text[1]) && is_digit(text[2]) && is_digit(text[3]) && tail_ok(length, true, 4, text);
}

static bool shape_ok(uint8_t field, const char *text, uint32_t length) {
    if (field == 2) return eik_shape(text, length);
    if (field == 5) return bic_shape(text, length);
    return iban_shape(text, length);
}

static uint32_t table_entry(const char *text, uint32_t length) {
    uint32_t count = image.n_ibans > IBANS ? IBANS : image.n_ibans;
    for (uint32_t entry = 0; entry < count; entry++) {
        if (image.ibans[entry].length == length && memcmp(image.ibans[entry].iban, text, length) == 0) return entry + 1;
    }
    return 0;
}

static bool put_iban(money_invoices_record *record, const char *text, uint32_t length) {
    uint32_t entry = table_entry(text, length);
    if (entry == 0) {
        if (image.n_ibans >= IBANS) return false;
        memset(&image.ibans[image.n_ibans], 0, sizeof image.ibans[0]);
        memcpy(image.ibans[image.n_ibans].iban, text, length);
        image.ibans[image.n_ibans].length = (uint8_t)length;
        image.n_ibans += 1;
        entry = image.n_ibans;
    }
    record->iban = (uint16_t)entry;
    return true;
}

static uint16_t put_code(money_invoices_record *record, uint8_t field, const char *text, uint32_t length) {
    bool stored = true;
    if (field == 2) memset(record->eik, 0, sizeof record->eik);
    if (field == 5) memset(record->bic, 0, sizeof record->bic);
    if (field == 4) record->iban = 0;
    if (length == 0) return 0;
    if (!shape_ok(field, text, length)) {
        stored = false;
    } else if (field == 2) {
        memcpy(record->eik, text, length);
    } else if (field == 5) {
        memcpy(record->bic, text, length);
    } else {
        stored = put_iban(record, text, length);
    }
    if (stored) return 0;
    reject();
    return field == 4 ? BIT_IBAN : 0;
}

static void replace_bits(money_invoices_record *record, uint16_t scope, uint16_t bits) {
    record->text_missing = (uint16_t)((record->text_missing & ~scope) | (bits & scope));
}

static uint16_t given_bits(uint8_t given) {
    uint16_t bits = 0;
    if (given & 1) bits |= BIT_SUPPLIER;
    if (given & 2) bits |= BIT_NUMBER;
    if (given & 4) bits |= BIT_VAT;
    if (given & 8) bits |= BIT_READER;
    if (given & 16) bits |= BIT_IBAN;
    return bits;
}

static int64_t seconds(int64_t time_us) {
    return time_us == INT64_MIN ? 0 : time_us / MICRO;
}

static void file_added(const model_fact *fact) {
    invoices_file_added event;
    const unsigned char *tail = fact->bytes + sizeof event;
    uint32_t tail_length = fact->length - (uint32_t)sizeof event;
    money_invoices_record *record;
    uint16_t missing = 0;
    memcpy(&event, fact->bytes, sizeof event);
    if (event.invoice >= 1 && event.invoice <= held()) return;
    if (image.n_records >= RECORDS || event.invoice != image.n_records + 1 || event.path_len > 255 ||
        event.drive_id_len > 64 || tail_length != (uint32_t)event.path_len + event.drive_id_len) {
        reject();
        return;
    }
    record = &image.records[image.n_records];
    memset(record, 0, sizeof *record);
    record->seen_utc = seconds(fact->time_us);
    record->modified_utc = event.modified_utc;
    memcpy(record->checksum, event.checksum, 16);
    record->size = event.size;
    record->mime = event.mime;
    record->reader_state = 1;
    if (event.text_missing & 1) missing |= BIT_PATH;
    if (event.text_missing & 2) missing |= BIT_DRIVE;
    missing |= store_text(record, 3, tail, event.path_len);
    missing |= store_text(record, 4, tail + event.path_len, event.drive_id_len);
    record->text_missing = missing;
    image.n_records += 1;
}

static bool reading_layout_ok(const invoices_reading_set *event, uint32_t length) {
    uint32_t total = (uint32_t)event->supplier_len + event->number_len + event->vat_no_len + event->note_len;
    if (event->supplier_len > 120 || event->number_len > 32 || event->vat_no_len > 14 || event->note_len > 160) return false;
    if (event->eik_len > 13 || event->bic_len > 11 || event->iban_len > 34) return false;
    return length - sizeof *event == total;
}

static void reading_values(money_invoices_record *record, const invoices_reading_set *event) {
    record->reader_state = event->outcome;
    record->issued_day = event->issued_day;
    record->tax_day = event->tax_day;
    record->due_day = event->due_day;
    record->net_cents = event->net_cents;
    record->vat_cents = event->vat_cents;
    record->gross_cents = event->gross_cents;
    record->currency = event->currency;
    record->kind = event->kind;
    record->method = event->method;
    record->flags = event->flags;
    record->review = event->review;
    memcpy(record->confidence, event->confidence, 16);
}

static uint16_t reading_texts(money_invoices_record *record, const invoices_reading_set *event, const unsigned char *tail) {
    uint16_t missing = store_text(record, 0, tail, event->supplier_len);
    tail += event->supplier_len;
    missing |= store_text(record, 2, tail, event->number_len);
    tail += event->number_len;
    missing |= store_text(record, 1, tail, event->vat_no_len);
    tail += event->vat_no_len;
    missing |= store_text(record, 5, tail, event->note_len);
    return missing;
}

static void reading_set(const model_fact *fact) {
    invoices_reading_set event;
    money_invoices_record *record;
    uint16_t missing;
    memcpy(&event, fact->bytes, sizeof event);
    record = find(event.invoice);
    if (record == NULL || !reading_layout_ok(&event, fact->length)) {
        reject();
        return;
    }
    reading_values(record, &event);
    missing = given_bits(event.text_missing);
    missing |= reading_texts(record, &event, fact->bytes + sizeof event);
    missing |= put_code(record, 2, event.eik, event.eik_len);
    missing |= put_code(record, 5, event.bic, event.bic_len);
    missing |= put_code(record, 4, event.iban, event.iban_len);
    replace_bits(record, BIT_SUPPLIER | BIT_NUMBER | BIT_VAT | BIT_READER | BIT_IBAN, missing);
}

static void correct_values(money_invoices_record *record, const invoices_corrected *event) {
    uint16_t fields = event->fields;
    if (fields & (1u << 6)) record->issued_day = event->issued_day;
    if (fields & (1u << 7)) record->tax_day = event->tax_day;
    if (fields & (1u << 8)) record->due_day = event->due_day;
    if (fields & (1u << 9)) record->net_cents = event->net_cents;
    if (fields & (1u << 10)) record->vat_cents = event->vat_cents;
    if (fields & (1u << 11)) record->gross_cents = event->gross_cents;
}

static void correct_number(money_invoices_record *record, const invoices_corrected *event) {
    uint16_t fields = event->fields;
    correct_values(record, event);
    if (fields & (1u << 12)) record->currency = event->currency;
    if (fields & (1u << 13)) record->method = event->method;
    if (fields & (1u << 14)) record->kind = event->kind;
    if (fields & (1u << 15)) record->flags = (uint8_t)((record->flags & ~1u) | (event->flags & 1u));
}

static uint16_t correct_texts(money_invoices_record *record, const invoices_corrected *event, const unsigned char *tail) {
    uint16_t refused = 0;
    if (event->fields & 1u) refused |= store_text(record, 0, tail, event->supplier_len);
    if (event->fields & (1u << 5)) refused |= store_text(record, 2, tail + event->supplier_len, event->number_len);
    if (event->fields & (1u << 2)) {
        refused |= store_text(record, 1, tail + event->supplier_len + event->number_len, event->vat_no_len);
    }
    return refused;
}

static uint16_t correct_codes(money_invoices_record *record, const invoices_corrected *event) {
    uint16_t refused = 0;
    if (event->fields & (1u << 1)) refused |= put_code(record, 2, event->eik, event->eik_len);
    if (event->fields & (1u << 4)) refused |= put_code(record, 5, event->bic, event->bic_len);
    if (event->fields & (1u << 3)) refused |= put_code(record, 4, event->iban, event->iban_len);
    return refused;
}

static uint16_t correction_scope(uint16_t fields) {
    uint16_t scope = 0;
    if (fields & 1u) scope |= BIT_SUPPLIER;
    if (fields & (1u << 5)) scope |= BIT_NUMBER;
    if (fields & (1u << 2)) scope |= BIT_VAT;
    if (fields & (1u << 3)) scope |= BIT_IBAN;
    return scope;
}

static bool correction_layout_ok(const invoices_corrected *event, uint32_t length) {
    uint32_t total = (uint32_t)event->supplier_len + event->number_len + event->vat_no_len;
    if (event->supplier_len > 120 || event->number_len > 32 || event->vat_no_len > 14) return false;
    if (event->iban_len > 34 || event->eik_len > 13 || event->bic_len > 11) return false;
    return length - sizeof *event == total;
}

static void corrected(const model_fact *fact) {
    invoices_corrected event;
    money_invoices_record *record;
    uint16_t missing;
    memcpy(&event, fact->bytes, sizeof event);
    record = find(event.invoice);
    if (record == NULL || !correction_layout_ok(&event, fact->length)) {
        reject();
        return;
    }
    correct_number(record, &event);
    missing = given_bits(event.text_missing);
    missing |= correct_texts(record, &event, fact->bytes + sizeof event);
    missing |= correct_codes(record, &event);
    replace_bits(record, correction_scope(event.fields), missing);
    record->corrected = (uint16_t)(record->corrected | event.fields);
    record->review = (uint16_t)(record->review & ~event.fields);
    record->verdict = 1;
    record->decided_by = event.person;
    record->decided_utc = seconds(fact->time_us);
    if (record->kind == 0 && !(event.fields & (1u << 14))) record->kind = 1;
}

static void text_set(const model_fact *fact) {
    invoices_text_set event;
    money_invoices_record *record;
    uint32_t slot = 7;
    static const uint8_t fields[SLOT_COUNT] = {1, 3, 6, 17, 18, 19, 20};
    memcpy(&event, fact->bytes, sizeof event);
    for (uint32_t index = 0; index < SLOT_COUNT; index++) {
        if (fields[index] == event.field) slot = index;
    }
    record = find(event.invoice);
    if (record == NULL || slot == 7 || event.text_bytes == 0 || event.text_bytes > slot_max[slot] ||
        fact->length - sizeof event != event.text_bytes) {
        reject();
        return;
    }
    replace_bits(record, (uint16_t)(1u << slot), store_text(record, slot, fact->bytes + sizeof event, event.text_bytes));
}

static void marked(const model_fact *fact) {
    invoices_marked event;
    money_invoices_record *record;
    uint16_t bits;
    memcpy(&event, fact->bytes, sizeof event);
    record = find(event.invoice);
    if (record == NULL || event.note_len > 160 || fact->length - sizeof event != event.note_len) {
        reject();
        return;
    }
    record->verdict = 2;
    record->decided_by = event.person;
    record->decided_utc = seconds(fact->time_us);
    bits = (event.text_missing & 1) ? BIT_PERSON : 0;
    bits |= store_text(record, 6, fact->bytes + sizeof event, event.note_len);
    replace_bits(record, BIT_PERSON, bits);
}

static void payment_set(const model_fact *fact) {
    invoices_payment_set event;
    money_invoices_record *record;
    uint16_t bits;
    memcpy(&event, fact->bytes, sizeof event);
    record = find(event.invoice);
    if (record == NULL || event.note_len > 160 || fact->length - sizeof event != event.note_len) {
        reject();
        return;
    }
    record->paid_by = event.paid_by;
    record->paid_ref = event.reference;
    if (event.paid_by != 3) return;
    bits = (event.text_missing & 1) ? BIT_PERSON : 0;
    bits |= store_text(record, 6, fact->bytes + sizeof event, event.note_len);
    replace_bits(record, BIT_PERSON, bits);
}

static bool fixed_fits(const model_fact *fact) {
    switch (fact->kind) {
    case INVOICES_FILE_ADDED: return fact->length >= sizeof(invoices_file_added);
    case INVOICES_READING_SET: return fact->length >= sizeof(invoices_reading_set);
    case INVOICES_CORRECTED: return fact->length >= sizeof(invoices_corrected);
    case INVOICES_TEXT_SET: return fact->length >= sizeof(invoices_text_set);
    case INVOICES_MARKED: return fact->length >= sizeof(invoices_marked);
    case INVOICES_PAYMENT_SET: return fact->length >= sizeof(invoices_payment_set);
    case INVOICES_REJECTED: return fact->length >= sizeof(invoices_rejected);
    default: return false;
    }
}

void money_invoices_model_apply(const model_fact *fact) {
    if (!fixed_fits(fact)) return;
    switch (fact->kind) {
    case INVOICES_FILE_ADDED: file_added(fact); break;
    case INVOICES_READING_SET: reading_set(fact); break;
    case INVOICES_CORRECTED: corrected(fact); break;
    case INVOICES_TEXT_SET: text_set(fact); break;
    case INVOICES_MARKED: marked(fact); break;
    case INVOICES_PAYMENT_SET: payment_set(fact); break;
    default: reject(); break;
    }
}

uint8_t model_state(uint32_t invoice) {
    const money_invoices_record *record = find(invoice);
    if (record == NULL) return 0;
    if (record->verdict == 2) return 4;
    if (record->verdict == 1 || record->corrected != 0) return 2;
    return record->reader_state;
}

int32_t model_due_day(uint32_t invoice) {
    const money_invoices_record *record = find(invoice);
    int64_t due;
    if (record == NULL) return 0;
    if (record->due_day != 0) return record->due_day;
    if (record->issued_day == 0) return 0;
    due = (int64_t)record->issued_day + 14;
    return due > INT32_MAX ? INT32_MAX : (int32_t)due;
}

int64_t money_invoices_model_gross(uint32_t invoice) {
    const money_invoices_record *record = find(invoice);
    int64_t euro = 0;
    if (model_state(invoice) != 2 || !euro_from_cents(record->gross_cents, record->currency, &euro)) return 0;
    return record->kind == 2 && euro > 0 ? -euro : euro;
}

static bool link_is_live(const money_invoices_record *record, const money_invoices_link *link) {
    if (record->paid_by == 1) return link->request_status == 1 || link->request_status == 2;
    if (record->paid_by == 2) return link->entry_live != 0;
    return record->paid_by == 3;
}

uint8_t money_invoices_model_pay_state(uint32_t invoice, const money_invoices_link *link) {
    const money_invoices_record *record = find(invoice);
    if (model_state(invoice) != 2 || record->kind == 2) return 0;
    if (link_is_live(record, link)) {
        return record->paid_by == 1 && link->request_status == 1 ? 2 : 3;
    }
    return (record->flags & 1) != 0 ? 3 : 1;
}

bool model_should_notify(uint32_t invoice, int32_t today, const money_invoices_link *link) {
    const money_invoices_record *record = find(invoice);
    int32_t due = model_due_day(invoice);
    if (model_state(invoice) != 2 || (record->kind != 1 && record->kind != 3)) return false;
    if (due == 0 || today <= due) return false;
    if (due < eutime_local_day(record->seen_utc, 7200) || (int64_t)today > (int64_t)due + 60) return false;
    return money_invoices_model_pay_state(invoice, link) == 1;
}

bool model_totals_differ(uint32_t invoice) {
    const money_invoices_record *record = find(invoice);
    int64_t difference;
    if (model_state(invoice) != 2) return false;
    if (record->net_cents == 0 || record->vat_cents == 0 || record->gross_cents == 0) return false;
    difference = (int64_t)record->net_cents + record->vat_cents - record->gross_cents;
    return difference > 2 || difference < -2;
}
