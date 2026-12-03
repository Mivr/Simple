#ifndef TOOLS_PARITY_SWEEP_TESTS_SWEEPKIT_H
#define TOOLS_PARITY_SWEEP_TESTS_SWEEPKIT_H

#include <stdbool.h>
#include <stddef.h>

#include "tools/parity/case/case.h"
#include "tools/parity/sweep/sweep.h"

const sweep_list_t *sweepkit_list(void);
core_str_t sweepkit_golden(void);
bool sweepkit_index_of(const char *name, size_t *index);
const char *sweepkit_case(const char *name);
size_t sweepkit_lines(const char *text, const char *prefix);
bool sweepkit_has_line(const char *text, const char *line);

#endif
