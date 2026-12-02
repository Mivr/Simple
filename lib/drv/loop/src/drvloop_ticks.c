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

static bool holds_binding(const drvloop *loop, uint16_t index) {
    const drv_inlet *inlet = &loop->tick_inlet;
    return inlet->holding && inlet->held_system == loop->ticks[index].system &&
           inlet->held_kind == loop->ticks[index].kind;
}

static void coalesce(drvloop *loop, uint16_t index, uint64_t owed) {
    clock_tick held;
    if (!holds_binding(loop, index)) {
        loop->missed[index] = saturated(owed);
        return;
    }
    memcpy(&held, loop->tick_bytes, sizeof held);
    held.missed = saturated((uint64_t)held.missed + owed);
    memcpy(loop->tick_bytes, &held, sizeof held);
}

static drv_push_rc push_one(drvloop *loop, uint16_t index, evhost_rc *result) {
    clock_tick tick = {.missed = 0, .reserved = 0};
    evhost_input input = {.system = loop->ticks[index].system, .kind = loop->ticks[index].kind,
                          .len = (uint32_t)sizeof tick, .payload = &tick};
    return drvport_offer(&loop->tick_inlet, &input, result);
}

static drvloop_rc tick_binding(drvloop *loop, uint16_t index, uint64_t due) {
    uint64_t owed = (uint64_t)loop->missed[index] + due;
    evhost_rc result = EVHOST_OK;
    loop->missed[index] = 0;
    while (owed > 0 && !loop->tick_inlet.holding) {
        if (push_one(loop, index, &result) == DRV_STOPPED) return drvloop_stop(loop, result);
        owed--;
    }
    if (owed > 0) coalesce(loop, index, owed);
    return DRVLOOP_OK;
}

drvloop_rc drvloop_push_ticks(drvloop *loop) {
    evhost_rc result = EVHOST_OK;
    uint64_t due = seconds_due(loop);
    if (drvport_resend(&loop->tick_inlet, &result) == DRV_STOPPED) return drvloop_stop(loop, result);
    for (uint16_t index = 0; index < loop->config.tick_count; index++) {
        drvloop_rc code = tick_binding(loop, index, due);
        if (code != DRVLOOP_OK) return code;
    }
    return DRVLOOP_OK;
}
