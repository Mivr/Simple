#include <stdio.h>

#include "tools/parity/sweep/sweep_program.h"

static char report_room[65536];

int main(int count, char **arguments) {
    core_buf_t report;
    sweep_exit result;
    size_t written;
    if (!core_buf_init(&report, report_room, sizeof report_room)) {
        return SWEEP_EXIT_USAGE;
    }
    result = sweep_program(count, arguments, &report);
    written = fwrite(report_room, 1, core_buf_len(&report), stderr);
    if (written != core_buf_len(&report) || fflush(stderr) != 0) {
        return SWEEP_EXIT_USAGE;
    }
    return (int)result;
}
