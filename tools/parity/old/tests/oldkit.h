#ifndef TOOLS_PARITY_OLD_TESTS_OLDKIT_H
#define TOOLS_PARITY_OLD_TESTS_OLDKIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "tools/parity/old/parity_old.h"

enum { OLDKIT_LINE_BYTES = 1048576 };

parity_old_runner *oldkit_runner(void);
bool oldkit_fresh_files(void);
ports_kfs_t oldkit_files(void);
void oldkit_prepare(void);
parity_old_rc oldkit_run(const char *text);
parity_old_rc oldkit_run_again(const char *text);
const char *oldkit_transcript(void);
const char *oldkit_line(uint32_t step);
bool oldkit_line_starts(uint32_t step, const char *start);
bool oldkit_line_holds(uint32_t step, const char *needle);
size_t oldkit_log_bytes(void);
size_t oldkit_called_times(int64_t *times, size_t capacity);

#endif
