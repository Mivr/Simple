#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture.h"

enum { FAULT_TURN = 3, SERVE_TURNS = 40 };

typedef void (*setup_fn)(void);

typedef struct exit_case {
    const char *name;
    setup_fn setup;
    int code;
    const char *said;
} exit_case;

static bool loaded_at_check;
static uint32_t faults_armed;

static bool recording_check(void *context, char *problem, uint32_t capacity) {
    (void)context;
    (void)problem;
    (void)capacity;
    loaded_at_check = !fx_store_zero();
    return true;
}

static bool failing_check(void *context, char *problem, uint32_t capacity) {
    (void)context;
    loaded_at_check = !fx_store_zero();
    memcpy(problem, "stub", capacity < 5u ? capacity : 5u);
    return false;
}

static void fsync_fails(uint32_t turn) {
    if (!fx_memory.listening || turn < FAULT_TURN || faults_armed > 0) return;
    faults_armed++;
    fx_data_fault(SIMFS_FAULT_FSYNC_IO, 1);
}

static void space_runs_low(uint32_t turn) {
    evhost_space space;
    if (!fx_memory.listening || turn < FAULT_TURN || faults_armed > 0) return;
    faults_armed++;
    (void)evhost_space_read(&fx_memory.host, &space);
    fx_data_room((space.step_mark + space.push_mark) / 2u);
}

static void check_fails(void) { fx_config.check = failing_check; }
static void binding_misfits(void) { fx_bindings[fx_config.binding_count++] = (root_binding){.kind = FX_SEND, .driver = ROOT_DRIVER_CONSOLE}; }
static void data_refused(void) { fx_refused_place = ROOT_PLACE_DATA; }
static void lock_busy(void) { fx_lock_busy = true; }
static void blobs_refused(void) { fx_refused_place = ROOT_PLACE_BLOBS; }
static void file_poisoned(void) { (void)fx_data_put("events.raw.poisoned", "0\n"); }
static void outlet_unbound(void) { (void)fx_drop_binding(FX_REQUEST); }
static void no_endpoint(void) { fx_set_endpoint(NULL, false); }
static void port_in_use(void) { fx_port_in_use = true; }
static void signal_while_serving(void) {}
static void host_fails(void) { fx_on_turn = fsync_fails; }
static void low_space_then_signal(void) { fx_on_turn = space_runs_low; }

static const exit_case CASES[] = {
    {"check", check_fails, ROOT_EXIT_FAILED, "demo: the tool table is invalid: stub"},
    {"misfit", binding_misfits, ROOT_EXIT_FAILED, "does not fit the application"},
    {"data", data_refused, ROOT_EXIT_FAILED, "demo: cannot open the data directory: /srv/demo"},
    {"lock", lock_busy, ROOT_EXIT_FAILED, "demo: another server is already running on /srv/demo/events.raw.lock"},
    {"blobs", blobs_refused, ROOT_EXIT_FAILED, "demo: cannot open the blob directory: /srv/demo/blobs"},
    {"poisoned", file_poisoned, ROOT_EXIT_FAILED, "demo: the event file is poisoned"},
    {"unbound", outlet_unbound, ROOT_EXIT_FAILED, "demo: the outlet front 4106 has no driver"},
    {"endpoint", no_endpoint, ROOT_EXIT_FAILED, "demo: the tool table is invalid: no endpoint"},
    {"port", port_in_use, ROOT_EXIT_FAILED, "demo: cannot listen on 127.0.0.1: the port is in use"},
    {"signal", signal_while_serving, ROOT_EXIT_OK, "serving http://127.0.0.1:8080/mcp"},
    {"host", host_fails, ROOT_EXIT_HOST, "demo: appending to the event log failed; stopping so that a restart replays the log"},
    {"low", low_space_then_signal, ROOT_EXIT_OK, "demo: low disk space: "},
};

static bool access_zero(void) {
    const unsigned char *bytes = (const unsigned char *)&fx_memory.access;
    for (size_t index = 0; index < sizeof fx_memory.access; index++) {
        if (bytes[index] != 0) return false;
    }
    return fx_memory.why[0] == '\0';
}

static void run_case(ctest_t *test, const exit_case *item) {
    root_fx_reset();
    loaded_at_check = false;
    faults_armed = 0;
    fx_config.check = recording_check;
    item->setup();
    CHECK_EQ_I64(test, fx_serve(SERVE_TURNS), item->code);
    CHECK(test, loaded_at_check);
    CHECK(test, fx_said(item->said));
    CHECK(test, fx_store_zero());
    CHECK(test, access_zero());
    CHECK(test, !fx_lock_held);
    CHECK(test, !fx_memory.listening);
    CHECK(test, !plis_is_listening(fx_world.listener));
}

static void t_the_store_is_zero_at_every_exit(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof CASES / sizeof CASES[0]; index++) run_case(test, &CASES[index]);
}

static void t_a_host_failure_exits_3_and_a_restart_replays(ctest_t *test) {
    root_fx_reset();
    faults_armed = 0;
    fx_on_turn = fsync_fails;
    CHECK_EQ_I64(test, fx_serve(SERVE_TURNS), ROOT_EXIT_HOST);
    CHECK(test, fx_said_error("demo: appending to the event log failed; stopping so that a restart replays the log"));
    CHECK(test, fx_turns < SERVE_TURNS);
    fx_on_turn = NULL;
    fx_data_fault(SIMFS_FAULT_NONE, 0);
    fx_lines_reset();
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_OK);
    CHECK(test, fx_said("serving http://127.0.0.1:8080/mcp"));
}

static void refuse_a_push(uint32_t turn) {
    evhost_input input = {.system = FX_FRONT, .kind = FX_SEND, .len = 0, .payload = NULL};
    if (!fx_memory.listening || turn < FAULT_TURN || faults_armed > 0) return;
    faults_armed++;
    (void)drv_inlet_push(&fx_memory.sockets.inlet, &input);
}

static void t_a_refused_push_reports_its_cause(ctest_t *test) {
    root_fx_reset();
    faults_armed = 0;
    fx_on_turn = refuse_a_push;
    CHECK_EQ_I64(test, fx_serve(SERVE_TURNS), ROOT_EXIT_HOST);
    CHECK(test, fx_said_error("demo: the host stopped: EVHOST_NOT_INPUT"));
    CHECK(test, !fx_said("NOT_OPEN"));
    CHECK_EQ_I64(test, fx_memory.sockets.inlet.last_rc, EVHOST_NOT_INPUT);
}

static void t_a_stop_before_the_listen_exits_0(ctest_t *test) {
    root_fx_reset();
    CHECK_EQ_I64(test, fx_serve(0), ROOT_EXIT_OK);
    CHECK(test, !fx_said("serving"));
    CHECK_EQ_U64(test, fx_turns, 1);
    CHECK(test, fx_store_zero());
    CHECK(test, !fx_lock_held);
}

static void t_the_store_holds_the_access_values_while_serving(ctest_t *test) {
    root_fx_reset();
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_OK);
    CHECK(test, fx_store_loaded_while_running);
    CHECK(test, fx_store_zero());
}

CTEST_SUITE("root_exit",
            {"the_store_is_zero_at_every_exit", t_the_store_is_zero_at_every_exit},
            {"a_host_failure_exits_3_and_a_restart_replays", t_a_host_failure_exits_3_and_a_restart_replays},
            {"a_refused_push_reports_its_cause", t_a_refused_push_reports_its_cause},
            {"a_stop_before_the_listen_exits_0", t_a_stop_before_the_listen_exits_0},
            {"the_store_holds_the_access_values_while_serving", t_the_store_holds_the_access_values_while_serving})
