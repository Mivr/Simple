#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "apps/club/clubd/clubd_root.h"
#include "ctest/ctest.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/bench/perf/perf.h"
#include "tools/bench/perf/perf_program.h"

enum { PATH_BYTES = 512, WORDS = 6, MEBIBYTE_SHIFT = 20, GROUP_TEXT_BYTES = 4 };

static char case_path[PATH_BYTES];
static char output_room[PERF_OUTPUT_BYTES];
static core_buf_t output;

static const char one_add[] =
    "case perf\nat 1760000000\nticks 1\ncall token:caller01 people.add {\"name\":\"Perf One\"}\n";

static const char *saved_case(void) {
    const char *directory = getenv("TMPDIR");
    FILE *stream;
    bool complete;
    int written = snprintf(case_path, sizeof case_path, "%s/perf_program.case", directory == NULL ? "." : directory);
    if (written < 0 || written >= PATH_BYTES) {
        return "";
    }
    stream = fopen(case_path, "wb");
    if (stream == NULL) {
        return "";
    }
    complete = fwrite(one_add, 1, sizeof one_add - 1u, stream) == sizeof one_add - 1u;
    return fclose(stream) == 0 && complete ? case_path : "";
}

static perf_exit run_program(int count, const char *const *words) {
    char *arguments[WORDS] = {NULL, NULL, NULL, NULL, NULL, NULL};
    for (int index = 0; index < count && index < WORDS; index++) {
        arguments[index] = (char *)(uintptr_t)words[index];
    }
    if (!core_buf_init(&output, output_room, sizeof output_room)) {
        return PERF_EXIT_USAGE;
    }
    return perf_program(count, arguments, &output);
}

static void t_entries_prints_the_entries(ctest_t *test) {
    static const char *const words[] = {"perf_bench", "entries"};
    CHECK_EQ_I64(test, run_program(2, words), PERF_EXIT_OK);
    CHECK(test, core_str_starts_with(core_buf_str(&output), core_str_from_cstr("state 1 0 ")));
}

static void t_sim_drives_a_case_on_an_empty_file(ctest_t *test) {
    const char *words[] = {"perf_bench", "sim", saved_case(), "-"};
    CHECK_EQ_I64(test, run_program(4, words), PERF_EXIT_OK);
    CHECK(test, core_str_starts_with(core_buf_str(&output), core_str_from_cstr("drive calls 1 errors 0 ticks 1 ")));
}

static void t_sim_posts_calls_together(ctest_t *test) {
    const char *words[] = {"perf_bench", "sim", saved_case(), "-", "4"};
    CHECK_EQ_I64(test, run_program(5, words), PERF_EXIT_OK);
    CHECK(test, core_str_starts_with(core_buf_str(&output), core_str_from_cstr("drive calls 1 errors 0 ticks 1 ")));
}

static void t_sim_takes_a_wider_group(ctest_t *test) {
    const char *words[] = {"perf_bench", "sim", saved_case(), "-", "2", "8"};
    CHECK_EQ_I64(test, run_program(6, words), PERF_EXIT_OK);
    CHECK(test, core_str_starts_with(core_buf_str(&output), core_str_from_cstr("drive calls 1 errors 0 ticks 1 ")));
}

static bool drove_one_call(void) {
    return core_str_starts_with(core_buf_str(&output), core_str_from_cstr("drive calls 1 errors 0 ticks 1 "));
}

static void t_sim_opens_for_every_offered_group(ctest_t *test) {
    char group[GROUP_TEXT_BYTES];
    const char *alone[] = {"perf_bench", "sim", saved_case(), "-", "1", group};
    const char *together[] = {"perf_bench", "sim", saved_case(), "-", "4", group};
    uint32_t least = club_host.group_bytes >> MEBIBYTE_SHIFT;
    CHECK_EQ_U64(test, (uint64_t)least << MEBIBYTE_SHIFT, club_host.group_bytes);
    for (uint32_t mebibytes = least; mebibytes <= PERF_WIDE_GROUP_MOST >> MEBIBYTE_SHIFT; mebibytes++) {
        CHECK(test, snprintf(group, sizeof group, "%u", (unsigned)mebibytes) > 0);
        CHECK_EQ_I64(test, run_program(6, alone), PERF_EXIT_OK);
        CHECK(test, drove_one_call());
        CHECK_EQ_I64(test, run_program(6, together), PERF_EXIT_OK);
        CHECK(test, drove_one_call());
    }
    CHECK(test, snprintf(group, sizeof group, "%u", (unsigned)(least - 1u)) > 0);
    CHECK_EQ_I64(test, run_program(6, alone), PERF_EXIT_USAGE);
}

static void t_the_simulated_disk_holds_the_push_mark_the_file_and_the_run(ctest_t *test) {
    const root_config *widest = perf_wide_root(PERF_WIDE_GROUP_MOST);
    uint64_t disk = perf_sim_disk_bytes(widest, PERF_EVENT_FILE_BYTES);
    uint64_t club = perf_sim_disk_bytes(NULL, 0);
    CHECK(test, widest != NULL);
    CHECK_EQ_U64(test, disk, hostsim_push_mark(widest) + PERF_EVENT_FILE_BYTES + PERF_RUN_BYTES);
    CHECK_EQ_U64(test, club, hostsim_push_mark(&clubd_root_config) + PERF_RUN_BYTES);
    CHECK(test, hostsim_push_mark(widest) > hostsim_push_mark(&clubd_root_config));
    CHECK(test, simfs_storage_bytes(PERF_SIM_FILES, (size_t)disk) <= PERF_SIM_STORE_BYTES);
    CHECK_EQ_U64(test, perf_sim_disk_bytes(NULL, UINT64_MAX), 0);
}

