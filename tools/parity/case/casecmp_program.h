#ifndef TOOLS_PARITY_CASE_CASECMP_PROGRAM_H
#define TOOLS_PARITY_CASE_CASECMP_PROGRAM_H

#include "lib/base/core/buf.h"

enum { CASECMP_FILE_BYTES = 8388608, CASECMP_REPORT_BYTES = 1048576 };

typedef enum casecmp_exit { CASECMP_EXIT_PASS = 0, CASECMP_EXIT_FAIL = 1, CASECMP_EXIT_ERROR = 2 } casecmp_exit;

casecmp_exit casecmp_program(int count, char **arguments, core_buf_t *report);

#endif
