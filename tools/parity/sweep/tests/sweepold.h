#ifndef TOOLS_PARITY_SWEEP_TESTS_SWEEPOLD_H
#define TOOLS_PARITY_SWEEP_TESTS_SWEEPOLD_H

#include <stdbool.h>
#include <stddef.h>

#include "tools/parity/old/parity_old.h"

parity_old_rc sweepold_run(const char *name);
const char *sweepold_transcript(void);
size_t sweepold_steps(void);
size_t sweepold_lines(void);

#endif
