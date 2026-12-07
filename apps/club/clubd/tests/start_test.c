#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/tests/kit.h"
#include "ctest/ctest.h"

static char *const serve_words[] = {"--dir", "/srv/clubd", "--port", "8080", "--credentials", "/etc/hostsim/credentials"};

static void check_refused(ctest_t *test, const char *text) {
    char line[200] = "clubd: ";
    strcat(line, text);
    CHECK_EQ_I64(test, kit_run_serve(serve_words, 6), ROOT_EXIT_FAILED);
    CHECK(test, kit_said_error(line));
    CHECK_EQ_U64(test, kit_said("serving"), 0);
    CHECK_EQ_U64(test, kit_said("dropped"), 0);
}

static bool allowed(uint8_t place, uint8_t refused) {
    return place != refused;
}

static bool no_data(void *context, uint8_t place, const char *path, ports_kfs_t *files) {
    (void)path;
    if (!allowed(place, ROOT_PLACE_DATA)) return false;
    *files = hostsim_files(context, place);
    return true;
}

static bool no_blobs(void *context, uint8_t place, const char *path, ports_kfs_t *files) {
    (void)path;
    if (!allowed(place, ROOT_PLACE_BLOBS)) return false;
    *files = hostsim_files(context, place);
    return true;
}

static void t_an_unopened_data_directory_is_refused(ctest_t *test) {
    CHECK(test, kit_ready(NULL));
    clubd_kit_sim.world.open = no_data;
    check_refused(test, "cannot open the data directory: /srv/clubd");
}

static void t_an_unopened_blob_directory_is_refused(ctest_t *test) {
    CHECK(test, kit_ready(NULL));
    clubd_kit_sim.world.open = no_blobs;
    check_refused(test, "cannot open the blob directory: /srv/clubd/blobs");
}

static void t_a_held_lock_says_another_server_runs(ctest_t *test) {
    CHECK(test, kit_ready(NULL));
    clubd_kit_sim.lock_busy = true;
    check_refused(test, "another server is already running on /srv/clubd/events.raw.lock");
    CHECK(test, !kit_data_has("events.raw"));
}

static void t_a_poisoned_file_is_refused(ctest_t *test) {
    CHECK(test, kit_ready(NULL));
    CHECK(test, kit_data_put("events.raw.poisoned", "1024\n"));
    check_refused(test, "the event file is poisoned; reboot or verify it, then run clubd unpoison");
}

static void t_a_port_in_use_is_refused(ctest_t *test) {
    CHECK(test, kit_ready(NULL));
    clubd_kit_sim.port_in_use = true;
    check_refused(test, "cannot listen on 127.0.0.1: the port is in use");
}

static void t_a_start_says_the_serving_line_and_exits_0(ctest_t *test) {
    CHECK(test, kit_ready(NULL));
    CHECK_EQ_I64(test, kit_run_serve(serve_words, 6), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, kit_said("serving http://127.0.0.1:8080/mcp, events replayed 0, torn bytes cut 0"), 1);
    CHECK(test, kit_data_has("events.raw"));
    CHECK_EQ_U64(test, kit_said("dropped"), 0);
}

static void t_a_restart_replays_the_log(ctest_t *test) {
    CHECK(test, kit_ready(NULL));
    CHECK_EQ_I64(test, kit_run_serve(serve_words, 6), ROOT_EXIT_OK);
    CHECK_EQ_I64(test, kit_run_serve(serve_words, 6), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, kit_said("serving http://127.0.0.1:8080/mcp, events replayed 0, torn bytes cut 0"), 1);
    CHECK_EQ_U64(test, kit_said(", torn bytes cut 0"), 2);
    CHECK_EQ_U64(test, kit_said("events replayed 0,"), 1);
}

static void t_a_torn_end_is_cut_and_said(ctest_t *test) {
    ports_kfs_t files;
    CHECK(test, kit_ready(NULL));
    CHECK_EQ_I64(test, kit_run_serve(serve_words, 6), ROOT_EXIT_OK);
    files = hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA);
    CHECK_EQ_I64(test, files.ops->append_sync(files.ctx, core_str_from_cstr("events.raw"), "abc", 3), PORTS_KFS_OK);
    CHECK_EQ_I64(test, kit_run_serve(serve_words, 6), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, kit_said("clubd: cut 3 bytes from the end of events.raw at offset"), 1);
    CHECK(test, kit_data_has("events.raw.cut"));
}

CTEST_SUITE("clubd_start",
            {"an_unopened_data_directory_is_refused", t_an_unopened_data_directory_is_refused},
            {"an_unopened_blob_directory_is_refused", t_an_unopened_blob_directory_is_refused},
            {"a_held_lock_says_another_server_runs", t_a_held_lock_says_another_server_runs},
            {"a_poisoned_file_is_refused", t_a_poisoned_file_is_refused},
            {"a_port_in_use_is_refused", t_a_port_in_use_is_refused},
            {"a_start_says_the_serving_line_and_exits_0", t_a_start_says_the_serving_line_and_exits_0},
            {"a_restart_replays_the_log", t_a_restart_replays_the_log},
            {"a_torn_end_is_cut_and_said", t_a_torn_end_is_cut_and_said})
