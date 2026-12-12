#include "lib/sim/hostsim/tests/asked_steps.h"

#include <string.h>

#include "lib/sim/hostsim/tests/asked.h"
#include "lib/sim/hostsim/tests/wake.h"

enum { STEP_MS = 37, RESET_AFTER_MS = 5 };

static const char REQUEST[] = "GET /mcp HTTP/1.1\r\nHost: 127.0.0.1\r\n";
enum { REQUEST_BYTES = sizeof REQUEST - 1u };
static const hostsim_probe probes[] = {{.module = &asked_module, .probe = &asked_probe}};

asked_tally asked_counted;
hostsim_gap asked_last_gap;

bool asked_fuzz_open(uint32_t owed, uint32_t period_s) {
    memset(&wake_given, 0, sizeof wake_given);
    memset(&asked_counted, 0, sizeof asked_counted);
    wake_given.asked = true;
    asked_given = (asked_plan){.owed = owed, .period_s = period_s, .forget = false};
    return wake_init() && hostsim_start(&wake_sim) == HOSTSIM_RUNNING;
}

static bool reset_client(uint8_t value) {
    uint64_t now = hostsim_now(&wake_sim);
    uint32_t client = hostsim_client_at(&wake_sim, now, REQUEST, REQUEST_BYTES);
    asked_counted.resets++;
    if (client == UINT32_MAX) return true;
    return hostsim_client_reset(&wake_sim, client, now + RESET_AFTER_MS + value);
}

static int32_t restart(void) {
    asked_counted.restarts++;
    hostsim_crash(&wake_sim);
    return hostsim_start(&wake_sim);
}

static int32_t run(uint8_t step, uint8_t value) {
    switch (step % ASKED_STEPS) {
        case ASKED_STEP_RUN: asked_counted.runs++; return hostsim_run_for(&wake_sim, (uint64_t)value * STEP_MS);
        case ASKED_STEP_SETTLE: asked_counted.settles++; return hostsim_settle(&wake_sim);
        case ASKED_STEP_RESET: return reset_client(value) ? hostsim_turn(&wake_sim) : HOSTSIM_CRASHED;
        case ASKED_STEP_RESTART: return restart();
        default: asked_counted.turns++; return hostsim_turn(&wake_sim);
    }
}

bool asked_fuzz_step(uint8_t step, uint8_t value) {
    asked_counted.code = run(step, value);
    if (asked_counted.code != HOSTSIM_RUNNING) {
        asked_counted.failed_step = step;
        return false;
    }
    if (!hostsim_clock_gap(&wake_sim, probes, 1, &asked_last_gap)) return true;
    asked_counted.gaps++;
    return false;
}
