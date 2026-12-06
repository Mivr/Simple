#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/bulk.h"

enum { STEPS = 60, FIRST_SEQ = 1000, SEQ_GAP = 8 };

static void next_step(lab_kit *kit, uint64_t seq) {
    memset(kit->area.bytes, 0, kit->area.used);
    kit->area.used = 0;
    kit->input.head.seq = seq;
    memcpy(kit->payload, &seq, sizeof seq);
}

static void t_a_twenty_megabyte_plan_steps_with_every_state_checked(ctest_t *test) {
    lab_kit *kit = bulk_open(&bulk_large);
    uint32_t done = 0;
    uint64_t total = 0;
    CHECK_EQ_U64(test, kit->built, EVPLAN_OK);
    for (uint32_t state = 0; state < BULK_STATES; state++) total += bulk_large.states[state].count;
    CHECK(test, total > 20u * 1000u * 1000u);
    bulk_prepare(kit, FIRST_SEQ);
    CHECK(test, kit->engine.check_states);
    for (uint32_t step = 0; step < STEPS; step++) {
        next_step(kit, FIRST_SEQ + (uint64_t)step * SEQ_GAP);
        if (kit_run(kit) == EVSTEP_DONE && kit->result.records == 1) done++;
    }
    CHECK_EQ_U64(test, done, STEPS);
    CHECK_EQ_U64(test, bulk_large.states[BULK_KEEP_STATE].bytes[BULK_OWNED_AT],
                 (unsigned char)(bulk_initial_byte(BULK_OWNED_AT) + STEPS));
}

CTEST_SUITE("evstep_bulk_steps", {"a_twenty_megabyte_plan_steps_with_every_state_checked",
                                  t_a_twenty_megabyte_plan_steps_with_every_state_checked})
