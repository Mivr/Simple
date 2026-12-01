#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/recon/tests/rcfx.h"

enum { CLOSE_ON_DAY = 10, REOPEN_ON_DAY = 11, NOON_S = 43200, READS = 6 };

unsigned rcfx_react(rcfx_world_t *world, const ev_t *command, ev_t *out) {
    const void *slices[READS];
    rx_emit_t emit;
    slices[0] = &world->recon;
    slices[1] = &world->book;
    slices[2] = &world->ledger;
    slices[3] = &world->invoices;
    slices[4] = &world->payreq;
    slices[5] = &world->months;
    emit.ev = out;
    emit.n = 0;
    emit.cap = RCFX_FACTS_CAP;
    recon_react(slices, command, &emit);
    return emit.n;
}

unsigned rcfx_run(rcfx_world_t *world, uint16_t type, const void *payload, size_t bytes, ev_t *out) {
    ev_t command = rcfx_ev(type, payload, bytes);
    unsigned emitted = rcfx_react(world, &command, out);
    if (emitted == 1) recon_fold(&world->recon, &out[0]);
    return emitted;
}

recon_rejected_t rcfx_rejected(const ev_t *event) {
    recon_rejected_t rejected;
    size_t row;
    memset(&rejected, 0xFF, sizeof rejected);
    for (row = 0; row < recon_n_types; row++) {
        if (recon_types[row].id != RECON_REJECTED) continue;
        if (!ev_get(event, &recon_types[row], &rejected, sizeof rejected)) rejected.reason = 0xFF;
    }
    return rejected;
}

static uint8_t outcome(rcfx_world_t *world, uint16_t type, const void *payload, size_t bytes, uint16_t fact) {
    ev_t out[RCFX_FACTS_CAP];
    unsigned emitted = rcfx_run(world, type, payload, bytes, out);
    if (emitted == 0) return RCFX_NOTHING;
    if (emitted != 1) return RCFX_ODD;
    if (out[0].h.type == fact) return RCFX_ACCEPTED;
    if (out[0].h.type == RECON_REJECTED) return rcfx_rejected(&out[0]).reason;
    return RCFX_ODD;
}

uint8_t rcfx_add(rcfx_world_t *world, const recon_member_t *member) {
    return outcome(world, RECON_ADD_MEMBER, member, sizeof *member, RECON_MEMBER_ADDED);
}

uint8_t rcfx_put_part(rcfx_world_t *world, const textparts_part_t *part) {
    return outcome(world, RECON_PUT_TEXT, part, sizeof *part, RECON_TEXT_SET);
}

uint8_t rcfx_put_text(rcfx_world_t *world, uint32_t match, uint8_t field, const char *text) {
    size_t parts = textparts_count(core_str_from_cstr(text)), part;
    uint8_t result = RCFX_ODD;
    for (part = 0; part < parts; part++) {
        textparts_part_t made = rcfx_part(match, field, text, part);
        result = rcfx_put_part(world, &made);
        if (result != RCFX_ACCEPTED) return result;
    }
    return result;
}

uint8_t rcfx_dissolve(rcfx_world_t *world, uint32_t match, const char *why) {
    recon_dissolve_t decision = rcfx_dissolution(match, why);
    uint8_t result = outcome(world, RECON_DISSOLVE, &decision, sizeof decision, RECON_DISSOLVED);
    if (result != RCFX_ACCEPTED) return result;
    return rcfx_put_text(world, match, RECON_TEXT_DISSOLVE, why);
}

static unsigned month_command(rcfx_world_t *world, uint16_t type, const void *payload, size_t bytes) {
    const void *slices[1];
    ev_t command, out[1];
    rx_emit_t emit;
    size_t row;
    memset(&command, 0, sizeof command);
    for (row = 0; row < monthend_n_types; row++) {
        if (monthend_types[row].id == type && !ev_put(&command, &monthend_types[row], payload, bytes)) return 0;
    }
    slices[0] = &world->months;
    emit.ev = out;
    emit.n = 0;
    emit.cap = 1;
    monthend_react(slices, &command, &emit);
    if (emit.n != 1) return emit.n;
    monthend_fold(&world->months, &out[0]);
    return out[0].h.type;
}

static int64_t decided_after(int32_t month_first, int32_t day_of_next) {
    return eutime_local_to_utc(eutime_month_next(month_first) + day_of_next - 1, NOON_S, CLUB_UTC_OFFSET_S);
}

bool rcfx_close_month(rcfx_world_t *world, const char *month_first) {
    monthend_close_t closing;
    memset(&closing, 0, sizeof closing);
    closing.month_day = rcfx_day(month_first);
    closing.person = RCFX_PERSON;
    closing.decided_utc = decided_after(closing.month_day, CLOSE_ON_DAY);
    return month_command(world, MONTHEND_CLOSE, &closing, sizeof closing) == MONTHEND_CLOSED;
}

bool rcfx_reopen_month(rcfx_world_t *world, const char *month_first) {
    monthend_reopen_t reopen;
    memset(&reopen, 0, sizeof reopen);
    reopen.month_day = rcfx_day(month_first);
    reopen.person = RCFX_PERSON;
    reopen.decided_utc = decided_after(reopen.month_day, REOPEN_ON_DAY);
    memcpy(reopen.note, "Late line", strlen("Late line"));
    return month_command(world, MONTHEND_REOPEN, &reopen, sizeof reopen) == MONTHEND_REOPENED;
}
