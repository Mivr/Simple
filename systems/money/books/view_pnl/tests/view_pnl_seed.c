#include <stddef.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_pnl/tests/view_pnl_bench.h"
#include "systems/money/foreign/money_foreign.h"

enum {
    MICROSECONDS = 1000000,
    COPY_BYTES = 4096,
    SECONDS_A_DAY = 86400,
    NOON_S = 43200,
    PERSON = 41,
    EVENT_STARTS_AFTER_S = 36000,
    EVENT_HOURS_S = 21600,
    RECEIPT_AT_S = 39600,
    EVENT_MARK = 0x4D,
    POSITION = 1,
    POS_BASE = 10,
    FIRST_SEQ = 100,
    FIRST_TIME_S = 1793966400
};

typedef struct vp_target {
    const ev_module *module;
    void *state;
} vp_target;

static uint64_t next_seq;
static int64_t fold_time_s;

void vp_seed_reset(void) {
    next_seq = FIRST_SEQ;
    fold_time_s = FIRST_TIME_S;
}

static bool fold_into(const vp_target *target, uint16_t kind, const void *payload, uint32_t length) {
    static _Alignas(8) unsigned char copy[COPY_BYTES];
    ev_head head = {.len = length, .kind = kind, .seq = next_seq++, .time_us = fold_time_s * MICROSECONDS};
    if (length > sizeof copy) return false;
    memcpy(copy, payload, length);
    for (uint16_t index = 0; index < target->module->selector_count; index++) {
        const ev_selector *selector = &target->module->selectors[index];
        for (uint16_t fold = 0; fold < selector->fold_count; fold++) {
            if (selector->folds[fold].kind != kind || length < selector->folds[fold].least) continue;
            selector->folds[fold].fold((unsigned char *)target->state + selector->offset, &head, copy);
            return true;
        }
    }
    return false;
}

bool vp_class(const char *eik, uint8_t class_kind) {
    books_monthend_class_set entry;
    memset(&entry, 0, sizeof entry);
    memcpy(entry.eik, eik, strlen(eik));
    entry.supplier_class = class_kind;
    entry.person = PERSON;
    return fold_into(&(vp_target){&monthend_module, vp_months()}, BOOKS_MONTHEND_CLASS_SET, &entry, sizeof entry);
}

bool vp_close(const char *month, int64_t decided_s, bool with_figures) {
    books_monthend_closed closing;
    monthcheck_inputs inputs = vp_inputs();
    memset(&closing, 0, sizeof closing);
    closing.month_day = vp_day(month);
    closing.person = PERSON;
    if (with_figures && !monthcheck_figures(&inputs, closing.month_day, &closing.figures)) return false;
    fold_time_s = decided_s;
    return fold_into(&(vp_target){&monthend_module, vp_months()}, BOOKS_MONTHEND_CLOSED, &closing, sizeof closing) &&
           monthend_month_closed(vp_months(), closing.month_day);
}

static void put_supplier(money_invoices_slice *slice, money_invoices_record *record, const char *text) {
    size_t length = text == NULL ? 0 : strlen(text);
    if (length == 0) return;
    memcpy(slice->pool + slice->text_used, text, length);
    record->text[MONEY_INVOICES_SLOT_SUPPLIER] = (money_invoices_text){
        .offset = slice->text_used, .length = (uint16_t)length, .capacity = (uint16_t)length};
    slice->text_used += (uint32_t)length;
}

