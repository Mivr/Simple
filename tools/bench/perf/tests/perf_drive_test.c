#include <string.h>

#include "apps/club/clubd/clubd_root.h"
#include "ctest/ctest.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/bench/perf/perf.h"

enum { SIM_FILES = 8, SIM_STORE = 167772160, REPORT_BYTES = 1024, SHARED_GROUP = 8388608 };

static perf_drive_room room;
static case_file file;
static simfs_t simulated;
static _Alignas(16) unsigned char store[SIM_STORE];
static char report_room[REPORT_BYTES];

static const char two_adds[] =
    "case perf\nat 1760000000\nticks 1\n"
    "call token:caller01 people.add {\"name\":\"Perf One\"}\n"
    "call token:caller01 people.add {\"name\":\"Perf Two\"}\nticks 2\n";
static const char four_adds[] =
    "case perf\nat 1760000000\nticks 1\n"
    "call token:caller01 people.add {\"name\":\"Perf One\"}\ncall token:caller01 people.add {\"name\":\"Perf Two\"}\n"
    "call token:caller01 people.add {\"name\":\"Perf Three\"}\ncall token:caller01 people.add {\"name\":\"Perf Four\"}\n";
static const char registered_four_adds[] =
    "case perf\nat 1760000000\nticks 1\ncall token:caller01 people.add {\"name\":\"Perf Zero\"}\nticks 1\n"
    "call token:caller01 people.add {\"name\":\"Perf One\"}\ncall token:caller01 people.add {\"name\":\"Perf Two\"}\n"
    "call token:caller01 people.add {\"name\":\"Perf Three\"}\ncall token:caller01 people.add {\"name\":\"Perf Four\"}\n";
static const char refused_add[] = "case perf\nat 1760000000\ncall token:caller01 people.add {\"name\":\"\"}\n";
static const char listing[] = "case perf\nat 1760000000\ntools/list -\n";
static const char stranger[] = "case perf\nat 1760000000\ncall token:nobody99 people.add {\"name\":\"Perf\"}\n";

static perf_counts simulated_read(void *context) {
    return (perf_counts){simfs_fsyncs((const simfs_t *)context), 0, 0};
}

static perf_rc drive_text(const char *text) {
    char why_room[256];
    core_buf_t why;
    size_t disk = (size_t)perf_sim_disk_bytes(room.root, 0);
    size_t need = disk == 0 ? 0 : simfs_storage_bytes(SIM_FILES, disk);
    if (!core_buf_init(&why, why_room, sizeof why_room) || need == 0 || need > sizeof store ||
        !simfs_init(&simulated, store, need, SIM_FILES, disk) ||
        case_read(&file, core_str_from_cstr(text), &why) != CASE_OK) {
        return PERF_E_ARG;
    }
    room.probe = (perf_probe){&simulated, simulated_read};
    return perf_drive_run(&room, simfs_port(&simulated), &file);
}

static void t_calls_are_answered_without_rest(ctest_t *test) {
    CHECK_EQ_I64(test, drive_text(two_adds), PERF_OK);
    CHECK_EQ_U64(test, room.report.calls, 2);
    CHECK_EQ_U64(test, room.report.errors, 0);
    CHECK_EQ_U64(test, room.report.ticks, 3);
    CHECK(test, room.report.sim_ms < 1000u);
    CHECK(test, room.report.calls_counts.fsyncs >= 4u);
    CHECK_EQ_U64(test, room.report.calls_counts.fsyncs % 2u, 0);
    CHECK(test, room.report.start.fsyncs > 0u);
    CHECK(test, room.report.ticks_counts.fsyncs > 0u);
}

static void t_calls_posted_together_are_all_answered(ctest_t *test) {
    room.together = 4;
    CHECK_EQ_I64(test, drive_text(four_adds), PERF_OK);
    CHECK_EQ_U64(test, room.report.calls, 4);
    CHECK_EQ_U64(test, room.report.errors, 0);
}

static void t_calls_together_take_no_more_syncs_in_a_shared_group(ctest_t *test) {
    uint64_t alone;
    CHECK(test, room.root == NULL);
    CHECK_EQ_I64(test, drive_text(registered_four_adds), PERF_OK);
    alone = room.report.calls_counts.fsyncs;
    room.together = 4;
    CHECK_EQ_I64(test, drive_text(registered_four_adds), PERF_OK);
    CHECK_EQ_U64(test, room.report.calls, 5);
    CHECK_EQ_U64(test, room.report.errors, 0);
    CHECK(test, room.report.calls_counts.fsyncs <= alone);
}

static void t_four_first_calls_of_a_new_caller_are_answered_in_the_known_group(ctest_t *test) {
    room.together = 4;
    CHECK_EQ_I64(test, drive_text(four_adds), PERF_OK);
    CHECK_EQ_U64(test, room.report.calls, 4);
    CHECK_EQ_U64(test, room.report.errors, 0);
    CHECK_EQ_U64(test, room.report.sim_ms, 0);
    CHECK_EQ_U64(test, room.report.calls_counts.fsyncs, 4);
}

