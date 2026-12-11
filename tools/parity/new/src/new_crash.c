#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "lib/mod/outcall/outcall.h"
#include "tools/parity/new/src/new_internal.h"

static const uint64_t print_start = 14695981039346656037u;
static const uint64_t print_prime = 1099511628211u;
static const uint8_t print_gap = 0xffu;
static const char calls_selector[] = "outcall.calls";

void new_crash_clear(parity_new_runner *runner) {
    memset(&runner->crash, 0, sizeof runner->crash);
}

bool parity_new_crash_place(parity_new_runner *runner, simfs_t *place) {
    if (runner == NULL || place == NULL) return false;
    runner->crash.place = place;
    return true;
}

bool parity_new_crash_watch(parity_new_runner *runner, const char *service, core_str_t operation) {
    if (runner == NULL || service == NULL || operation.len == 0 || operation.len > sizeof runner->crash.operation) {
        return false;
    }
    runner->crash.service = service;
    memcpy(runner->crash.operation, operation.ptr, operation.len);
    runner->crash.operation_length = operation.len;
    return true;
}

bool parity_new_crash_arm(parity_new_runner *runner, uint64_t die_at) {
    if (runner == NULL || runner->crash.place == NULL || die_at == 0) return false;
    runner->crash.die_at = die_at;
    return true;
}

void new_crash_arm_now(parity_new_runner *runner) {
    uint64_t steps;
    simfs_fault_t fault = {.kind = SIMFS_FAULT_DIE, .arg = 0};
    if (runner->crash.place == NULL || runner->crash.die_at == 0) return;
    steps = simfs_steps(runner->crash.place);
    if (runner->crash.die_at <= steps) return;
    fault.arg = runner->crash.die_at - steps;
    (void)hostsim_fault(&runner->sim, HOSTSIM_PLACE_DATA, &fault);
}

static uint64_t print_more(uint64_t print, core_str_t bytes) {
    for (size_t index = 0; index < bytes.len; index++) {
        print ^= (uint8_t)bytes.ptr[index];
        print *= print_prime;
    }
    print ^= print_gap;
    return print * print_prime;
}

static void print_request(parity_new_crash *crash, const parity_outside_request *request, bool is_watched) {
    uint64_t print = print_more(print_more(print_more(print_start, request->method), request->path), request->body);
    for (uint32_t index = 0; index < crash->printed; index++) {
        if (crash->prints[index] == print) {
            crash->repeats++;
            if (is_watched) crash->watched_repeats++;
            return;
        }
    }
    if (crash->printed < PARITY_NEW_CRASH_PRINTS) crash->prints[crash->printed++] = print;
}

static bool watched(const parity_new_crash *crash, const parity_outside_route *route) {
    core_str_t operation = {crash->operation, crash->operation_length};
    if (crash->service == NULL || route->service == NULL) return false;
    return strcmp(crash->service, route->service) == 0 && core_str_eq(parity_outside_operation(route), operation);
}

void new_crash_served(parity_new_runner *runner, const parity_outside_call *call) {
    parity_new_crash *crash = &runner->crash;
    bool is_watched;
    if (crash->place == NULL) return;
    is_watched = watched(crash, &call->route);
    print_request(crash, &call->request, is_watched);
    if (!is_watched) return;
    crash->served++;
    if (crash->served == 1) crash->served_at = simfs_steps(crash->place);
}

void new_crash_before_stop(parity_new_runner *runner) {
    uint32_t bytes = 0;
    const outcall_calls *calls;
    char name[PARITY_OUTSIDE_OPERATION_BYTES];
    int written;
    if (runner->crash.place == NULL || runner->crash.service == NULL) return;
    written = snprintf(name, sizeof name, "%s/%s", runner->crash.service, calls_selector);
    if (written < 0 || (size_t)written >= sizeof name) return;
    calls = hostsim_state(&runner->sim, CLUB_OUTSIDE, name, &bytes);
    runner->crash.open_calls = calls != NULL && bytes == sizeof *calls ? calls->count : UINT32_MAX;
}