uint32_t vp_invoice(const vp_invoice_seed *seed) {
    money_invoices_slice *slice = vp_invoices();
    money_invoices_record *record;
    if (slice->n_records >= MONEY_INVOICES_CAP) return 0;
    record = &slice->records[slice->n_records];
    memset(record, 0, sizeof *record);
    record->reader_state = INVOICES_READ;
    record->kind = seed->kind;
    record->currency = seed->currency;
    record->net_cents = seed->net_cents;
    record->gross_cents = seed->gross_cents;
    record->tax_day = vp_day(seed->tax_day);
    record->issued_day = vp_day(seed->issued_day);
    record->seen_utc = (int64_t)(record->issued_day != 0 ? record->issued_day : vp_day("2026-11-20")) * SECONDS_A_DAY + NOON_S;
    if (seed->eik != NULL) memcpy(record->eik, seed->eik, strlen(seed->eik));
    put_supplier(slice, record, seed->supplier);
    slice->n_records++;
    return slice->n_records;
}

static uint32_t open_match(recon_matches *matches, int32_t month) {
    recon_match *held = &matches->matches[matches->n_matches];
    memset(held, 0, sizeof *held);
    held->flags = RECON_MATCH_BALANCED;
    held->month_day = month;
    matches->n_matches++;
    return matches->n_matches;
}

static void add_member(recon_matches *matches, uint32_t match, const recon_member *given) {
    recon_member *member = &matches->members[matches->n_members];
    recon_match *owner = &matches->matches[match - 1u];
    *member = *given;
    member->match = match;
    matches->n_members++;
    if (owner->first == 0) owner->first = matches->n_members;
    if (owner->last != 0) matches->members[owner->last - 1u].next = matches->n_members;
    owner->last = matches->n_members;
    owner->n_members++;
}

uint32_t vp_reason(const char *month, uint8_t reason, uint8_t undocumented, int64_t cents) {
    recon_matches *matches = vp_matches();
    uint32_t match = open_match(matches, vp_day(month));
    recon_member given = {.kind = BOOKS_MEMBER_REASON, .reason = reason, .undocumented = undocumented,
                          .amount_cents = cents};
    add_member(matches, match, &given);
    return match;
}

uint32_t vp_invoice_member(const char *month, uint32_t invoice, int64_t cents) {
    recon_matches *matches = vp_matches();
    uint32_t match = open_match(matches, vp_day(month));
    recon_member given = {.kind = BOOKS_MEMBER_INVOICE, .ref = invoice, .amount_cents = cents};
    add_member(matches, match, &given);
    return match;
}

static void put_text(char *field, size_t capacity, uint8_t *length, const char *text) {
    size_t size = strlen(text) < capacity ? strlen(text) : capacity;
    memset(field, 0, capacity);
    memcpy(field, text, size);
    *length = (uint8_t)size;
}

uint8_t vp_device(uint8_t register_kind, uint8_t mirror, const char *from) {
    books_fiscal_device_set device;
    char serial[] = "DT000770";
    char label[] = "till0";
    memset(&device, 0, sizeof device);
    device.device = (uint8_t)(vp_fiscal()->n_devices + 1u);
    serial[sizeof serial - 2u] = (char)('0' + device.device);
    label[sizeof label - 2u] = (char)('0' + device.device);
    device.register_kind = register_kind;
    device.mirror = mirror;
    device.pos_register = mirror == BOOKS_MIRROR_POS ? (uint16_t)(device.device + POS_BASE) : 0;
    device.vendor = mirror == BOOKS_MIRROR_POS ? BOOKS_VENDOR_DAISY : BOOKS_VENDOR_DATECS;
    device.from_day = vp_day(from);
    put_text(device.label, sizeof device.label, &device.label_len, label);
    put_text(device.serial, sizeof device.serial, &device.serial_len, serial);
    put_text(device.memory, sizeof device.memory, &device.memory_len, "50000101");
    if (!fold_into(&(vp_target){&fiscal_module, vp_fiscal()}, BOOKS_FISCAL_DEVICE_SET, &device, sizeof device)) return 0;
    return vp_fiscal()->n_devices == device.device ? device.device : 0;
}

