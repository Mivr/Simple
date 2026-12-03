#include <stdio.h>

#include "tools/parity/old/parity_old_program.h"

static char report_room[PARITY_OLD_REPORT_BYTES];

int main(int count, char **arguments) {
    core_buf_t report;
    parity_old_exit result;
    size_t written;
    if (!core_buf_init(&report, report_room, sizeof report_room)) {
        return PARITY_OLD_EXIT_USAGE;
    }
    result = parity_old_program(count, arguments, &report);
    written = fwrite(report_room, 1, core_buf_len(&report), stderr);
    if (written != core_buf_len(&report) || fflush(stderr) != 0) {
        return PARITY_OLD_EXIT_USAGE;
    }
    return (int)result;
}
