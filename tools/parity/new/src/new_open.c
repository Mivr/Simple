#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/clubd_root.h"
#include "lib/mod/endpoints/catalog/endpoints_complete.h"
#include "tools/parity/new/src/new_internal.h"

enum { NEW_DECLARING_TICKS = 30, NEW_START_LEAD_S = 60 };

static const char file_name[] = "events.raw";

core_str_t parity_new_file_name(void) {
    return (core_str_t){file_name, sizeof file_name - 1u};
}

void parity_new_prepare(parity_new_runner *runner, ports_kfs_t files, parity_new_bodies bodies) {
    runner->files = files;
    runner->bodies = bodies;
    memset(&runner->counts, 0, sizeof runner->counts);
    runner->file = NULL;
    runner->case_now = 0;
    runner->keys_rule = 0;
    runner->settle_count = 0;
    runner->boot_count = 0;
    runner->restart_count = 0;
    runner->run_starts = 0;
    runner->answer_count = 0;
    new_outside_clear(runner);
    new_crash_clear(runner);
    case_values_clear(&runner->values);
}

static parity_new_rc settled(int code) {
    if (code == HOSTSIM_RUNNING) {
        return PARITY_NEW_OK;
    }
    return code == HOSTSIM_NOT_QUIET || code == HOSTSIM_STUCK ? PARITY_NEW_E_SETTLE : PARITY_NEW_E_HOST;
}

static parity_new_rc boot(parity_new_runner *runner);

static parity_new_rc settled_or_booted(parity_new_runner *runner, int code) {
    if (code != HOSTSIM_CRASHED || runner->crash.place == NULL) return settled(code);
    runner->crash.crashes++;
    return boot(runner);
}

static parity_new_rc counted_settle(parity_new_runner *runner, int code) {
    runner->counts.quiesced++;
    new_count_answers(runner);
    return settled_or_booted(runner, code);
}

parity_new_rc new_settle(parity_new_runner *runner) {
    return counted_settle(runner, hostsim_settle_calm(&runner->sim));
}

parity_new_rc new_settle_chasing(parity_new_runner *runner) {
    return counted_settle(runner, hostsim_settle(&runner->sim));
}

static bool declared(const parity_new_runner *runner) {
    uint32_t table_bytes = 0;
    uint32_t front_bytes = 0;
    const endpoints_state *table = hostsim_state(&runner->sim, CLUB_FRONT, "endpoints.table", &table_bytes);
    const declare_table *front = hostsim_state(&runner->sim, CLUB_FRONT, "declare.table", &front_bytes);
    if (table_bytes != sizeof(endpoints_state) || front_bytes != sizeof(declare_table)) {
        return false;
    }
    return endpoints_complete(table, front);
}

static parity_new_rc rest_until_declared(parity_new_runner *runner) {
    parity_new_rc result = new_settle_chasing(runner);
    uint64_t began = hostsim_now(&runner->sim);
    int code = HOSTSIM_RUNNING;
    while (result == PARITY_NEW_OK && code == HOSTSIM_RUNNING && !declared(runner)) {
        if (hostsim_now(&runner->sim) - began >= (uint64_t)NEW_DECLARING_TICKS * PARITY_NEW_SECOND_MS) {
            return PARITY_NEW_E_SETTLE;
        }
        code = hostsim_run_for(&runner->sim, 1);
    }
    return result == PARITY_NEW_OK ? settled(code) : result;
}

static void record_restart(parity_new_runner *runner) {
    runner->run_starts++;
    if (runner->run_starts < 2u || runner->restart_count >= PARITY_NEW_RESTARTS) return;
    runner->restart[runner->restart_count] = hostsim_wall_ms(&runner->sim) / PARITY_NEW_SECOND_MS;
    runner->restart_count++;
}

static parity_new_rc boot(parity_new_runner *runner) {
    int code;
    runner->counts.starts++;
    record_restart(runner);
    code = hostsim_start(&runner->sim);
    if (code == HOSTSIM_CRASHED && runner->crash.place != NULL) {
        runner->crash.crashes++;
        code = hostsim_start(&runner->sim);
    }
    if (code != HOSTSIM_RUNNING) {
        return PARITY_NEW_E_OPEN;
    }
    return rest_until_declared(runner);
}

static void record_boot(parity_new_runner *runner, int64_t now) {
    if (runner->boot_count >= PARITY_NEW_BOOTS) return;
    runner->boot[runner->boot_count] =
        (parity_new_boot){now, now - NEW_START_LEAD_S, hostsim_wall_ms(&runner->sim) / PARITY_NEW_SECOND_MS};
    runner->boot_count++;
}

static parity_new_rc boot_ahead(parity_new_runner *runner, int64_t now) {
    int64_t target = now * PARITY_NEW_SECOND_MS;
    parity_new_rc result;
    hostsim_wall_set(&runner->sim, now - NEW_START_LEAD_S);
    result = boot(runner);
    if (result != PARITY_NEW_OK) return result;
    if (hostsim_wall_ms(&runner->sim) > target) return PARITY_NEW_E_SETTLE;
    record_boot(runner, now);
    hostsim_advance(&runner->sim, (uint64_t)(target - hostsim_wall_ms(&runner->sim)));
    return PARITY_NEW_OK;
}