bool vp_report(const vp_report_seed *seed) {
    books_fiscal_report_set report;
    uint32_t rejected = vp_fiscal()->n_rejected;
    memset(&report, 0, sizeof report);
    report.device = seed->device;
    report.kind = seed->kind;
    report.currency = FISCAL_EURO;
    report.month_day = vp_day(seed->month);
    report.file = seed->source == BOOKS_REPORT_PRINTED ? 7u : 0u;
    report.source = seed->source;
    memcpy(report.amounts, seed->amounts, sizeof report.amounts);
    if (seed->kind == BOOKS_REPORT_VAT) report.rates[FISCAL_GROUP_B] = FISCAL_RATE_STANDARD;
    if (!fold_into(&(vp_target){&fiscal_module, vp_fiscal()}, BOOKS_FISCAL_REPORT_SET, &report, sizeof report)) return false;
    return vp_fiscal()->n_rejected == rejected;
}

bool vp_receipt(const char *night, uint8_t reg, int32_t cash, int32_t card) {
    money_sales_receipt receipt;
    const money_sales_shared_sales *sales = vp_sales();
    memset(&receipt, 0, sizeof receipt);
    receipt.receipt = sales->kept_next + sales->n_kept + 1u;
    receipt.night = vp_day(night);
    receipt.complete_utc = eutime_night_start_utc(receipt.night, MONTHCHECK_UTC_OFFSET_S) + RECEIPT_AT_S;
    receipt.cash_cents = cash;
    receipt.card_cents = card;
    receipt.reg = reg;
    receipt.status = MONEY_RECEIPT_COMPLETE;
    receipt.kind = MONEY_RECEIPT_SALE;
    if (!fold_into(&(vp_target){&money_sales_shared_module, vp_sales()}, MONEY_SALES_RECEIPT_SET, &receipt, sizeof receipt)) return false;
    return money_sales_shared_receipt(sales, receipt.receipt) != NULL;
}

static void event_id(int32_t night, uint8_t identity[MONEY_VENUE_ID_BYTES]) {
    memset(identity, 0, MONEY_VENUE_ID_BYTES);
    memcpy(identity, &night, sizeof night);
    identity[MONEY_VENUE_ID_BYTES - 1u] = EVENT_MARK;
}

static bool ensure_event(int32_t night) {
    calendar_event_set core;
    memset(&core, 0, sizeof core);
    event_id(night, core.event_id);
    if (money_venue_event_of(vp_venue(), core.event_id) != NULL) return true;
    core.start_utc = eutime_night_start_utc(night, MONTHCHECK_UTC_OFFSET_S) + EVENT_STARTS_AFTER_S;
    core.end_utc = core.start_utc + EVENT_HOURS_S;
    core.brand = 1;
    core.status = 1;
    core.kind = 1;
    return fold_into(&(vp_target){&money_venue_module, vp_venue()}, MONEY_FOREIGN_CALENDAR_EVENT_SET, &core, sizeof core) &&
           money_venue_event_of(vp_venue(), core.event_id) != NULL;
}

bool vp_shift(const char *night, uint32_t person, int32_t pay) {
    staff_shift_row row;
    int32_t day = vp_day(night);
    if (!ensure_event(day)) return false;
    memset(&row, 0, sizeof row);
    event_id(day, row.event);
    row.position = POSITION;
    row.slot = 1;
    row.flags = STAFF_ROW_ADDED | STAFF_ROW_TIMES_FIXED | STAFF_ROW_PAY_FIXED;
    row.person = person;
    row.pay_cents = pay;
    return fold_into(&(vp_target){&money_venue_module, vp_venue()}, MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, &row, sizeof row);
}

bool vp_bank_night(const char *night, int64_t amount_cents, int64_t other_cents) {
    money_bank_bank *bank = vp_bank();
    money_bank_night *held;
    if (bank->n_nights >= MONEY_BANK_NIGHTS_CAP) return false;
    held = &bank->night[bank->n_nights];
    memset(held, 0, sizeof *held);
    held->night = vp_day(night);
    held->amount_cents = amount_cents;
    held->other_cents = other_cents;
    bank->n_nights++;
    return true;
}

