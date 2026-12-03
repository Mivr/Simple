#include "tools/parity/sweep/src/sweep_internal.h"

static sweep_job shared;

sweep_job *sweep_job_shared(void) {
    return &shared;
}
