#include <stdio.h>

#include "tools/bench/phase3/phase3_new_program.h"

static char output_room[PHASE3_NEW_OUTPUT_BYTES];

int main(int count, char **arguments) {
    core_buf_t out;
    phase3_new_exit result;
    if (!core_buf_init(&out, output_room, sizeof output_room)) {
        return PHASE3_NEW_EXIT_USAGE;
    }
    result = phase3_new_program(count, arguments, &out);
    if (fwrite(output_room, 1, core_buf_len(&out), result == PHASE3_NEW_EXIT_OK ? stdout : stderr) != core_buf_len(&out)) {
        return PHASE3_NEW_EXIT_USAGE;
    }
    return fflush(stdout) == 0 && fflush(stderr) == 0 ? (int)result : PHASE3_NEW_EXIT_USAGE;
}
