#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_crash.h"
#include "apps/demo/exit/variant/variant.h"
#include "systems/demo_kiosk/foreign/kiosk_foreign.h"

static exit_states inside;
static exit_states folded;
static uint32_t refold_checks;
static uint32_t refold_mismatches;

static void compare_with_refold(const evhost_delivery *delivery) {
    if (delivery->again) return;
    refold_checks++;
    if (!exit_host_states(&exit_host, &inside)) refold_mismatches++;
    exit_fold(exit_walk(), &folded);
    if (exit_states_differ(&inside, &folded) != 0) refold_mismatches++;
}

static uint32_t refusal_of(uint32_t count, uint16_t system, rawfile_type type) {
    for (uint32_t index = 0; index < count; index++) {
        const exit_record *record = &exit_records[index];
        if (record->system == system && record->type == type && record->kind == EV_KIND_STEP_REFUSED) return index;
    }
    return EXIT_NOT_FOUND;
}

static void expect_refusal_record(ctest_t *test, uint32_t count, uint32_t refusal) {
    ev_step_refused refused;
    uint32_t input = exit_find(count, DEMO_TALLY, exit_records[refusal].cause);
    uint32_t origin;
    memcpy(&refused, exit_records[refusal].payload, sizeof refused);
    CHECK_EQ_U64(test, refused.reason, EV_REFUSED_UNDECLARED_EMIT);
    CHECK_EQ_U64(test, refused.origin_system, DEMO_KIOSK + 1u);
    CHECK(test, input != EXIT_NOT_FOUND && exit_records[input].type == RAWFILE_RECEIVED);
    CHECK_EQ_U64(test, exit_records[refusal].seq, exit_records[input].seq + 1u);
    CHECK_EQ_U64(test, refused.origin_seq, exit_records[input].origin.seq);
    origin = exit_find(count, DEMO_KIOSK, refused.origin_seq);
    CHECK(test, origin != EXIT_NOT_FOUND && exit_records[origin].kind == KIOSK_FOREIGN_COUNTS_ADD);
}

static void t_refused_step_is_stored_routed_back_and_replayed(ctest_t *test) {
    demo_load_ask asks[3] = {exit_ask_of(0, 1, 5), exit_ask_of(1, VARIANT_REFUSING_COUNTER, 5), exit_ask_of(2, 2, 5)};
    evreplay_report report;
    uint32_t count;
    uint32_t tally_refusal;
    uint32_t kiosk_refusal;
    exit_reset();
    refold_checks = 0;
    refold_mismatches = 0;
    exit_outlet.inside = compare_with_refold;
    CHECK_EQ_I64(test, exit_open_app(&variant_undeclared_application, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, exit_push_all(asks, 3), 3);
    CHECK_EQ_I64(test, exit_run_idle(NULL), EVHOST_IDLE);
    evhost_close(&exit_host);
    count = exit_walk();
    tally_refusal = refusal_of(count, DEMO_TALLY, RAWFILE_EVENT);
    kiosk_refusal = refusal_of(count, DEMO_KIOSK, RAWFILE_RECEIVED);
    CHECK(test, tally_refusal != EXIT_NOT_FOUND && kiosk_refusal != EXIT_NOT_FOUND);
    expect_refusal_record(test, count, tally_refusal);
    CHECK_EQ_U64(test, exit_records[kiosk_refusal].origin.seq, exit_records[tally_refusal].seq);
    CHECK_EQ_U64(test, exit_deliveries_of(DEMO_TALLY, exit_records[tally_refusal].seq, NULL), 1);
    CHECK_EQ_U64(test, exit_deliveries_of(DEMO_KIOSK, exit_records[kiosk_refusal].seq, NULL), 1);
    CHECK(test, refold_checks >= 4);
    CHECK_EQ_U64(test, refold_mismatches, 0);
    CHECK_EQ_I64(test, exit_replay(&variant_undeclared_application, false, &report), EVREPLAY_SAME);
}

CTEST_SUITE("refused_step", {"refused_step_is_stored_routed_back_and_replayed",
                             t_refused_step_is_stored_routed_back_and_replayed})
