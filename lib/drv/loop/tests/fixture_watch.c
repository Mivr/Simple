#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/loop/tests/fixture.h"

tick_watch fx_watch;

static void watch_at_driver_turn(void) {
    fx_watch.checks++;
    for (uint16_t index = 0; index < fx_loop.config.tick_count && index < DRVLOOP_TICKS; index++) {
        bool held_again = fx_loop.tick_inlets[index].holding && fx_watch.held_after[index];
        bool owed = fx_loop.missed[index] != 0;
        if ((held_again || owed) && !fx_watch.excused) fx_watch.late++;
        if (fx_loop.tick_inlets[index].holding) fx_watch.held++;
    }
}

void watch_start(void) {
    memset(&fx_watch, 0, sizeof fx_watch);
    fake_turn_hook = watch_at_driver_turn;
}

drvloop_rc watch_turn(uint64_t step_ms) {
    drvloop_rc code = drvloop_turn(&fx_loop);
    uint64_t steps = step_total - fx_watch.steps_before;
    for (uint16_t index = 0; index < DRVLOOP_TICKS; index++) fx_watch.held_after[index] = fx_loop.tick_inlets[index].holding;
    fx_watch.excused = code == DRVLOOP_LOW_SPACE;
    fx_watch.turns++;
    fx_watch.bounded += fx_loop.work_left ? 1u : 0u;
    if (steps > fx_watch.most_steps) fx_watch.most_steps = steps;
    fx_watch.steps_before = step_total;
    fx_advance(step_ms);
    return code;
}

drvloop_rc watch_turns(uint32_t count, uint64_t step_ms) {
    drvloop_rc code = DRVLOOP_OK;
    for (uint32_t index = 0; index < count && (code == DRVLOOP_OK || code == DRVLOOP_LOW_SPACE); index++) {
        code = watch_turn(step_ms);
    }
    return code;
}

void watch_releases(void) {
    for (uint16_t index = 0; index < DRVLOOP_TICKS; index++) {
        if (!fx_loop.tick_inlets[index].holding) fx_watch.held_after[index] = false;
    }
}

bool ticks_settled(void) {
    for (uint16_t index = 0; index < DRVLOOP_TICKS; index++) {
        if (fx_loop.tick_inlets[index].holding || fx_loop.missed[index] != 0) return false;
    }
    return !fx_loop.work_left && fx_loop.host_rc == EVHOST_IDLE;
}

bool drain_quiet(uint32_t most_turns) {
    for (uint8_t number = 0; number < FIXTURE_DRIVERS; number++) {
        fake_drivers[number].flood = false;
        fake_drivers[number].spin = false;
    }
    for (uint32_t turn = 0; turn < most_turns; turn++) {
        if (drvloop_turn(&fx_loop) != DRVLOOP_OK) return false;
        if (ticks_settled()) return true;
    }
    return false;
}

void fake_flood_and_spin(uint8_t number, uint16_t system) {
    fake_driver *driver = &fake_drivers[number];
    driver->flood = true;
    driver->flood_system = system;
    driver->spin = true;
    driver->spin_left = UINT32_MAX;
}

void fx_ring_to(uint8_t number) {
    fx_settings.bindings[fx_settings.binding_count++] = (drv_binding){.system = LONE, .kind = LONE_RING, .driver = number};
}

uint64_t fx_seconds_so_far(void) {
    return (fx_mono() - FIXTURE_MONO_START) / 1000u + 1u;
}
