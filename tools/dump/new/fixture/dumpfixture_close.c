#include <string.h>

#include "tools/convert/books/old/old_books.h"
#include "tools/convert/front/old/old_notify.h"
#include "tools/dump/new/fixture/dumpfixture.h"

enum {
    REGISTER_BAR = 2,
    VENDOR_DATECS = 1,
    MIRROR_POS = 1,
    SOURCE_PRINTED = 1,
    REPORT_PAYMENTS = 1,
    REPORT_VAT = 2,
    PAY_CASH = 0,
    PAY_CARD = 1,
    PAY_TOTAL = 3,
    GROUP_B = 1,
    RATE_STANDARD = 2000,
    FISCAL_BAD_DATE = 2,
    MONTHEND_NOT_MARKED = 8,
    ITEM_PACKAGE_SENT = 9,
    CONFIRM = 1,
    CLASS_UTILITIES = 3,
    EURO = 978,
    RECORDER = 3,
    DECIDER = 4,
    FIRST_Z = 10,
    LAST_Z = 40,
    MONTH_BYTES = 4,
    BYTE_BITS = 8,
    CLOSES_AT = 4,
    PAYMENT_OVERDUE = 0x0C01,
    CARD_GAP = 0x0C02,
    INVOICE_UNPAID = 0x0E01,
    STATEMENT_MISSING = 0x1001,
    UNMATCHED = 0x1003,
    CLOSED_CHANGED = 0x1005
};

static void device(uint8_t number, const char *serial) {
    old_fiscal_device_t payload;
    memset(&payload, 0, sizeof payload);
    payload.device = number;
    payload.register_kind = REGISTER_BAR;
    payload.pos_register = 2;
    payload.from_day = FIXTURE_FIRST_DAY - 400;
    payload.vendor = VENDOR_DATECS;
    payload.mirror = MIRROR_POS;
    payload.serial_len = (uint8_t)strlen(serial);
    memcpy(payload.serial, serial, strlen(serial));
    payload.label_len = 3;
    memcpy(payload.label, "bar", 3);
    fixture_fact(OLD_FISCAL_DEVICE_SET, &payload, sizeof payload);
}

static void report(uint8_t number, uint8_t kind, int64_t cash, int64_t card) {
    old_fiscal_report_t payload;
    memset(&payload, 0, sizeof payload);
    payload.device = number;
    payload.kind = kind;
    payload.currency = EURO;
    payload.month_day = FIXTURE_FIRST_MONTH;
    payload.source = SOURCE_PRINTED;
    payload.first_z = FIRST_Z;
    payload.last_z = LAST_Z;
    payload.z_count = LAST_Z - FIRST_Z + 1;
    payload.amounts[PAY_CASH] = cash;
    payload.amounts[PAY_CARD] = card;
    payload.amounts[PAY_TOTAL] = cash + card;
    if (kind == REPORT_VAT) payload.rates[GROUP_B] = RATE_STANDARD;
    fixture_fact(OLD_FISCAL_REPORT_SET, &payload, sizeof payload);
}

static void fiscal_rejected(int32_t month) {
    old_fiscal_rejected_t payload;
    memset(&payload, 0, sizeof payload);
    payload.month_day = month;
    payload.command = OLD_FISCAL_PUT_REPORT;
    payload.reason = FISCAL_BAD_DATE;
    fixture_fact(OLD_FISCAL_REJECTED, &payload, sizeof payload);
}

static void mark(int32_t month, uint8_t item, uint8_t action, const char *note) {
    old_monthend_mark_t payload;
    memset(&payload, 0, sizeof payload);
    payload.month_day = month;
    payload.item = item;
    payload.action = action;
    payload.person = RECORDER;
    payload.decided_utc = FIXTURE_FIRST_TIME;
    memcpy(payload.note, note, strlen(note));
    fixture_fact(OLD_MONTHEND_MARKED, &payload, sizeof payload);
}

