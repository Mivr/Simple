#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/bank/cardpay/cardpay.h"
#include "systems/club/calendar/cal/cal.h"
#include "systems/club/books/closetool/tests/ctfx.h"
#include "systems/club/staff/shifts/shifts.h"

enum {
    NOON_S = 43200,
    EVENT_STARTS_AFTER_NOON_S = 36000,
    EVENT_HOURS_S = 21600,
    RECEIPT_AT_S = 39600,
    BRAND = 1,
    POSITION = 1,
    EVENT_MARK = 0x4D,
    SALE_MARK = 0x5A
};

static uint32_t g_receipt;
static uint32_t g_slot;

uint8_t ctfx_device(const char *label, uint8_t vendor, uint8_t register_kind, uint16_t pos_register,
                    const char *serial, const char *from) {
    const fiscal_slice_t *fiscal = ctfx_slice(FISCAL_SLICE);
    fiscal_device_t device;
    memset(&device, 0, sizeof device);
    device.register_kind = register_kind;
    device.pos_register = pos_register;
    device.mirror = pos_register != 0 ? FISCAL_MIRROR_POS : FISCAL_MIRROR_NONE;
    device.from_day = ctfx_day(from);
    device.vendor = vendor;
    device.serial_len = (uint8_t)strlen(serial);
    memcpy(device.serial, serial, device.serial_len);
    device.memory_len = (uint8_t)strlen(serial);
    memcpy(device.memory, serial, device.memory_len);
    device.memory[0] = '5';
    device.label_len = (uint8_t)strlen(label);
    memcpy(device.label, label, device.label_len);
    if (!ctfx_command(FISCAL_PUT_DEVICE, &device, sizeof device, FISCAL_DEVICE_SET)) return 0;
    return (uint8_t)fiscal->n_devices;
}

static fiscal_report_t report_of(uint8_t device, uint8_t kind, uint8_t source, const char *month,
                                 const int64_t amounts[FISCAL_AMOUNTS]) {
    fiscal_report_t report;
    memset(&report, 0, sizeof report);
    report.device = device;
    report.kind = kind;
    report.source = source;
    report.currency = CTFX_EUR;
    report.month_day = ctfx_day(month);
    memcpy(report.amounts, amounts, sizeof report.amounts);
    if (kind == FISCAL_REPORT_VAT) {
        report.rates[FISCAL_GROUP_B] = FISCAL_RATE_STANDARD;
        report.rates[FISCAL_GROUP_V] = FISCAL_RATE_STANDARD;
        report.rates[FISCAL_GROUP_G] = 900;
    }
    return report;
}

bool ctfx_report(uint8_t device, uint8_t kind, uint8_t source, const char *month, const int64_t amounts[5],
                 uint32_t file, uint8_t flags) {
    fiscal_report_t report = report_of(device, kind, source, month, amounts);
    report.file = file;
    report.flags = flags;
    return ctfx_command(FISCAL_PUT_REPORT, &report, sizeof report, FISCAL_REPORT_SET);
}

bool ctfx_zsum(uint8_t device, uint8_t kind, const char *month, const int64_t amounts[5], uint32_t first_z,
               uint32_t last_z) {
    fiscal_report_t report = report_of(device, kind, FISCAL_SOURCE_ZSUM, month, amounts);
    report.first_z = first_z;
    report.last_z = last_z;
    report.z_count = (uint8_t)(last_z - first_z + 1u);
    return ctfx_command(FISCAL_PUT_REPORT, &report, sizeof report, FISCAL_REPORT_SET);
}

static bool put_receipt(const char *night, uint8_t reg, uint8_t kind, int32_t cash, int32_t card, int32_t tip) {
    sales_receipt_t receipt;
    memset(&receipt, 0, sizeof receipt);
    receipt.receipt = ++g_receipt;
    receipt.night = ctfx_day(night);
    receipt.complete_utc = eutime_night_start_utc(receipt.night, CLUB_UTC_OFFSET_S) + RECEIPT_AT_S;
    receipt.cash_cents = cash;
    receipt.card_cents = card;
    receipt.tip_cents = tip;
    receipt.reg = reg;
    receipt.status = SALES_STATUS_COMPLETE;
    receipt.kind = kind;
    return ctfx_replay(SALES_RECEIPT_SET, &receipt, sizeof receipt);
}

