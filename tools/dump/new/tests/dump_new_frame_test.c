#include <string.h>

#include "ctest/ctest.h"
#include "tools/dump/new/tests/dumpkit.h"

enum { NAMES_BYTES = 256, TORN_BYTES = 7, EMPTY_LINES = 7, SELECTORS_IN_CLUB = 26 };

static size_t refusals;
static dump_new_report report;
static dump_new_config config;
static char names_before[NAMES_BYTES];
static char names_after[NAMES_BYTES];

static bool refuse_second(void *context, core_str_t line) {
    (void)context;
    (void)line;
    return refusals++ == 0;
}

static void t_an_empty_file_dumps_initial_states(ctest_t *test) {
    CHECK(test, dumpkit_prepare_empty());
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_OK);
    CHECK_EQ_U64(test, dumpkit_new_count(), EMPTY_LINES);
    CHECK_EQ_STR(test, dumpkit_new_line(0), "calendar.counts events=0 series=0 rejected=0");
    CHECK_EQ_STR(test, dumpkit_new_line(1), "people.counts people=0 rejected=0");
    CHECK_EQ_STR(test, dumpkit_new_line(2),
                 "reservations.counts records=0 last_change=0 dropped=0 rejected=0 waiting=0 failed=0 bookings_waiting=0 "
                 "texts_refused=0");
    CHECK_EQ_STR(test, dumpkit_new_line(3), "sync.icash initial=1");
    CHECK_EQ_STR(test, dumpkit_new_line(6), "sync.viva initial=1");
    CHECK_EQ_U64(test, dumpkit_initial_count(), SELECTORS_IN_CLUB);
    CHECK_EQ_U64(test, dumpkit_initial_equal_count(), SELECTORS_IN_CLUB);
    CHECK_EQ_U64(test, report.lines, EMPTY_LINES + SELECTORS_IN_CLUB);
}

static void t_no_side_file_is_written(ctest_t *test) {
    size_t bytes_before = 0;
    size_t bytes_after = 0;
    CHECK(test, dumpkit_prepare_rich());
    CHECK(test, dumpkit_append_to_new("torn!!!", TORN_BYTES));
    CHECK_EQ_U64(test, dumpkit_new_names(names_before, sizeof names_before), 1);
    uint32_t checksum = dumpkit_new_checksum(&bytes_before);
    uint64_t fsyncs = dumpkit_new_fsyncs();
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_OK);
    CHECK_EQ_U64(test, dumpkit_new_names(names_after, sizeof names_after), 1);
    CHECK_EQ_STR(test, names_after, names_before);
    CHECK_EQ_U64(test, dumpkit_new_fsyncs(), fsyncs);
    CHECK_EQ_U64(test, dumpkit_new_checksum(&bytes_after), checksum);
    CHECK_EQ_U64(test, bytes_after, bytes_before);
    CHECK_EQ_U64(test, report.replay.torn_bytes, TORN_BYTES);
}

static void t_a_missing_file_is_a_replay_failure(ctest_t *test) {
    CHECK(test, dumpkit_reset());
    CHECK_EQ_I64(test, dumpkit_dump_new(&report), DUMP_NEW_REPLAY);
    CHECK_EQ_I64(test, report.replay.result, EVREPLAY_MISSING);
    CHECK_EQ_U64(test, dumpkit_new_count(), 0);
}

static void t_too_little_memory_is_a_replay_failure(ctest_t *test) {
    CHECK(test, dumpkit_prepare_empty());
    config = dumpkit_new_config(dumpkit_new_files());
    config.memory_bytes = 1024;
    CHECK_EQ_I64(test, dumpkit_run_config(&config, &report), DUMP_NEW_REPLAY);
    CHECK_EQ_I64(test, report.replay.result, EVREPLAY_MEMORY);
}

static void t_bad_arguments_are_refused(ctest_t *test) {
    CHECK(test, dumpkit_prepare_empty());
    config = dumpkit_new_config(dumpkit_new_files());
    CHECK_EQ_I64(test, dump_new_run(&config, NULL), DUMP_NEW_ARG);
    CHECK_EQ_I64(test, dump_new_run(NULL, &report), DUMP_NEW_ARG);
    config.work = NULL;
    CHECK_EQ_I64(test, dump_new_run(&config, &report), DUMP_NEW_ARG);
    config = dumpkit_new_config(dumpkit_new_files());
    config.sink.line = NULL;
    CHECK_EQ_I64(test, dump_new_run(&config, &report), DUMP_NEW_ARG);
    config = dumpkit_new_config(dumpkit_new_files());
    config.memory = NULL;
    CHECK_EQ_I64(test, dump_new_run(&config, &report), DUMP_NEW_ARG);
}

static void t_a_refusing_sink_stops_the_dump(ctest_t *test) {
    CHECK(test, dumpkit_prepare_empty());
    config = dumpkit_new_config(dumpkit_new_files());
    config.sink = (dump_new_sink){NULL, refuse_second};
    refusals = 0;
    CHECK_EQ_I64(test, dump_new_run(&config, &report), DUMP_NEW_SINK);
    CHECK_EQ_U64(test, report.replay.result, EVREPLAY_SAME);
}

CTEST_SUITE("dump_new_frame", {"an_empty_file_dumps_initial_states", t_an_empty_file_dumps_initial_states},
            {"no_side_file_is_written", t_no_side_file_is_written},
            {"a_missing_file_is_a_replay_failure", t_a_missing_file_is_a_replay_failure},
            {"too_little_memory_is_a_replay_failure", t_too_little_memory_is_a_replay_failure},
            {"bad_arguments_are_refused", t_bad_arguments_are_refused},
            {"a_refusing_sink_stops_the_dump", t_a_refusing_sink_stops_the_dump})