static void close_month(int32_t month, int64_t bank_net, int64_t cash_net) {
    old_monthend_close_t payload;
    memset(&payload, 0, sizeof payload);
    payload.month_day = month;
    payload.person = DECIDER;
    payload.decided_utc = FIXTURE_FIRST_TIME + 900;
    payload.figures.bank_net_cents = bank_net;
    payload.figures.cash_net_cents = cash_net;
    payload.figures.receipts_cents = bank_net + cash_net;
    fixture_fact(OLD_MONTHEND_CLOSED, &payload, sizeof payload);
}

static void month_rest(int32_t month) {
    old_monthend_class_t entry;
    old_monthend_rejected_t rejected;
    memset(&entry, 0, sizeof entry);
    memcpy(entry.eik, "100000001", 9);
    entry.class_kind = CLASS_UTILITIES;
    entry.person = RECORDER;
    fixture_fact(OLD_MONTHEND_CLASS_SET, &entry, sizeof entry);
    memset(&rejected, 0, sizeof rejected);
    rejected.month_day = month;
    rejected.command = OLD_MONTHEND_CLOSE;
    rejected.reason = MONTHEND_NOT_MARKED;
    fixture_fact(OLD_MONTHEND_REJECTED, &rejected, sizeof rejected);
}

void fixture_month_end(void) {
    device(1, "SN0001");
    report(1, REPORT_PAYMENTS, 50000, 70000);
    report(1, REPORT_VAT, 0, 0);
    fiscal_rejected(FIXTURE_FIRST_MONTH);
    mark(FIXTURE_FIRST_MONTH, ITEM_PACKAGE_SENT, CONFIRM, "sent");
    close_month(FIXTURE_FIRST_MONTH, 30000, 5000);
    month_rest(FIXTURE_FIRST_MONTH);
}

static void put_month(uint8_t subject[OLD_NOTIFY_SUBJECT_BYTES], uint32_t offset, int32_t month) {
    uint32_t bits = (uint32_t)month;
    for (uint32_t index = 0; index < MONTH_BYTES; index++) subject[offset + index] = (uint8_t)(bits >> (BYTE_BITS * index));
}

static void opened(uint16_t kind, const uint8_t subject[OLD_NOTIFY_SUBJECT_BYTES], const char *title) {
    old_notify_opened_t payload;
    size_t length = strlen(title);
    memset(&payload, 0, sizeof payload);
    payload.raised_utc = (int64_t)FIXTURE_FIRST_TIME + 600;
    payload.amount_cents = 1200;
    memcpy(payload.subject, subject, OLD_NOTIFY_SUBJECT_BYTES);
    memcpy(payload.title, title, length < sizeof payload.title ? length : sizeof payload.title);
    payload.night = FIXTURE_FIRST_DAY;
    payload.kind = kind;
    fixture_fact(OLD_NOTIFY_OPENED, &payload, sizeof payload);
}

static void opened_number(uint16_t kind, uint32_t number, const char *title) {
    uint8_t subject[OLD_NOTIFY_SUBJECT_BYTES];
    fixture_number_id(subject, number);
    opened(kind, subject, title);
}

static void opened_month(uint16_t kind, uint8_t number, uint8_t closes, const char *title) {
    uint8_t subject[OLD_NOTIFY_SUBJECT_BYTES];
    memset(subject, 0, sizeof subject);
    if (number != 0) subject[0] = number;
    put_month(subject, number != 0 ? 1u : 0u, FIXTURE_FIRST_MONTH);
    if (number == 0) subject[CLOSES_AT] = closes;
    opened(kind, subject, title);
}

void fixture_money_raises(void) {
    old_notify_done_t done;
    opened_number(PAYMENT_OVERDUE, 2, "Payment overdue");
    opened_number(CARD_GAP, FIXTURE_FIRST_DAY, "Card sales missing");
    opened_number(INVOICE_UNPAID, 1, "Invoice unpaid");
    opened_month(STATEMENT_MISSING, 1, 0, "Statement missing");
    opened_month(UNMATCHED, 0, 0, "Unmatched money");
    opened_month(CLOSED_CHANGED, 0, 1, "Closed month changed");
    memset(&done, 0, sizeof done);
    done.notification = 3;
    done.person = RECORDER;
    done.done_utc = (int64_t)FIXTURE_FIRST_TIME + 7200;
    fixture_fact(OLD_NOTIFY_DONE, &done, sizeof done);
}
