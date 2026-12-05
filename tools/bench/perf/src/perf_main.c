#include <stdio.h>

#include "tools/bench/perf/perf_program.h"

static char output_room[PERF_OUTPUT_BYTES];

int main(int count, char **arguments) {
    core_buf_t out;
    perf_exit result;
    if (!core_buf_init(&out, output_room, sizeof output_room)) {
        return PERF_EXIT_USAGE;
    }
    result = perf_program(count, arguments, &out);
    if (fwrite(output_room, 1, core_buf_len(&out), result == PERF_EXIT_OK ? stdout : stderr) != core_buf_len(&out)) {
        return PERF_EXIT_USAGE;
    }
    return fflush(stdout) == 0 && fflush(stderr) == 0 ? (int)result : PERF_EXIT_USAGE;
}
