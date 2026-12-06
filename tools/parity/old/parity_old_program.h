#ifndef TOOLS_PARITY_OLD_PARITY_OLD_PROGRAM_H
#define TOOLS_PARITY_OLD_PARITY_OLD_PROGRAM_H

#include "lib/base/core/buf.h"

enum {
    PARITY_OLD_TRANSCRIPT_BYTES = 8388608,
    PARITY_OLD_REPORT_BYTES = 65536,
    PARITY_OLD_SIM_FILES = 8,
    PARITY_OLD_SIM_DATA = 67108864,
    PARITY_OLD_PATH_BYTES = 4096,
    PARITY_OLD_CHUNK_BYTES = 65536
};

typedef enum parity_old_exit { PARITY_OLD_EXIT_OK = 0, PARITY_OLD_EXIT_FAIL = 1, PARITY_OLD_EXIT_USAGE = 2 } parity_old_exit;

parity_old_exit parity_old_program(int count, char **arguments, core_buf_t *report);

#endif
