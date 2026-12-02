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
    uint64_t left = loop->away_ms[index];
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
    loop->away_ms[index] = ended > 0 ? (uint64_t)ended : 0;
}

static bool turn_drivers(drvloop *loop) {
    uint8_t count = loop->config.driver_count;
    for (uint8_t index = 0; index < count; index++) {
        if (!evhost_is_open(loop->config.host)) return false;
        turn_one(loop, index, index + 1u == count ? drvloop_wait_ms(loop) : 0);
    }
    return evhost_is_open(loop->config.host);
}

static drvloop_rc run_until_idle(drvloop *loop) {
    evhost_rc result;
    do {
        result = evhost_run(loop->config.host, NULL);
    } while (result == EVHOST_OK);
    loop->host_rc = result;
    loop->low_space = result == EVHOST_LOW_SPACE;
    if (result == EVHOST_IDLE) return DRVLOOP_OK;
    if (result == EVHOST_LOW_SPACE) return DRVLOOP_LOW_SPACE;
    return drvloop_stop(loop, result);
}

drvloop_rc drvloop_turn(drvloop *loop) {
    drvloop_rc code;
    if (loop == NULL || loop->config.host == NULL) return DRVLOOP_ARG;
    if (loop->stopped) return drvloop_stopped_code(loop->host_rc);
    if (!evhost_is_open(loop->config.host)) return drvloop_stop(loop, EVHOST_NOT_OPEN);
    if (!turn_drivers(loop)) return drvloop_stop(loop, EVHOST_NOT_OPEN);
    code = drvloop_push_ticks(loop);
    if (code != DRVLOOP_OK) return code;
    return run_until_idle(loop);
}