bool ctfx_receipt(const char *night, uint8_t reg, int32_t cash, int32_t card, int32_t tip) {
    return put_receipt(night, reg, SALES_KIND_SALE, cash, card, tip);
}

bool ctfx_refund(const char *night, uint8_t reg, int32_t cash) {
    return put_receipt(night, reg, SALES_KIND_REFUND, cash, 0, 0);
}

static void event_id(int32_t night, uint8_t event[CLUB_ID_BYTES]) {
    club_id_from_u32(event, (uint32_t)night);
    event[CLUB_ID_BYTES - 1u] = EVENT_MARK;
}

static bool ensure_event(int32_t night) {
    cal_event_core_t core;
    memset(&core, 0, sizeof core);
    event_id(night, core.id);
    if (cal_event(ctfx_slice(CLUB_SLICE_CALENDAR), core.id) != NULL) return true;
    core.start_utc = eutime_night_start_utc(night, CLUB_UTC_OFFSET_S) + EVENT_STARTS_AFTER_NOON_S;
    core.end_utc = core.start_utc + EVENT_HOURS_S;
    core.brand = BRAND;
    return ctfx_replay(CAL_EVENT_SET, &core, sizeof core);
}

bool ctfx_shift(const char *night, uint32_t person, uint8_t flags, int32_t pay_cents) {
    shifts_row_set_t row;
    int32_t day = ctfx_day(night);
    if (!ensure_event(day)) return false;
    memset(&row, 0, sizeof row);
    event_id(day, row.event);
    row.row.position = POSITION;
    row.row.slot = (uint8_t)(++g_slot % 200u + 1u);
    row.row.flags = (uint8_t)(flags | SHIFTS_ROW_ADDED);
    row.row.person = person;
    row.row.pay_cents = pay_cents;
    return ctfx_replay(SHIFTS_ROW_SET, &row, sizeof row);
}

bool ctfx_card_sale(const char *night, int32_t amount_cents, uint32_t seed) {
    cardpay_sale_t sale;
    memset(&sale, 0, sizeof sale);
    club_id_from_u32(sale.sale_id, seed);
    sale.sale_id[CLUB_ID_BYTES - 1u] = SALE_MARK;
    sale.night = ctfx_day(night);
    sale.ins_utc = eutime_night_start_utc(sale.night, CLUB_UTC_OFFSET_S) + RECEIPT_AT_S;
    sale.amount_cents = amount_cents;
    sale.status = CARDPAY_STATUS_FINISHED;
    sale.type = CARDPAY_TYPE_CHARGE;
    sale.flags = CARDPAY_FLAG_TILL;
    return ctfx_replay(CARDPAY_SALE_SET, &sale, sizeof sale);
}

bool ctfx_mark(const char *month, uint8_t item, uint8_t action, uint8_t subject, uint8_t report, const char *note) {
    monthend_mark_t mark;
    memset(&mark, 0, sizeof mark);
    mark.month_day = ctfx_day(month);
    mark.item = item;
    mark.action = action;
    mark.subject = subject;
    mark.report = report;
    mark.person = CTFX_ANA;
    mark.decided_utc = ctfx_local("2026-12-04", 12, 0);
    if (note != NULL) memcpy(mark.note, note, strlen(note));
    return ctfx_command(MONTHEND_MARK, &mark, sizeof mark, MONTHEND_MARKED);
}

bool ctfx_close_month(const char *month, int64_t decided_utc) {
    monthend_close_t closing;
    memset(&closing, 0, sizeof closing);
    closing.month_day = ctfx_day(month);
    closing.person = CTFX_ANA;
    closing.decided_utc = decided_utc;
    return ctfx_command(MONTHEND_CLOSE, &closing, sizeof closing, MONTHEND_CLOSED);
}

bool ctfx_class(const char *eik, uint8_t class_kind) {
    monthend_class_t command;
    memset(&command, 0, sizeof command);
    memcpy(command.eik, eik, strlen(eik));
    command.class = class_kind;
    command.person = CTFX_ANA;
    return ctfx_command(MONTHEND_PUT_CLASS, &command, sizeof command, MONTHEND_CLASS_SET);
}
