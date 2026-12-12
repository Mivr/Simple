#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/asked.h"
#include "lib/sim/hostsim/tests/wake.h"
#include "tools/clockcheck/clockcheck.h"

enum { READ_BYTES = 16777216, PERIOD_S = 5, OWED = 3, RUN_MS = 20000 };

static _Alignas(16) unsigned char read_buffer[READ_BYTES];
static clockcheck_work work;
static clockcheck_report report;

static bool started(bool asked, uint32_t owed) {
    memset(&wake_given, 0, sizeof wake_given);
    wake_given.asked = asked;
    asked_given = (asked_plan){.owed = owed, .period_s = PERIOD_S, .forget = false};
    return wake_init() && hostsim_start(&wake_sim) == HOSTSIM_RUNNING;
}

static clockcheck_rc checked(void) {
    clockcheck_config config = {.application = wake_sim.config.root->host->application,
                                .files = hostsim_files(&wake_sim, HOSTSIM_PLACE_DATA),
                                .file_name = core_str_from_cstr("events.raw"),
                                .buffer = read_buffer,
                                .buffer_bytes = READ_BYTES,
                                .work = &work,
                                .controlled = true};
    memset(&report, 0, sizeof report);
    return clockcheck_run(&config, &report);
}

static void t_an_asked_run_passes_every_rule(ctest_t *test) {
    CHECK(test, started(true, OWED));
    CHECK_EQ_I64(test, hostsim_settle(&wake_sim), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, hostsim_run_for(&wake_sim, RUN_MS), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, checked(), CLOCKCHECK_OK);
    CHECK_EQ_U64(test, report.processes, 1);
    CHECK_EQ_U64(test, report.first_ticks, 1);
    CHECK_EQ_U64(test, report.ticks, OWED + 2);
    CHECK_EQ_U64(test, report.wakes, report.first_ticks + report.ticks + 1u);
    CHECK_EQ_U64(test, report.dense_ticks, 0);
    CHECK_EQ_U64(test, report.skips, 0);
}

static void t_a_restarted_asked_run_is_two_processes(ctest_t *test) {
    CHECK(test, started(true, OWED));
    CHECK_EQ_I64(test, hostsim_run_for(&wake_sim, RUN_MS), HOSTSIM_RUNNING);
    hostsim_crash(&wake_sim);
    CHECK_EQ_I64(test, hostsim_start(&wake_sim), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, hostsim_run_for(&wake_sim, RUN_MS), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, checked(), CLOCKCHECK_OK);
    CHECK_EQ_U64(test, report.processes, 2);
    CHECK(test, report.ticks > 0);
}

static void t_a_dense_run_is_skipped(ctest_t *test) {
    CHECK(test, started(false, 0));
    CHECK_EQ_I64(test, hostsim_run_for(&wake_sim, RUN_MS), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, checked(), CLOCKCHECK_OK);
    CHECK_EQ_U64(test, report.ticks, 0);
    CHECK(test, report.dense_ticks > 0);
}

static void t_a_module_that_stops_asking_leaves_a_sound_log(ctest_t *test) {
    memset(&wake_given, 0, sizeof wake_given);
    wake_given.asked = true;
    asked_given = (asked_plan){.owed = 0, .period_s = PERIOD_S, .forget = true};
    CHECK(test, wake_init() && hostsim_start(&wake_sim) == HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, hostsim_run_for(&wake_sim, RUN_MS), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, checked(), CLOCKCHECK_OK);
    CHECK_EQ_U64(test, report.first_ticks, 1);
    CHECK_EQ_U64(test, report.ticks, 0);
}

static void t_a_missing_file_is_reported(ctest_t *test) {
    clockcheck_config config;
    CHECK(test, started(true, 0));
    config = (clockcheck_config){.application = wake_sim.config.root->host->application,
                                 .files = hostsim_files(&wake_sim, HOSTSIM_PLACE_DATA),
                                 .file_name = core_str_from_cstr("absent.raw"),
                                 .buffer = read_buffer,
                                 .buffer_bytes = READ_BYTES,
                                 .work = &work};
    CHECK_EQ_I64(test, clockcheck_run(&config, &report), CLOCKCHECK_FILE);
    CHECK_EQ_I64(test, report.file, RAWFILE_MISSING);
}

CTEST_SUITE("clockcheck_file",
            {"an_asked_run_passes_every_rule", t_an_asked_run_passes_every_rule},
            {"a_restarted_asked_run_is_two_processes", t_a_restarted_asked_run_is_two_processes},
            {"a_dense_run_is_skipped", t_a_dense_run_is_skipped},
            {"a_module_that_stops_asking_leaves_a_sound_log", t_a_module_that_stops_asking_leaves_a_sound_log},
            {"a_missing_file_is_reported", t_a_missing_file_is_reported})
