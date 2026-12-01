#include <string.h>

#include "systems/club/books/monthcheck/tests/mcfx.h"

static recon_member_t member_of(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount, int32_t money_day) {
    recon_member_t member;
    memset(&member, 0, sizeof member);
    member.match = match;
    member.kind = kind;
    member.ref = ref;
    member.person = MCFX_PERSON;
    member.night = money_day;
    member.amount_cents = amount;
    member.decided_utc = mcfx_utc("2026-12-02", MCFX_NOON);
    return member;
}

uint32_t mcfx_match(mcfx_world_t *world, uint8_t kind, uint32_t ref, int64_t amount, int32_t money_day) {
    uint32_t match = world->recon.n_matches + 1u;
    recon_member_t member = member_of(match, kind, ref, amount, money_day);
    if (!mcfx_apply(world, MCFX_TO_RECON, RECON_MEMBER_ADDED, &member, sizeof member)) return 0;
    return world->recon.n_matches == match ? match : 0;
}

bool mcfx_member(mcfx_world_t *world, uint32_t match, uint8_t kind, uint32_t ref, int64_t amount, int32_t money_day) {
    recon_member_t member = member_of(match, kind, ref, amount, money_day);
    uint32_t before = world->recon.n_members;
    if (!mcfx_apply(world, MCFX_TO_RECON, RECON_MEMBER_ADDED, &member, sizeof member)) return false;
    return world->recon.n_members == before + 1u;
}

bool mcfx_reason(mcfx_world_t *world, uint32_t match, uint8_t reason, uint8_t undocumented, int64_t amount) {
    recon_member_t member = member_of(match, RECON_REASON, 0, amount, 0);
    uint32_t before = world->recon.n_members;
    member.reason = reason;
    member.undocumented = undocumented;
    if (!mcfx_apply(world, MCFX_TO_RECON, RECON_MEMBER_ADDED, &member, sizeof member)) return false;
    return world->recon.n_members == before + 1u;
}

uint8_t mcfx_device(mcfx_world_t *world, uint8_t register_kind, uint8_t mirror, const char *from) {
    static const char serial[] = "DT000777";
    static const char label[] = "till";
    fiscal_device_t device;
    memset(&device, 0, sizeof device);
    device.device = (uint8_t)(world->fiscal.n_devices + 1u);
    device.register_kind = register_kind;
    device.pos_register = mirror == FISCAL_MIRROR_POS ? (uint16_t)(device.device + 10u) : 0;
    device.from_day = mcfx_day(from);
    device.serial_len = (uint8_t)(sizeof serial - 1u);
    memcpy(device.serial, serial, sizeof serial - 1u);
    device.serial[sizeof serial - 2u] = (char)('0' + device.device);
    device.label_len = (uint8_t)(sizeof label);
    memcpy(device.label, label, sizeof label - 1u);
    device.label[sizeof label - 1u] = (char)('0' + device.device);
    device.vendor = FISCAL_VENDOR_DATECS;
    device.mirror = mirror;
    if (!mcfx_apply(world, MCFX_TO_FISCAL, FISCAL_DEVICE_SET, &device, sizeof device)) return 0;
    return world->fiscal.n_devices == device.device ? device.device : 0;
}

bool mcfx_report(mcfx_world_t *world, uint8_t device, uint8_t kind, uint8_t source, const char *month,
                 const int64_t amounts[FISCAL_AMOUNTS], uint32_t file) {
    fiscal_report_t report;
    uint32_t rejected = world->fiscal.n_rejected;
    memset(&report, 0, sizeof report);
    report.device = device;
    report.kind = kind;
    report.currency = MCFX_EUR;
    report.month_day = mcfx_day(month);
    report.file = file;
    report.source = source;
    memcpy(report.amounts, amounts, sizeof report.amounts);
    if (kind == FISCAL_REPORT_VAT) report.rates[FISCAL_GROUP_B] = FISCAL_RATE_STANDARD;
    if (!mcfx_apply(world, MCFX_TO_FISCAL, FISCAL_REPORT_SET, &report, sizeof report)) return false;
    return world->fiscal.n_rejected == rejected;
}

bool mcfx_mark(mcfx_world_t *world, const char *month, uint8_t item, uint8_t action, uint8_t subject, uint8_t report,
               int64_t decided_utc) {
    static const char note[] = "checked by hand";
    monthend_mark_t mark;
    uint32_t rejected = world->monthend.n_rejected;
    memset(&mark, 0, sizeof mark);
    mark.month_day = mcfx_day(month);
    mark.item = item;
    mark.action = action;
    mark.subject = subject;
    mark.report = report;
    mark.person = MCFX_PERSON;
    mark.decided_utc = decided_utc;
    if (action != MONTHEND_WITHDRAW) memcpy(mark.note, note, sizeof note - 1u);
    if (!mcfx_apply(world, MCFX_TO_MONTHEND, MONTHEND_MARKED, &mark, sizeof mark)) return false;
    return world->monthend.n_rejected == rejected;
}

bool mcfx_close(mcfx_world_t *world, const char *month, int64_t decided_utc) {
    monthcheck_inputs_t inputs = mcfx_inputs(world);
    monthend_close_t closing;
    uint32_t rejected = world->monthend.n_rejected;
    memset(&closing, 0, sizeof closing);
    closing.month_day = mcfx_day(month);
    closing.person = MCFX_PERSON;
    closing.decided_utc = decided_utc;
    if (!monthcheck_figures(&inputs, closing.month_day, &closing.figures)) return false;
    if (!mcfx_apply(world, MCFX_TO_MONTHEND, MONTHEND_CLOSED, &closing, sizeof closing)) return false;
    return world->monthend.n_rejected == rejected;
}

bool mcfx_reopen(mcfx_world_t *world, const char *month, int64_t decided_utc) {
    static const char note[] = "late invoice found";
    monthend_reopen_t reopening;
    uint32_t rejected = world->monthend.n_rejected;
    memset(&reopening, 0, sizeof reopening);
    reopening.month_day = mcfx_day(month);
    reopening.person = MCFX_PERSON;
    reopening.decided_utc = decided_utc;
    memcpy(reopening.note, note, sizeof note - 1u);
    if (!mcfx_apply(world, MCFX_TO_MONTHEND, MONTHEND_REOPENED, &reopening, sizeof reopening)) return false;
    return world->monthend.n_rejected == rejected;
}
