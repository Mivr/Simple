#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "ctest/ctest.h"
#include "tools/parity/new/parity_new_program.h"
#include "tools/parity/new/tests/seedlog.h"

enum { SLOTS = 10, PATH_BYTES = 1024, READ_BYTES = 1 << 20, REPORT_BYTES = 8192, ARGUMENTS = 6, DIRECTORY_MODE = 0700 };

enum {
    CASE_PATH,
    BODY_PATH,
    DIRECTORY,
    TRANSCRIPT,
    EVENT_FILE,
    SEED_LOG,
    FILE_IN_DIRECTORY,
    OLD_DIRECTORY,
    OLD_IN_DIRECTORY,
    FILE_IN_OLD_DIRECTORY
};

static char paths[SLOTS][PATH_BYTES];
static char read_room[READ_BYTES];
static size_t read_length;
static char report_room[REPORT_BYTES];
static core_buf_t report;

static const char real_case[] =
    "case real\nat 1760000000\ncall token:caller05 people.add {\"name\":\"Cy Example\"}\n"
    "answer signin keys 200 parity_new_empty_keys.json\nat +61\ncall token:second_key_own_kid people.list {}\n"
    "call token:caller05 people.list {}\n";

static void place(int slot, const char *name) {
    const char *directory = getenv("TMPDIR");
    (void)snprintf(paths[slot], PATH_BYTES, "%s/%s", directory == NULL ? "/tmp" : directory, name);
}

static bool write_bytes(const char *path, const void *bytes, size_t length) {
    FILE *stream = fopen(path, "wb");
    bool complete;
    if (stream == NULL) {
        return false;
    }
    complete = fwrite(bytes, 1, length, stream) == length;
    return fclose(stream) == 0 && complete;
}

