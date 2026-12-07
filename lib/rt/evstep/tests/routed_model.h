#ifndef LIB_RT_EVSTEP_TESTS_ROUTED_MODEL_H
#define LIB_RT_EVSTEP_TESTS_ROUTED_MODEL_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evstep/tests/relay.h"

void routed_model_run(const uint8_t *data, size_t size);

#endif
