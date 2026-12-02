#ifndef LIB_RT_EVSTEP_TESTS_EXPECT_H
#define LIB_RT_EVSTEP_TESTS_EXPECT_H

#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/kit.h"

ev_step_refused expect_want(ev_refusal reason, uint16_t kind, uint16_t emit_kind);
void expect_refusal(ctest_t *test, const lab_kit *kit, const ev_step_refused *want);
void expect_done(ctest_t *test, const lab_kit *kit, uint32_t records);

#endif
