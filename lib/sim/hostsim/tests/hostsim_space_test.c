#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/fixture.h"

static void t_low_space_holds_requests_until_room_returns(ctest_t *test) {
    uint32_t first;
    uint32_t second;
    CHECK(test, fix_init());
    CHECK_EQ_I64(test, fix_start(), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, hostsim_quiesce(&fix_sim), HOSTSIM_RUNNING);
    hostsim_room(&fix_sim, fix_sim.memory.push_mark - 1u);
    CHECK_EQ_I64(test, hostsim_turn(&fix_sim), HOSTSIM_RUNNING);
    first = fix_call(hostsim_now(&fix_sim), NULL);
    second = fix_call(hostsim_now(&fix_sim) + 500, NULL);
    CHECK_EQ_I64(test, hostsim_run_for(&fix_sim, 5000), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "hostsim: low disk space: "), 1);
    CHECK_EQ_U64(test, hostsim_answer_of(&fix_sim, first).len, 0);
    CHECK_EQ_U64(test, hostsim_answer_of(&fix_sim, second).len, 0);
    CHECK_EQ_U64(test, fix_book_of()->received, 0);
    hostsim_room_back(&fix_sim);
    CHECK_EQ_I64(test, hostsim_quiesce(&fix_sim), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "hostsim: disk space recovered"), 1);
    CHECK(test, fix_answer_has(first, "present 0 verdict 00"));
    CHECK(test, fix_answer_has(second, "present 0 verdict 00"));
    CHECK(test, hostsim_client_of(&fix_sim, first)->closed_ms <= hostsim_client_of(&fix_sim, second)->closed_ms);
    CHECK_EQ_U64(test, fix_book_of()->received, 2);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK(test, fix_replays_same());
}

static void t_the_room_is_measured_from_the_files_in_use(ctest_t *test) {
    ports_kfs_t files;
    uint64_t free_bytes = 0;
    CHECK(test, fix_init());
    CHECK_EQ_I64(test, fix_start(), HOSTSIM_RUNNING);
    hostsim_room(&fix_sim, 4096);
    files = hostsim_files(&fix_sim, HOSTSIM_PLACE_DATA);
    CHECK_EQ_I64(test, files.ops->free_bytes(files.ctx, &free_bytes), PORTS_KFS_OK);
    CHECK_EQ_U64(test, free_bytes, 4096);
    hostsim_room(&fix_sim, 8192);
    CHECK_EQ_I64(test, files.ops->free_bytes(files.ctx, &free_bytes), PORTS_KFS_OK);
    CHECK_EQ_U64(test, free_bytes, 8192);
    hostsim_room_back(&fix_sim);
    CHECK_EQ_I64(test, files.ops->free_bytes(files.ctx, &free_bytes), PORTS_KFS_OK);
    CHECK(test, free_bytes > 8192);
}

static void t_the_push_mark_is_known_before_the_start(ctest_t *test) {
    evhost_space space;
    uint64_t mark;
    CHECK(test, fix_init());
    mark = hostsim_push_mark(&fix_root);
    CHECK(test, mark > evhost_drain_bytes(fix_root.host));
    CHECK_EQ_I64(test, fix_start(), HOSTSIM_RUNNING);
    CHECK(test, evhost_space_read(&fix_sim.memory.host, &space));
    CHECK_EQ_U64(test, space.push_mark, mark);
    CHECK_EQ_U64(test, fix_sim.memory.push_mark, mark);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
}

static void t_no_push_mark_without_a_host(ctest_t *test) {
    root_config bare = fix_root;
    CHECK_EQ_U64(test, hostsim_push_mark(NULL), 0);
    bare.host = NULL;
    CHECK_EQ_U64(test, hostsim_push_mark(&bare), 0);
}

CTEST_SUITE("hostsim_space",
            {"the_push_mark_is_known_before_the_start", t_the_push_mark_is_known_before_the_start},
            {"no_push_mark_without_a_host", t_no_push_mark_without_a_host},
            {"low_space_holds_requests_until_room_returns", t_low_space_holds_requests_until_room_returns},
            {"the_room_is_measured_from_the_files_in_use", t_the_room_is_measured_from_the_files_in_use})
