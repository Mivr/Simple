#include <string.h>

#include "tools/parity/old/src/old_internal.h"

enum { CREDENTIAL_FILES = 2, WHY_BYTES = 256, MILLISECONDS = 1000 };

static const char credentials_name[] = "credentials";

static void discard_line(void *context, core_str_t text) {
    (void)context;
    (void)text;
}

void parity_old_prepare(parity_old_runner *runner, ports_kfs_t files, parity_old_bodies bodies) {
    runner->files = files;
    runner->bodies = bodies;
    memset(&runner->counts, 0, sizeof runner->counts);
    runner->failure = PARITY_OLD_OK;
    runner->file = NULL;
    runner->queued = 0;
    memset(&runner->outside, 0, sizeof runner->outside);
    parity_outside_queue_clear(&runner->outside_queue);
    runner->exchanges = NULL;
    case_values_clear(&runner->values);
    simclock_init(&runner->clock, 1);
}

bool parity_old_outside(parity_old_runner *runner, const parity_outside_setup *setup, core_buf_t *exchanges) {
    if (runner == NULL || setup == NULL || setup->services > PARITY_OUTSIDE_ALL) return false;
    runner->outside = *setup;
    runner->exchanges = exchanges;
    return true;
}

static bool store_credentials(parity_old_runner *runner, ports_kfs_t store) {
    core_buf_t text;
    core_str_t name = {credentials_name, sizeof credentials_name - 1u};
    if (!core_buf_init(&text, runner->credential_text, sizeof runner->credential_text) || !old_credentials_text(&text) ||
        !parity_outside_credentials(&text, &runner->outside, PARITY_OUTSIDE_OLD_FORM)) {
        return false;
    }
    return store.ops->replace(store.ctx, name, core_buf_cstr(&text), core_buf_len(&text), 0600) == PORTS_KFS_OK;
}

static parity_old_rc load_credentials(parity_old_runner *runner) {
    size_t need = simfs_storage_bytes(CREDENTIAL_FILES, PARITY_OLD_CREDENTIAL_BYTES);
    char why_room[WHY_BYTES];
    core_buf_t why;
    ports_kfs_t store;
    if (need == 0 || need > sizeof runner->credential_store ||
        !simfs_init(&runner->credentials, runner->credential_store, need, CREDENTIAL_FILES, PARITY_OLD_CREDENTIAL_BYTES)) {
        return PARITY_OLD_E_OPEN;
    }
    store = simfs_port(&runner->credentials);
    if (!store_credentials(runner, store) || !core_buf_init(&why, why_room, sizeof why_room)) {
        return PARITY_OLD_E_OPEN;
    }
    if (app_load_credentials(&runner->app, store, (core_str_t){credentials_name, sizeof credentials_name - 1u}, &why) !=
        APP_OK) {
        return PARITY_OLD_E_OPEN;
    }
    return PARITY_OLD_OK;
}

static parity_old_rc boot(parity_old_runner *runner) {
    app_replay_t replayed;
    parity_old_rc result;
    if (app_open(&runner->app, runner->files, NULL, 0, &replayed) != APP_OK) {
        return PARITY_OLD_E_OPEN;
    }
    runner->counts.opens++;
    result = old_settle(runner);
    return result == PARITY_OLD_OK ? old_tick(runner, false) : result;
}

parity_old_rc old_start(parity_old_runner *runner, int64_t now) {
    parity_old_rc result;
    simclock_wall_set(&runner->clock, now, 0);
    result = load_credentials(runner);
    if (result != PARITY_OLD_OK) {
        return result;
    }
    app_use_https(&runner->app, old_transport(runner));
    app_use_clocks(&runner->app, simclock_port(&runner->clock), simclock_wall_port(&runner->clock));
    app_use_log(&runner->app, (app_log_t){NULL, discard_line});
    return boot(runner);
}

parity_old_rc old_restart(parity_old_runner *runner) {
    return boot(runner);
}

int64_t old_now(parity_old_runner *runner) {
    ports_wall_t wall = simclock_wall_port(&runner->clock);
    ports_wall_time_t now = {0, 0};
    if (wall.ops->now_utc(wall.ctx, &now) != PORTS_WALL_OK) {
        return 0;
    }
    return now.sec;
}

void old_move_clock(parity_old_runner *runner, int64_t now) {
    int64_t current = old_now(runner);
    if (now > current && now - current <= CASE_TIME_MAX) {
        simclock_advance(&runner->clock, (uint64_t)(now - current) * MILLISECONDS);
    } else if (now != current) {
        simclock_wall_set(&runner->clock, now, 0);
    }
}

parity_old_rc old_settle(parity_old_runner *runner) {
    ports_clock_t mono = simclock_port(&runner->clock);
    ports_wall_t wall = simclock_wall_port(&runner->clock);
    for (uint32_t turn = 0; turn < PARITY_OLD_SETTLE_TURNS && app_net_pending(&runner->app); turn++) {
        if (app_net_turn(&runner->app, mono, wall) == APP_E_LOG) {
            return PARITY_OLD_E_LOG;
        }
    }
    if (runner->failure != PARITY_OLD_OK) {
        return runner->failure;
    }
    return app_net_pending(&runner->app) ? PARITY_OLD_E_SETTLE : PARITY_OLD_OK;
}

parity_old_rc old_tick(parity_old_runner *runner, bool advance) {
    ports_clock_t mono = simclock_port(&runner->clock);
    app_rc_t result;
    if (advance) {
        simclock_advance(&runner->clock, MILLISECONDS);
    }
    runner->counts.ticks++;
    result = app_tick(&runner->app, old_now(runner), mono.ops->now_ms(mono.ctx));
    if (result == APP_E_LOG) {
        return PARITY_OLD_E_LOG;
    }
    return result == APP_OK ? old_settle(runner) : PARITY_OLD_E_OPEN;
}
