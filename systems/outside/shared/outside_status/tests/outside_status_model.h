#ifndef SYSTEMS_OUTSIDE_SHARED_OUTSIDE_STATUS_TESTS_OUTSIDE_STATUS_MODEL_H
#define SYSTEMS_OUTSIDE_SHARED_OUTSIDE_STATUS_TESTS_OUTSIDE_STATUS_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/outside/shared/outside_status/tests/outside_status_bench.h"

typedef struct model_adapter {
    int64_t last_ok;
    int64_t last_failure;
    int64_t started;
    uint32_t call;
    uint32_t skipped;
    uint8_t outcome;
} model_adapter;

typedef struct model_status {
    model_adapter adapters[OUTSIDE_STATUS_ADAPTERS];
} model_status;

void outside_status_model_apply(model_status *model, uint16_t kind, const unsigned char *bytes, int64_t time_us);
bool outside_status_model_matches(const model_status *model, const outside_status_status *state);

#endif
