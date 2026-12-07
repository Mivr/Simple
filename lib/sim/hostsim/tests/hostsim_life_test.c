#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/fixture.h"

enum { OTHER_FILES = 8, OTHER_BYTES = 50331648, HOUR_MS = 3600000, FILE_MOST = 1048576 };

typedef struct life_run {
    unsigned char bytes[FILE_MOST];
    size_t len;
    uint32_t lines;
    char last[HOSTSIM_LINE_BYTES];
} life_run;

static life_run stepped;
static life_run whole;

static _Alignas(16) unsigned char other_storage[OTHER_BYTES + 65536];
static simfs_t other_files;

static bool serving(void) {
    return fix_init() && fix_start() == HOSTSIM_RUNNING && hostsim_quiesce(&fix_sim) == HOSTSIM_RUNNING;
}

static void t_quiesce_answers_every_due_client(ctest_t *test) {
    CHECK(test, serving());
    for (uint32_t index = 0; index < 3; index++) CHECK_EQ_U64(test, fix_call(hostsim_now(&fix_sim), NULL), index + 1u);
    CHECK_EQ_I64(test, hostsim_quiesce(&fix_sim), HOSTSIM_RUNNING);
    for (uint32_t client = 1; client <= 3; client++) {
        CHECK(test, hostsim_settled(&fix_sim, client));
        CHECK(test, fix_answer_has(client, "present 0 verdict 00"));
    }
    CHECK_EQ_U64(test, fix_book_of()->received, 3);
    CHECK_EQ_U64(test, fix_book_of()->closed, 3);
}

static void t_quiesce_leaves_a_future_client_waiting(ctest_t *test) {
    uint64_t began;
    uint32_t client;
    CHECK(test, serving());
    began = hostsim_now(&fix_sim);
    client = fix_call(began + 60000, NULL);
    CHECK_EQ_I64(test, hostsim_quiesce(&fix_sim), HOSTSIM_RUNNING);
    CHECK(test, hostsim_now(&fix_sim) - began < 60000);
    CHECK(test, !hostsim_client_of(&fix_sim, client)->accepted);
    CHECK_EQ_I64(test, hostsim_run_for(&fix_sim, 61000), HOSTSIM_RUNNING);
    CHECK(test, fix_answer_has(client, "present 0 verdict 00"));
    CHECK(test, hostsim_client_of(&fix_sim, client)->accepted_ms >= began + 60000);
}

static void t_a_held_lock_stops_the_start(ctest_t *test) {
    CHECK(test, fix_init());
    fix_sim.lock_busy = true;
    CHECK_EQ_I64(test, fix_start(), ROOT_EXIT_FAILED);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "hostsim: another server is already running on /srv/hostsim/events.raw.lock"),
                 1);
    CHECK(test, !hostsim_running(&fix_sim));
    fix_sim.lock_busy = false;
    CHECK_EQ_I64(test, fix_start(), HOSTSIM_RUNNING);
}

static void t_a_port_in_use_stops_the_start(ctest_t *test) {
    CHECK(test, fix_init());
    fix_sim.port_in_use = true;
    CHECK_EQ_I64(test, fix_start(), ROOT_EXIT_FAILED);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "hostsim: cannot listen on 127.0.0.1: the port is in use"), 1);
    CHECK(test, !fix_sim.lock_held);
    CHECK(test, !hostsim_running(&fix_sim));
}

static void t_a_stop_releases_the_lock_and_the_listener(ctest_t *test) {
    CHECK(test, serving());
    CHECK(test, fix_sim.lock_held);
    CHECK(test, plis_is_listening(&fix_sim.listener));
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK(test, !fix_sim.lock_held);
    CHECK(test, !plis_is_listening(&fix_sim.listener));
    CHECK_EQ_I64(test, hostsim_turn(&fix_sim), ROOT_EXIT_OK);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK(test, fix_replays_same());
}

static void t_a_crash_drops_open_connections_and_a_restart_replays(ctest_t *test) {
    static const char HALF[] = "POST /mcp HTTP/1.1\r\nHost: 127.0.0.1\r\n";
    uint32_t client;
    CHECK(test, serving());
    client = hostsim_client_at(&fix_sim, hostsim_now(&fix_sim), HALF, sizeof HALF - 1u);
    CHECK_EQ_I64(test, hostsim_run_for(&fix_sim, 1000), HOSTSIM_RUNNING);
    CHECK(test, hostsim_client_of(&fix_sim, client)->accepted);
    hostsim_crash(&fix_sim);
    CHECK(test, hostsim_client_of(&fix_sim, client)->dropped);
    CHECK_EQ_U64(test, hostsim_answer_of(&fix_sim, client).len, 0);
    CHECK(test, !fix_sim.lock_held);
    CHECK(test, fix_replays_same());
    CHECK_EQ_I64(test, fix_start(), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "serving http://127.0.0.1:8080/mcp, events replayed 0"), 1);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "serving http://127.0.0.1:8080/mcp, events replayed "), 2);
    CHECK_EQ_U64(test, fix_book_of()->starts, 2);
}