static void t_digest_runs_the_rounds_asked_for(ctest_t *test) {
    static const char *const crc[] = {"perf_bench", "digest", "crc", "2"};
    static const char *const words[] = {"perf_bench", "digest", "words", "0"};
    static const char *const other[] = {"perf_bench", "digest", "md5", "1"};
    static const char *const letters[] = {"perf_bench", "digest", "crc", "1x"};
    static const char *const empty[] = {"perf_bench", "digest", "crc", ""};
    CHECK_EQ_I64(test, run_program(4, crc), PERF_EXIT_OK);
    CHECK(test, core_str_starts_with(core_buf_str(&output), core_str_from_cstr("digest ")));
    CHECK_EQ_I64(test, run_program(4, words), PERF_EXIT_OK);
    CHECK_EQ_STR(test, core_buf_cstr(&output), "digest 0\n");
    CHECK_EQ_I64(test, run_program(4, other), PERF_EXIT_USAGE);
    CHECK_EQ_I64(test, run_program(4, letters), PERF_EXIT_USAGE);
    CHECK_EQ_I64(test, run_program(4, empty), PERF_EXIT_USAGE);
}

static void t_a_bad_group_is_refused(ctest_t *test) {
    const char *small[] = {"perf_bench", "sim", saved_case(), "-", "1", "1"};
    const char *large[] = {"perf_bench", "sim", saved_case(), "-", "1", "17"};
    const char *long_text[] = {"perf_bench", "sim", saved_case(), "-", "1", "008"};
    const char *letters[] = {"perf_bench", "sim", saved_case(), "-", "1", "8x"};
    const char *empty[] = {"perf_bench", "sim", saved_case(), "-", "1", ""};
    CHECK_EQ_I64(test, run_program(6, small), PERF_EXIT_USAGE);
    CHECK_EQ_I64(test, run_program(6, large), PERF_EXIT_USAGE);
    CHECK_EQ_I64(test, run_program(6, long_text), PERF_EXIT_USAGE);
    CHECK_EQ_I64(test, run_program(6, letters), PERF_EXIT_USAGE);
    CHECK_EQ_I64(test, run_program(6, empty), PERF_EXIT_USAGE);
}

static void t_a_bad_command_line_is_refused(ctest_t *test) {
    const char *too_many[] = {"perf_bench", "sim", saved_case(), "-", "5"};
    const char *none_together[] = {"perf_bench", "sim", saved_case(), "-", "0"};
    static const char *const nothing[] = {"perf_bench"};
    static const char *const unknown[] = {"perf_bench", "fly"};
    static const char *const no_case[] = {"perf_bench", "sim", "/nonexistent/perf.case", "-"};
    static const char *const no_file[] = {"perf_bench", "drive", "/nonexistent/perf.case", "/nonexistent"};
    const char *no_events[] = {"perf_bench", "sim", saved_case(), "/nonexistent/events.raw"};
    CHECK_EQ_I64(test, run_program(1, nothing), PERF_EXIT_USAGE);
    CHECK_EQ_I64(test, run_program(2, unknown), PERF_EXIT_USAGE);
    CHECK_EQ_I64(test, run_program(4, no_case), PERF_EXIT_USAGE);
    CHECK_EQ_I64(test, run_program(4, no_file), PERF_EXIT_USAGE);
    CHECK_EQ_I64(test, run_program(4, no_events), PERF_EXIT_USAGE);
    CHECK_EQ_I64(test, run_program(5, too_many), PERF_EXIT_USAGE);
    CHECK_EQ_I64(test, run_program(5, none_together), PERF_EXIT_USAGE);
    CHECK_EQ_I64(test, perf_program(2, NULL, &output), PERF_EXIT_USAGE);
    CHECK_EQ_I64(test, perf_program(2, NULL, NULL), PERF_EXIT_USAGE);
}

CTEST_SUITE("perf_program",
            {"entries_prints_the_entries", t_entries_prints_the_entries},
            {"sim_drives_a_case_on_an_empty_file", t_sim_drives_a_case_on_an_empty_file},
            {"sim_posts_calls_together", t_sim_posts_calls_together},
            {"sim_takes_a_wider_group", t_sim_takes_a_wider_group},
            {"a_bad_group_is_refused", t_a_bad_group_is_refused},
            {"sim_opens_for_every_offered_group", t_sim_opens_for_every_offered_group},
            {"the_simulated_disk_holds_the_push_mark_the_file_and_the_run",
             t_the_simulated_disk_holds_the_push_mark_the_file_and_the_run},
            {"digest_runs_the_rounds_asked_for", t_digest_runs_the_rounds_asked_for},
            {"a_bad_command_line_is_refused", t_a_bad_command_line_is_refused})
