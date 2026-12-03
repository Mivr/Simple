#include <stdio.h>

#include "tools/parity/case/casecmp_program.h"

static char report_room[CASECMP_REPORT_BYTES];

int main(int count, char **arguments) {
    core_buf_t report;
    casecmp_exit result;
    size_t written;
    if (!core_buf_init(&report, report_room, sizeof report_room)) {
        return CASECMP_EXIT_ERROR;
    }
    result = casecmp_program(count, arguments, &report);
    written = fwrite(report_room, 1, core_buf_len(&report), stdout);
    if (written != core_buf_len(&report) || fflush(stdout) != 0) {
        return CASECMP_EXIT_ERROR;
    }
    if (core_buf_overflow(&report) && fputs("the report was cut at 1048576 bytes\n", stderr) < 0) {
        return CASECMP_EXIT_ERROR;
    }
    return (int)result;
}