static void t_the_data_files_may_be_any_port(ctest_t *test) {
    hostsim_config config = {.root = &fix_root};
    ports_kfs_t files;
    uint64_t free_bytes = 0;
    CHECK(test, fix_init());
    CHECK(test, simfs_init(&other_files, other_storage, sizeof other_storage, OTHER_FILES, OTHER_BYTES));
    config.data = simfs_port(&other_files);
    CHECK(test, hostsim_init(&fix_sim, &config));
    CHECK_EQ_I64(test, fix_start(), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    files = hostsim_files(&fix_sim, HOSTSIM_PLACE_DATA);
    CHECK(test, files.ctx == &other_files);
    CHECK_EQ_I64(test, files.ops->free_bytes(files.ctx, &free_bytes), PORTS_KFS_OK);
    CHECK(test, free_bytes < OTHER_BYTES);
    files = simfs_port(&fix_sim.data_fs);
    CHECK_EQ_I64(test, files.ops->free_bytes(files.ctx, &free_bytes), PORTS_KFS_OK);
    CHECK_EQ_U64(test, free_bytes, HOSTSIM_DATA_BYTES);
    CHECK(test, fix_replays_same());
}

static void t_a_stall_is_one_tick_with_the_missed_seconds(ctest_t *test) {
    uint64_t ticks;
    uint64_t seconds;
    CHECK(test, serving());
    ticks = fix_book_of()->ticks;
    seconds = fix_book_of()->seconds;
    hostsim_advance(&fix_sim, HOUR_MS);
    CHECK_EQ_I64(test, hostsim_turn(&fix_sim), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, fix_book_of()->ticks - ticks, 1);
    CHECK(test, fix_book_of()->seconds - seconds >= 3600);
    CHECK(test, fix_book_of()->seconds - seconds <= 3602);
}

static bool keep_run(life_run *run) {
    ports_kfs_t files = hostsim_files(&fix_sim, HOSTSIM_PLACE_DATA);
    const hostsim_line *last = hostsim_line_at(&fix_sim, hostsim_line_count(&fix_sim) - 1u);
    run->lines = hostsim_line_count(&fix_sim);
    if (last != NULL) memcpy(run->last, last->text, sizeof run->last);
    return files.ops->read_at(files.ctx, core_str_from_cstr("events.raw"), 0, run->bytes, sizeof run->bytes,
                              &run->len) == PORTS_KFS_OK;
}

static void t_a_stepped_process_writes_what_root_run_writes(ctest_t *test) {
    uint32_t calls;
    CHECK(test, fix_init());
    CHECK_EQ_I64(test, fix_start(), HOSTSIM_RUNNING);
    CHECK(test, fix_call(hostsim_now(&fix_sim), NULL) == 1);
    for (uint32_t turn = 0; turn < 5; turn++) CHECK_EQ_I64(test, hostsim_turn(&fix_sim), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK(test, keep_run(&stepped));
    calls = fix_sim.turns;
    CHECK(test, fix_init());
    CHECK(test, fix_call(hostsim_now(&fix_sim), NULL) == 1);
    fix_sim.stop_after = calls - 1u;
    CHECK_EQ_I64(test, root_run(&fix_sim.world, &fix_sim.memory, &fix_root, &fix_sim.words), ROOT_EXIT_OK);
    CHECK(test, keep_run(&whole));
    CHECK(test, stepped.len > 0);
    CHECK_EQ_MEM(test, stepped.bytes, stepped.len, whole.bytes, whole.len);
    CHECK_EQ_U64(test, stepped.lines, whole.lines);
    CHECK_EQ_STR(test, stepped.last, whole.last);
    CHECK(test, fix_answer_has(1, "present 0 verdict 00"));
}

CTEST_SUITE("hostsim_life",
            {"a_stepped_process_writes_what_root_run_writes", t_a_stepped_process_writes_what_root_run_writes},
            {"quiesce_answers_every_due_client", t_quiesce_answers_every_due_client},
            {"quiesce_leaves_a_future_client_waiting", t_quiesce_leaves_a_future_client_waiting},
            {"a_held_lock_stops_the_start", t_a_held_lock_stops_the_start},
            {"a_port_in_use_stops_the_start", t_a_port_in_use_stops_the_start},
            {"a_stop_releases_the_lock_and_the_listener", t_a_stop_releases_the_lock_and_the_listener},
            {"a_crash_drops_open_connections_and_a_restart_replays",
             t_a_crash_drops_open_connections_and_a_restart_replays},
            {"the_data_files_may_be_any_port", t_the_data_files_may_be_any_port},
            {"a_stall_is_one_tick_with_the_missed_seconds", t_a_stall_is_one_tick_with_the_missed_seconds})
