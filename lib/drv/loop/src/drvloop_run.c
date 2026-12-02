#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/loop/drvloop.h"
#include "lib/drv/loop/src/drvloop_internal.h"

static bool any_busy(const drvloop *loop) {
    for (uint8_t index = 0; index < loop->config.driver_count; index++) {
        const drv *driver = &loop->drivers[index];
        if (driver->busy(driver->self)) return true;
    }
    return false;
}

static uint32_t time_away(const drvloop *loop, uint8_t index, int64_t now) {
    uint64_t left = loop->turn_ended_ms[index];
    uint64_t away;
    if (left == 0 || now <= 0 || (uint64_t)now <= left) return 0;
    away = (uint64_t)now - left;
    return away > UINT32_MAX ? UINT32_MAX : (uint32_t)away;
}

static void turn_one(drvloop *loop, uint8_t index, uint32_t wait_ms) {
    const drv *driver = &loop->drivers[index];
    drv_turn turn = {.wait_ms = wait_ms, .away_ms = time_away(loop, index, drvloop_now(loop))};
    int64_t ended;
    turn.starts = evhost_starts(loop->config.host);
    turn.accept = !any_busy(loop);
    turn.low_space = loop->low_space;
    driver->turn(driver->self, &turn);
    ended = drvloop_now(loop);
    loop->turn_ended_ms[index] = ended > 0 ? (uint64_t)ended : 0;
}

static bool turn_drivers(drvloop *loop) {
    uint8_t count = loop->config.driver_count;
    for (uint8_t index = 0; index < count; index++) {
        if (!evhost_is_open(loop->config.host)) return false;
        turn_one(loop, index, index + 1u == count ? drvloop_wait_ms(loop) : 0);
    }
    return evhost_is_open(loop->config.host);
}

static evhost_rc run_bounded(drvloop *loop) {
    uint32_t steps = 0;
    evhost_rc result;
    do {
        evhost_ran ran;
        result = evhost_run(loop->config.host, &ran);
        steps += ran.steps;
    } while (result == EVHOST_OK && steps < DRVLOOP_RUN_STEPS);
    loop->work_left = result == EVHOST_OK;
    return result;
}

static drvloop_rc finish_turn(drvloop *loop, evhost_rc result) {
    evhost_space space;
    loop->host_rc = result;
    if (result != EVHOST_OK && result != EVHOST_IDLE && result != EVHOST_LOW_SPACE) return drvloop_stop(loop, result);
    if (!evhost_space_read(loop->config.host, &space)) return drvloop_stop(loop, EVHOST_NOT_OPEN);
    loop->low_space = result == EVHOST_LOW_SPACE || space.free_bytes < space.push_mark;
    return loop->low_space ? DRVLOOP_LOW_SPACE : DRVLOOP_OK;
}

drvloop_rc drvloop_turn(drvloop *loop) {
    drvloop_rc code;
    if (loop == NULL || loop->config.host == NULL) return DRVLOOP_ARG;
    if (loop->stopped) return drvloop_stopped_code(loop->host_rc);
    if (!evhost_is_open(loop->config.host)) return drvloop_stop(loop, EVHOST_NOT_OPEN);
    code = drvloop_push_ticks(loop);
    if (code != DRVLOOP_OK) return code;
    if (!turn_drivers(loop)) return drvloop_stop(loop, EVHOST_NOT_OPEN);
    return finish_turn(loop, run_bounded(loop));
}