size_t parity_new_disk_bytes(void) {
    uint64_t mark = hostsim_push_mark(&clubd_root_config);
    if (mark == 0 || mark > PARITY_NEW_KIT_DATA - PARITY_NEW_FILE_ROOM) return 0;
    return (size_t)(mark + PARITY_NEW_FILE_ROOM);
}

parity_new_rc new_start(parity_new_runner *runner, int64_t now) {
    return new_start_on(runner, &clubd_root_config, now);
}

parity_new_rc new_start_on(parity_new_runner *runner, const root_config *root, int64_t now) {
    hostsim_config config = {.root = root,
                             .data = runner->files,
                             .credentials = new_outside_credentials(runner),
                             .serve = new_outside_server(),
                             .serve_context = runner,
                             .blobs = new_outside_blobs(runner, root),
                             .data_place = runner->crash.place};
    parity_new_rc result;
    if (!hostsim_init(&runner->sim, &config)) {
        return PARITY_NEW_E_OPEN;
    }
    hostsim_wall_set(&runner->sim, now);
    runner->case_now = now;
    runner->answer_count = 0;
    new_crash_arm_now(runner);
    result = new_serve_keys(runner);
    if (result != PARITY_NEW_OK) return result;
    return hostsim_asked(&runner->sim) ? boot_ahead(runner, now) : boot(runner);
}

parity_new_rc new_restart(parity_new_runner *runner) {
    hostsim_crash(&runner->sim);
    return boot(runner);
}

static parity_new_rc settle_before_stop(parity_new_runner *runner) {
    if (!hostsim_asked(&runner->sim)) return PARITY_NEW_OK;
    return settled(hostsim_settle(&runner->sim));
}

parity_new_rc new_stop(parity_new_runner *runner) {
    parity_new_rc result = settle_before_stop(runner);
    if (result != PARITY_NEW_OK) return result;
    new_crash_before_stop(runner);
    return hostsim_stop(&runner->sim) == ROOT_EXIT_OK ? PARITY_NEW_OK : PARITY_NEW_E_HOST;
}

static parity_new_rc move_dense(parity_new_runner *runner, int64_t now) {
    if (now > runner->case_now) {
        hostsim_advance(&runner->sim, (uint64_t)(now - runner->case_now) * PARITY_NEW_SECOND_MS);
        runner->counts.stalls++;
    }
    hostsim_wall_set(&runner->sim, now);
    runner->case_now = now;
    return PARITY_NEW_OK;
}

static void record_settle(parity_new_runner *runner, int64_t now) {
    if (runner->settle_count >= CASE_STEPS) return;
    runner->settle[runner->settle_count] = (parity_new_settle){now, hostsim_wall_ms(&runner->sim) / PARITY_NEW_SECOND_MS};
    runner->settle_count++;
}

static parity_new_rc move_asked(parity_new_runner *runner, int64_t now) {
    int64_t wall = hostsim_wall_ms(&runner->sim);
    int64_t target = now * PARITY_NEW_SECOND_MS;
    parity_new_rc result = PARITY_NEW_OK;
    if (now > runner->case_now) runner->counts.stalls++;
    if (now < runner->case_now) {
        hostsim_wall_set(&runner->sim, now);
    } else if (target > wall) {
        hostsim_advance(&runner->sim, (uint64_t)(target - wall));
        result = settled_or_booted(runner, hostsim_settle_calm(&runner->sim));
    }
    runner->case_now = now;
    record_settle(runner, now);
    return result;
}

parity_new_rc new_move_clock(parity_new_runner *runner, int64_t now) {
    if (hostsim_asked(&runner->sim)) {
        return move_asked(runner, now);
    }
    return move_dense(runner, now);
}

static int run_rest(parity_new_runner *runner, uint64_t until, parity_new_rc *result) {
    uint64_t now = hostsim_now(&runner->sim);
    *result = settled_or_booted(runner, HOSTSIM_CRASHED);
    if (*result != PARITY_NEW_OK || now >= until) return HOSTSIM_RUNNING;
    return hostsim_run_for(&runner->sim, until - now);
}

parity_new_rc new_ticks(parity_new_runner *runner, uint32_t ticks) {
    uint64_t until = hostsim_now(&runner->sim) + (uint64_t)ticks * PARITY_NEW_SECOND_MS;
    parity_new_rc result = PARITY_NEW_OK;
    int code = hostsim_run_for(&runner->sim, (uint64_t)ticks * PARITY_NEW_SECOND_MS);
    runner->case_now += ticks;
    if (code == HOSTSIM_CRASHED && runner->crash.place != NULL) {
        code = run_rest(runner, until, &result);
    }
    if (result != PARITY_NEW_OK) return result;
    if (code != HOSTSIM_RUNNING) {
        return settled_or_booted(runner, code);
    }
    return new_settle(runner);
}
