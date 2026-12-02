#ifndef LIB_RT_EVSTEP_TESTS_EXPECT_H
#define LIB_RT_EVSTEP_TESTS_EXPECT_H

#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/kit.h"

ev_step_refused expect_want(ev_refusal reason, uint16_t kind, uint16_t emit_kind);
void expect_refusal(ctest_t *test, const lab_kit *kit, const ev_step_refused *want);
void expect_done(ctest_t *test, const lab_kit *kit, uint32_t records);
probe_go expect_order(uint16_t act, uint16_t arg);
lab_kit *expect_cheat(ctest_t *test, probe_go order, bool check_states, evstep_rc expected);
void expect_cheat_refused(ctest_t *test, uint16_t act, uint16_t arg, ev_refusal reason);
void expect_twin_runs(ctest_t *test, uint16_t act, uint32_t records);

#endif