static void t_a_wider_group_takes_the_steps_of_calls_together(ctest_t *test) {
    uint64_t narrow;
    room.together = 4;
    CHECK_EQ_I64(test, drive_text(four_adds), PERF_OK);
    narrow = room.report.calls_counts.fsyncs;
    room.root = perf_wide_root(SHARED_GROUP);
    CHECK(test, room.root != NULL);
    CHECK_EQ_I64(test, drive_text(four_adds), PERF_OK);
    CHECK_EQ_U64(test, room.report.calls, 4);
    CHECK_EQ_U64(test, room.report.errors, 0);
    CHECK_EQ_U64(test, room.report.calls_counts.fsyncs, narrow);
}

static void t_a_group_out_of_range_is_refused(ctest_t *test) {
    CHECK(test, perf_wide_root(1u << 20) == NULL);
    CHECK(test, perf_wide_root(PERF_WIDE_GROUP_MOST + 1u) == NULL);
    CHECK(test, perf_wide_root(PERF_WIDE_GROUP_MOST) != NULL);
}

static void t_a_disk_left_below_the_push_mark_is_reported(ctest_t *test) {
    uint64_t mark = hostsim_push_mark(&clubd_root_config);
    CHECK(test, simfs_storage_bytes(SIM_FILES, mark) <= sizeof store);
    CHECK(test, simfs_init(&simulated, store, simfs_storage_bytes(SIM_FILES, mark), SIM_FILES, mark));
    CHECK(test, perf_sim_room_kept(simfs_port(&simulated), NULL));
    CHECK(test, simfs_init(&simulated, store, simfs_storage_bytes(SIM_FILES, mark - 1u), SIM_FILES, mark - 1u));
    CHECK(test, !perf_sim_room_kept(simfs_port(&simulated), NULL));
    CHECK(test, !perf_sim_room_kept((ports_kfs_t){NULL, NULL}, NULL));
}

static void t_a_refused_call_is_counted_as_an_error(ctest_t *test) {
    CHECK_EQ_I64(test, drive_text(refused_add), PERF_OK);
    CHECK_EQ_U64(test, room.report.calls, 1);
    CHECK_EQ_U64(test, room.report.errors, 1);
}

static void t_a_step_other_than_a_call_or_ticks_stops_the_drive(ctest_t *test) {
    CHECK_EQ_I64(test, drive_text(listing), PERF_E_STEP);
}

static void t_an_unknown_token_stops_the_drive(ctest_t *test) {
    CHECK_EQ_I64(test, drive_text(stranger), PERF_E_REQUEST);
}

static void t_a_null_argument_is_refused(ctest_t *test) {
    CHECK_EQ_I64(test, perf_drive_run(NULL, simfs_port(&simulated), &file), PERF_E_ARG);
    CHECK_EQ_I64(test, perf_drive_run(&room, (ports_kfs_t){NULL, NULL}, &file), PERF_E_ARG);
    CHECK_EQ_I64(test, perf_drive_run(&room, simfs_port(&simulated), NULL), PERF_E_ARG);
}

static void t_the_report_names_every_count(ctest_t *test) {
    core_buf_t out;
    CHECK(test, core_buf_init(&out, report_room, sizeof report_room));
    room.report = (perf_drive_report){.calls = 3, .errors = 1, .ticks = 2, .turns = 9, .sim_ms = 5};
    room.report.calls_counts = (perf_counts){6, 7, 8};
    perf_drive_print(&room.report, &out);
    CHECK_EQ_STR(test, core_buf_cstr(&out),
                 "drive calls 3 errors 1 ticks 2 turns 9 sim_ms 5\n"
                 "start fsyncs 0 writes 0 written 0\n"
                 "calls fsyncs 6 writes 7 written 8\n"
                 "ticks fsyncs 0 writes 0 written 0\n");
    CHECK_EQ_STR(test, perf_rc_text(PERF_E_SETTLE), "a call was not answered");
    CHECK_EQ_STR(test, perf_rc_text((perf_rc)99), "unknown result");
}

CTEST_SUITE("perf_drive",
            {"calls_are_answered_without_rest", t_calls_are_answered_without_rest},
            {"calls_posted_together_are_all_answered", t_calls_posted_together_are_all_answered},
            {"calls_together_take_no_more_syncs_in_a_shared_group", t_calls_together_take_no_more_syncs_in_a_shared_group},
            {"four_first_calls_of_a_new_caller_are_answered_in_the_known_group",
             t_four_first_calls_of_a_new_caller_are_answered_in_the_known_group},
            {"a_wider_group_takes_the_steps_of_calls_together", t_a_wider_group_takes_the_steps_of_calls_together},
            {"a_group_out_of_range_is_refused", t_a_group_out_of_range_is_refused},
            {"a_disk_left_below_the_push_mark_is_reported", t_a_disk_left_below_the_push_mark_is_reported},
            {"a_refused_call_is_counted_as_an_error", t_a_refused_call_is_counted_as_an_error},
            {"a_step_other_than_a_call_or_ticks_stops_the_drive", t_a_step_other_than_a_call_or_ticks_stops_the_drive},
            {"an_unknown_token_stops_the_drive", t_an_unknown_token_stops_the_drive},
            {"a_null_argument_is_refused", t_a_null_argument_is_refused},
            {"the_report_names_every_count", t_the_report_names_every_count})
