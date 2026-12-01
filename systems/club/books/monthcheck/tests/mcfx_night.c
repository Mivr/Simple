#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/monthcheck/tests/mcfx.h"

enum { EVENT_STARTS_AFTER_NOON_S = 36000, EVENT_HOURS_S = 21600, RECEIPT_AT_S = 39600, BRAND = 1, POSITION = 1 };

bool mcfx_receipt(mcfx_world_t *world, const char *night, uint8_t reg, int32_t cash, int32_t card, int32_t tip) {
    sales_receipt_t receipt;
    memset(&receipt, 0, sizeof receipt);
    receipt.receipt = world->sales.kept_next + world->sales.n_kept + 1u;
    receipt.night = mcfx_day(night);
    receipt.complete_utc = eutime_night_start_utc(receipt.night, CLUB_UTC_OFFSET_S) + RECEIPT_AT_S;
    receipt.cash_cents = cash;
    receipt.card_cents = card;
    receipt.tip_cents = tip;
    receipt.reg = reg;
    receipt.status = SALES_STATUS_COMPLETE;
    receipt.kind = SALES_KIND_SALE;
    return mcfx_apply(world, MCFX_TO_SALES, SALES_RECEIPT_SET, &receipt, sizeof receipt);
}

static void event_id(int32_t night, uint8_t event[CLUB_ID_BYTES]) {
    club_id_from_u32(event, (uint32_t)night);
    event[CLUB_ID_BYTES - 1u] = 0x4D;
}

static bool ensure_event(mcfx_world_t *world, int32_t night) {
    cal_event_core_t core;
    memset(&core, 0, sizeof core);
    event_id(night, core.id);
    if (cal_event(&world->cal, core.id) != NULL) return true;
    core.start_utc = eutime_night_start_utc(night, CLUB_UTC_OFFSET_S) + EVENT_STARTS_AFTER_NOON_S;
    core.end_utc = core.start_utc + EVENT_HOURS_S;
    core.brand = BRAND;
    return mcfx_apply(world, MCFX_TO_CAL, CAL_EVENT_SET, &core, sizeof core);
}

bool mcfx_shift(mcfx_world_t *world, const char *night, uint8_t slot, uint32_t person, uint8_t flags, int32_t pay) {
    shifts_row_set_t row;
    int32_t day = mcfx_day(night);
    if (!ensure_event(world, day)) return false;
    memset(&row, 0, sizeof row);
    event_id(day, row.event);
    row.row.position = POSITION;
    row.row.slot = slot;
    row.row.flags = (uint8_t)(flags | SHIFTS_ROW_ADDED);
    row.row.person = person;
    row.row.pay_cents = pay;
    return mcfx_apply(world, MCFX_TO_SHIFTS, SHIFTS_ROW_SET, &row, sizeof row);
}

static bool tick_event(int64_t now_utc, ev_t *out) {
    club_tick_t tick;
    size_t row;
    memset(&tick, 0, sizeof tick);
    tick.now_utc = now_utc;
    for (row = 0; row < club_root_n_types; row++) {
        if (club_root_types[row].id == CLUB_TICK) return ev_put(out, &club_root_types[row], &tick, sizeof tick);
    }
    return false;
}

static const ev_type_t *raise_row(void) {
    size_t row;
    for (row = 0; row < notify_n_types; row++) {
        if (notify_types[row].id == NOTIFY_RAISE) return &notify_types[row];
    }
    return NULL;
}

static void deliver(mcfx_world_t *world, const ev_t *raised) {
    const void *slices[2] = {&world->notify, &world->notes};
    ev_t *facts = world->facts;
    rx_emit_t emit = {facts, 0, NOTIFY_MAX_EMIT};
    uint8_t index;
    notify_react(slices, raised, &emit);
    for (index = 0; index < emit.n && index < NOTIFY_MAX_EMIT; index++) {
        notify_fold(&world->notify, &facts[index]);
        notify_notes_fold(&world->notes, &facts[index]);
    }
}

static void decode(const ev_t *raised, mcfx_raise_t *out) {
    notify_raise_t raise;
    memset(out, 0, sizeof *out);
    if (!ev_get(raised, raise_row(), &raise, sizeof raise)) return;
    out->kind = raise.kind;
    memcpy(out->subject, raise.subject, sizeof out->subject);
    memcpy(out->title, raise.title, sizeof raise.title);
    out->amount_cents = raise.amount_cents;
    out->raised_utc = raise.raised_utc;
}

size_t mcfx_tick(mcfx_world_t *world, int64_t now_utc, mcfx_raise_t *raises) {
    const void *slices[MONTHCHECK_READ_SLICES] = {&world->monthend, &world->bankbook, &world->recon, &world->fiscal,
                                                  &world->ledger,   &world->invoices, &world->texts, &world->sales,
                                                  &world->shifts,   &world->cal,      &world->notify};
    ev_t *out = world->raised;
    rx_emit_t emit = {out, 0, MCFX_RAISES_CAP};
    uint8_t index;
    if (!tick_event(now_utc, &world->tick)) return 0;
    monthcheck_watch(slices, &world->tick, &emit);
    for (index = 0; index < emit.n && index < MCFX_RAISES_CAP; index++) {
        decode(&out[index], &raises[index]);
        deliver(world, &out[index]);
    }
    return emit.n;
}

bool mcfx_check(const mcfx_world_t *world, const char *month, const char *today, monthcheck_t *out) {
    monthcheck_inputs_t inputs = mcfx_inputs(world);
    return monthcheck_check(&inputs, mcfx_day(month), mcfx_day(today), out);
}