static bool write_text(const char *path, const char *text) {
    return write_bytes(path, text, strlen(text));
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

static parity_new_exit program(int count, const char *command, int first, int second) {
    char *arguments[ARGUMENTS] = {"parity_new", (char *)(uintptr_t)command, paths[first], paths[second], paths[TRANSCRIPT],
                                  paths[EVENT_FILE]};
    if (!core_buf_init(&report, report_room, sizeof report_room)) {
        return PARITY_NEW_EXIT_USAGE;
    }
    return parity_new_program(count, arguments, &report);
}

static bool prepare(void) {
    place(CASE_PATH, "parity_new_case.txt");
    place(BODY_PATH, "parity_new_empty_keys.json");
    place(DIRECTORY, "parity_new_real");
    place(TRANSCRIPT, "parity_new_transcript.txt");
    place(EVENT_FILE, "parity_new_sim.raw");
    place(SEED_LOG, "parity_new_seed.dlog");
    place(FILE_IN_DIRECTORY, "parity_new_real/events.raw");
    place(OLD_DIRECTORY, "parity_new_old");
    place(OLD_IN_DIRECTORY, "parity_new_old/club.dlog");
    place(FILE_IN_OLD_DIRECTORY, "parity_new_old/events.raw");
    (void)remove(paths[FILE_IN_DIRECTORY]);
    (void)remove(paths[FILE_IN_OLD_DIRECTORY]);
    (void)remove(paths[EVENT_FILE]);
    seedlog_people();
    return write_text(paths[CASE_PATH], real_case) && write_text(paths[BODY_PATH], "{\"keys\":[]}") &&
           write_bytes(paths[SEED_LOG], seedlog_bytes().ptr, seedlog_bytes().len);
}

static void t_takes_a_real_directory(ctest_t *test) {
    size_t first_file;
    CHECK(test, prepare());
    CHECK_EQ_I64(test, program(5, "run", CASE_PATH, DIRECTORY), PARITY_NEW_EXIT_OK);
    CHECK(test, strstr(read_text(paths[TRANSCRIPT]), "case real\n1 0 Added.\\nperson 2: Cy Example; no email; active\\n\n2 0 \n3 1 ") ==
                    read_room);
    CHECK(test, strstr(read_text(paths[TRANSCRIPT]), "\n4 0 Active people: 2.\\nperson 1: caller05;") != NULL);
    (void)read_text(paths[FILE_IN_DIRECTORY]);
    first_file = read_length;
    CHECK(test, first_file > 0);
    CHECK_EQ_I64(test, program(5, "run", CASE_PATH, DIRECTORY), PARITY_NEW_EXIT_OK);
    CHECK(test, strstr(read_text(paths[TRANSCRIPT]), "person 3: Cy Example; no email; active") != NULL);
    (void)read_text(paths[FILE_IN_DIRECTORY]);
    CHECK(test, read_length > first_file);
}

static void t_converts_the_old_log_of_a_directory(ctest_t *test) {
    CHECK(test, prepare());
    (void)mkdir(paths[OLD_DIRECTORY], DIRECTORY_MODE);
    CHECK(test, write_bytes(paths[OLD_IN_DIRECTORY], seedlog_bytes().ptr, seedlog_bytes().len));
    CHECK_EQ_I64(test, program(5, "run", CASE_PATH, OLD_DIRECTORY), PARITY_NEW_EXIT_OK);
    CHECK(test, strstr(read_text(paths[TRANSCRIPT]), "1 0 Added.\\nperson 4: Cy Example; no email; active") != NULL);
    (void)read_text(paths[FILE_IN_OLD_DIRECTORY]);
    CHECK(test, read_length > 0);
    CHECK_EQ_I64(test, program(5, "run", CASE_PATH, OLD_DIRECTORY), PARITY_NEW_EXIT_OK);
    CHECK(test, strstr(read_text(paths[TRANSCRIPT]), "1 0 Added.\\nperson 5: Cy Example; no email; active") != NULL);
}

static void t_runs_on_the_simulated_files_and_keeps_the_file(ctest_t *test) {
    CHECK(test, prepare());
    CHECK_EQ_I64(test, program(6, "sim", CASE_PATH, SEED_LOG), PARITY_NEW_EXIT_OK);
    CHECK(test, strstr(read_text(paths[TRANSCRIPT]), "1 0 Added.\\nperson 4: Cy Example; no email; active") != NULL);
    (void)read_text(paths[EVENT_FILE]);
    CHECK(test, read_length > 64);
    CHECK(test, write_bytes(paths[SEED_LOG], seedlog_bytes().ptr, 8));
    CHECK_EQ_I64(test, program(6, "sim", CASE_PATH, SEED_LOG), PARITY_NEW_EXIT_FAIL);
    CHECK_EQ_STR(test, report_room, "the case stopped: the seed log could not be converted\n");
    paths[SEED_LOG][0] = '-';
    paths[SEED_LOG][1] = '\0';
    CHECK_EQ_I64(test, program(6, "sim", CASE_PATH, SEED_LOG), PARITY_NEW_EXIT_OK);
    CHECK(test, strstr(read_text(paths[TRANSCRIPT]), "1 0 Added.\\nperson 2: Cy Example; no email; active") != NULL);
}

static void t_a_bad_command_line_is_refused(ctest_t *test) {
    CHECK(test, prepare());
    CHECK_EQ_I64(test, program(2, "nothing", CASE_PATH, CASE_PATH), PARITY_NEW_EXIT_USAGE);
    CHECK(test, strncmp(report_room, "usage: parity_new run", 21) == 0);
    CHECK_EQ_I64(test, program(4, "run", CASE_PATH, DIRECTORY), PARITY_NEW_EXIT_USAGE);
    CHECK(test, write_text(paths[CASE_PATH], "case broken\n"));
    CHECK_EQ_I64(test, program(5, "run", CASE_PATH, DIRECTORY), PARITY_NEW_EXIT_USAGE);
    CHECK_EQ_STR(test, report_room, "the case has no step\n");
    CHECK(test, write_text(paths[CASE_PATH], "case stop\nat 1750000000\ncall token:nobody people.list {}\n"));
    CHECK_EQ_I64(test, program(5, "run", CASE_PATH, DIRECTORY), PARITY_NEW_EXIT_FAIL);
    CHECK_EQ_STR(test, report_room, "the case stopped: a token name the key fixture does not hold\n");
    CHECK_EQ_STR(test, read_text(paths[TRANSCRIPT]), "case stop\n");
}

CTEST_SUITE("new_program",
            {"takes_a_real_directory", t_takes_a_real_directory},
            {"converts_the_old_log_of_a_directory", t_converts_the_old_log_of_a_directory},
            {"runs_on_the_simulated_files_and_keeps_the_file", t_runs_on_the_simulated_files_and_keeps_the_file},
            {"a_bad_command_line_is_refused", t_a_bad_command_line_is_refused})
