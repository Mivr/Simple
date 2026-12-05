#ifndef TOOLS_BENCH_PERF_SRC_PERF_INTERNAL_H
#define TOOLS_BENCH_PERF_SRC_PERF_INTERNAL_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "tools/parity/case/case.h"
#include "tools/parity/new/parity_new.h"

bool perf_request_build(parity_new_runner *runner, const case_call *call, core_buf_t *out);

#endif
