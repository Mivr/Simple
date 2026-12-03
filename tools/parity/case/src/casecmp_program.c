#include <stdio.h>

#include "tools/parity/case/casecmp.h"
#include "tools/parity/case/casecmp_program.h"

enum { FILE_COUNT = 5, READ_ROOM = CASECMP_FILE_BYTES + 1 };

static char file_room[FILE_COUNT][READ_ROOM];
static casecmp_accepted accepted_entries;

static const char usage_text[] =
    "usage: parity_compare <case id> <old transcript> <new transcript> <old dump> <new dump> <accepted differences>\n";

static void put_problem(core_buf_t *report, const char *lead, const char *path) {
    core_buf_put_str(report, core_str_from_cstr(lead));
    core_buf_put_str(report, core_str_from_cstr(path));
    core_buf_put_char(report, '\n');
}

static bool read_stream(FILE *stream, char *room, size_t *len) {
    bool failed;
    *len = fread(room, 1, READ_ROOM, stream);
    failed = ferror(stream) != 0;
    return fclose(stream) == 0 && !failed;
}

static bool read_whole(const char *path, char *room, core_str_t *bytes, core_buf_t *report) {
    FILE *stream = fopen(path, "rb");
    size_t len = 0;
    if (stream == NULL) {
        put_problem(report, "cannot open ", path);
        return false;
    }
    if (!read_stream(stream, room, &len)) {
        put_problem(report, "cannot read ", path);
        return false;
    }
    if (len > CASECMP_FILE_BYTES) {
        put_problem(report, "larger than 8388608 bytes: ", path);
        return false;
    }
    *bytes = (core_str_t){room, len};
    return true;
}

static bool read_files(char **arguments, core_str_t *bytes, core_buf_t *report) {
    for (int index = 0; index < FILE_COUNT; index++) {
        if (!read_whole(arguments[index + 2], file_room[index], &bytes[index], report)) {
            return false;
        }
    }
    return true;
}

static casecmp_exit exit_of(casecmp_verdict verdict) {
    if (verdict == CASECMP_PASS) {
        return CASECMP_EXIT_PASS;
    }
    return verdict == CASECMP_FAIL ? CASECMP_EXIT_FAIL : CASECMP_EXIT_ERROR;
}

static casecmp_exit judge_files(const char *case_id, const core_str_t *bytes, core_buf_t *report) {
    casecmp_input input = {core_str_from_cstr(case_id), {bytes[0], bytes[1]}, {bytes[2], bytes[3]}};
    casecmp_counts counts;
    casecmp_verdict verdict;
    if (casecmp_read(&accepted_entries, bytes[4], report) != CASE_OK) {
        core_buf_put_char(report, '\n');
        return CASECMP_EXIT_ERROR;
    }
    verdict = casecmp_run(&input, &accepted_entries, &counts, report);
    if (verdict == CASECMP_E_ARG) {
        put_problem(report, "the case id is not 1 to 64 bytes of A-Z, a-z, 0-9, _, . and -: ", case_id);
    }
    return exit_of(verdict);
}

casecmp_exit casecmp_program(int count, char **arguments, core_buf_t *report) {
    core_str_t bytes[FILE_COUNT];
    if (arguments == NULL || count != FILE_COUNT + 2) {
        core_buf_put_str(report, core_str_from_cstr(usage_text));
        return CASECMP_EXIT_ERROR;
    }
    if (!read_files(arguments, bytes, report)) {
        return CASECMP_EXIT_ERROR;
    }
    return judge_files(arguments[1], bytes, report);
}
