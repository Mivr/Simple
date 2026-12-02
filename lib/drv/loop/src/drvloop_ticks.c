#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/loop/drvloop.h"
#include "lib/drv/loop/src/drvloop_internal.h"
#include "lib/mod/clock/catalog/clock_catalog.h"

static uint32_t saturated(uint64_t value) {
    return value > UINT32_MAX ? UINT32_MAX : (uint32_t)value;
}

uint32_t drvloop_tick_wait(const drvloop *loop, int64_t now) {
    int64_t until;
    if (loop->config.tick_count == 0) return DRVLOOP_WAIT_MAX_MS;
    if (loop->next_tick_ms < 0 || now >= loop->next_tick_ms) return 0;
    until = loop->next_tick_ms - now;
    return until < DRVLOOP_WAIT_MAX_MS ? (uint32_t)until : DRVLOOP_WAIT_MAX_MS;
}

static uint64_t seconds_due(drvloop *loop) {
    int64_t now = drvloop_now(loop);
    uint64_t due;
    if (loop->config.tick_count == 0) return 0;
    if (loop->next_tick_ms < 0) loop->next_tick_ms = now < 0 ? 0 : now;
    if (now < loop->next_tick_ms) return 0;
    due = (uint64_t)(now - loop->next_tick_ms) / DRVLOOP_SECOND_MS + 1u;
    if (due > (uint64_t)(INT64_MAX - loop->next_tick_ms) / DRVLOOP_SECOND_MS) {
        loop->next_tick_ms = INT64_MAX;
    } else {
        loop->next_tick_ms += (int64_t)(due * DRVLOOP_SECOND_MS);
    }
    return due;
}

static void add_to_held(drvloop *loop, uint16_t index, uint64_t seconds) {
    clock_tick held;
    memcpy(&held, loop->tick_space[index], sizeof held);
    held.missed = saturated((uint64_t)held.missed + seconds);
    memcpy(loop->tick_space[index], &held, sizeof held);
}

static drv_push_rc push_one(drvloop *loop, uint16_t index, uint64_t owed, evhost_rc *result) {
    clock_tick tick = {.missed = saturated(owed - 1u), .reserved = 0};
    evhost_input input = {.system = loop->ticks[index].system, .kind = loop->ticks[index].kind,
                          .len = (uint32_t)sizeof tick, .payload = &tick};
    return drvport_offer(&loop->tick_inlets[index], &input, result);
}

static drvloop_rc tick_binding(drvloop *loop, uint16_t index, uint64_t due) {
    drv_inlet *inlet = &loop->tick_inlets[index];
    uint64_t owed = (uint64_t)loop->missed[index] + due;
    evhost_rc result = EVHOST_OK;
    drv_push_rc pushed = DRV_PUSHED;
    loop->missed[index] = 0;
    if (inlet->holding) {
        add_to_held(loop, index, owed);
        pushed = drvport_resend(inlet, &result);
    } else if (owed > 0) {
        pushed = push_one(loop, index, owed, &result);
    }
    return pushed == DRV_STOPPED ? drvloop_stop(loop, result) : DRVLOOP_OK;
}

drvloop_rc drvloop_push_ticks(drvloop *loop) {
    uint64_t due = seconds_due(loop);
    for (uint16_t index = 0; index < loop->config.tick_count; index++) {
        drvloop_rc code = tick_binding(loop, index, due);
        if (code != DRVLOOP_OK) return code;
    }
    return DRVLOOP_OK;
}

void drvloop_offer_held(drvloop *loop) {
    for (uint16_t index = 0; index < loop->config.tick_count; index++) {
        evhost_rc result = EVHOST_OK;
        if (!loop->tick_inlets[index].holding) continue;
        if (drvport_resend(&loop->tick_inlets[index], &result) == DRV_STOPPED) return;
    }
}
