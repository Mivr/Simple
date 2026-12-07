#include <stdio.h>

#include "tools/loggen/loggen_program.h"

static char report_room[4096];

int main(int count, char **arguments) {
    core_buf_t report;
    loggen_exit result;
    size_t written;
    if (!core_buf_init(&report, report_room, sizeof report_room)) {
        return LOGGEN_EXIT_USAGE;
    }
    result = loggen_program(count, arguments, &report);
    written = fwrite(report_room, 1, core_buf_len(&report), stderr);
    if (written != core_buf_len(&report) || fflush(stderr) != 0) {
        return LOGGEN_EXIT_USAGE;
    }
    return (int)result;
}
