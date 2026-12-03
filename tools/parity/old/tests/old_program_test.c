#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/old/parity_old_program.h"

enum { SLOTS = 8, PATH_BYTES = 1024, READ_BYTES = 1 << 20, REPORT_BYTES = 8192, ARGUMENTS = 6 };

enum { CASE_PATH, BODY_PATH, DIRECTORY, TRANSCRIPT, LOG_FILE, GOLDEN, LOG_IN_DIRECTORY, ROWS_FILE };

static char paths[SLOTS][PATH_BYTES];
static char read_room[READ_BYTES];
static size_t read_length;
static char report_room[REPORT_BYTES];
static core_buf_t report;

static const char real_case[] =
    "case real\nat 1760000000\ncall token:caller05 people.add {\"name\":\"Cy Example\"}\n"
    "answer signin keys 200 parity_old_empty_keys.json\nat +61\ncall token:second_key_own_kid people.list {}\n"
    "call token:caller05 people.list {}\n";

static void place(int slot, const char *name) {
    const char *directory = getenv("TMPDIR");
    (void)snprintf(paths[slot], PATH_BYTES, "%s/%s", directory == NULL ? "/tmp" : directory, name);
}

static bool write_text(const char *path, const char *text) {
    FILE *stream = fopen(path, "wb");
    size_t length = strlen(text);
    bool complete;
    if (stream == NULL) {
        return false;
    }
    complete = fwrite(text, 1, length, stream) == length;
    return fclose(stream) == 0 && complete;
}

static const char *read_text(const char *path) {
    FILE *stream = fopen(path, "rb");
    memset(read_room, 0, sizeof read_room);
    read_length = 0;
    if (stream == NULL) {
        return "";
    }
    read_length = fread(read_room, 1, sizeof read_room - 1u, stream);
    return fclose(stream) == 0 ? read_room : "";
}

static parity_old_exit program(int count, const char *command, int first, int second) {
    char *arguments[ARGUMENTS] = {"parity_old", (char *)(uintptr_t)command, paths[first], paths[second], paths[TRANSCRIPT],
                                  paths[LOG_FILE]};
    if (!core_buf_init(&report, report_room, sizeof report_room)) {
        return PARITY_OLD_EXIT_USAGE;
    }
    return parity_old_program(count, arguments, &report);
}

static bool prepare(void) {
    place(CASE_PATH, "parity_old_case.txt");
    place(BODY_PATH, "parity_old_empty_keys.json");
    place(DIRECTORY, "parity_old_real");
    place(TRANSCRIPT, "parity_old_transcript.txt");
    place(LOG_FILE, "parity_old_sim.dlog");
    place(GOLDEN, "parity_old_golden");
    place(LOG_IN_DIRECTORY, "parity_old_real/club.dlog");
    place(ROWS_FILE, "parity_old_golden/rows/people.txt");
    (void)remove(paths[LOG_IN_DIRECTORY]);
    return write_text(paths[CASE_PATH], real_case) && write_text(paths[BODY_PATH], "{\"keys\":[]}");
}

static void t_takes_a_real_directory(ctest_t *test) {
    size_t first_log;
    CHECK(test, prepare());
    CHECK_EQ_I64(test, program(5, "run", CASE_PATH, DIRECTORY), PARITY_OLD_EXIT_OK);
    CHECK(test, strstr(read_text(paths[TRANSCRIPT]), "case real\n1 0 Added.\\nperson 2: Cy Example; no email; active\\n\n2 0 \n3 1 ") ==
                    read_room);
    CHECK(test, strstr(read_text(paths[TRANSCRIPT]), "\n4 0 Active people: 2.\\nperson 1: caller05;") != NULL);
    first_log = strlen(read_text(paths[LOG_IN_DIRECTORY])) > 0 ? read_length : 0;
    CHECK(test, first_log > 0);
    CHECK_EQ_I64(test, program(5, "run", CASE_PATH, DIRECTORY), PARITY_OLD_EXIT_OK);
    CHECK(test, strstr(read_text(paths[TRANSCRIPT]), "person 3: Cy Example; no email; active") != NULL);
    (void)read_text(paths[LOG_IN_DIRECTORY]);
    CHECK(test, read_length > first_log);
    CHECK_EQ_I64(test, program(3, "seed", DIRECTORY, DIRECTORY), PARITY_OLD_EXIT_USAGE);
    CHECK(test, strncmp(report_room, "the directory already holds a log: ", 35) == 0);
}

static void t_runs_on_the_simulated_files_and_writes_golden(ctest_t *test) {
    char dash[] = "-";
    CHECK(test, prepare());
    memcpy(paths[DIRECTORY], dash, sizeof dash);
    CHECK_EQ_I64(test, program(6, "sim", CASE_PATH, DIRECTORY), PARITY_OLD_EXIT_OK);
    CHECK(test, strncmp(read_text(paths[TRANSCRIPT]), "case real\n1 0 Added.", 20) == 0);
    (void)read_text(paths[LOG_FILE]);
    CHECK(test, read_length > 32);
    CHECK_EQ_I64(test, program(3, "golden", GOLDEN, GOLDEN), PARITY_OLD_EXIT_OK);
    CHECK(test, strncmp(read_text(paths[ROWS_FILE]), "family.order 1\nfamily.name people\n", 34) == 0);
}

static void t_a_bad_command_line_is_refused(ctest_t *test) {
    CHECK(test, prepare());
    CHECK_EQ_I64(test, program(2, "nothing", CASE_PATH, CASE_PATH), PARITY_OLD_EXIT_USAGE);
    CHECK(test, strncmp(report_room, "usage: parity_old run", 21) == 0);
    CHECK_EQ_I64(test, program(4, "run", CASE_PATH, DIRECTORY), PARITY_OLD_EXIT_USAGE);
    CHECK(test, write_text(paths[CASE_PATH], "case broken\n"));
    CHECK_EQ_I64(test, program(5, "run", CASE_PATH, DIRECTORY), PARITY_OLD_EXIT_USAGE);
    CHECK_EQ_STR(test, report_room, "the case has no step\n");
    CHECK(test, write_text(paths[CASE_PATH], "case stop\nat 1750000000\ncall token:nobody people.list {}\n"));
    CHECK_EQ_I64(test, program(5, "run", CASE_PATH, DIRECTORY), PARITY_OLD_EXIT_FAIL);
    CHECK_EQ_STR(test, report_room, "the case stopped: a token name the key fixture does not hold\n");
    CHECK_EQ_STR(test, read_text(paths[TRANSCRIPT]), "case stop\n");
}

CTEST_SUITE("old_program",
            {"takes_a_real_directory", t_takes_a_real_directory},
            {"runs_on_the_simulated_files_and_writes_golden", t_runs_on_the_simulated_files_and_writes_golden},
            {"a_bad_command_line_is_refused", t_a_bad_command_line_is_refused})
