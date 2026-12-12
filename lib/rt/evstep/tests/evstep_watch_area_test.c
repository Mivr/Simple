#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/expect.h"
#include "lib/rt/evstep/tests/kit.h"

enum { DIRT = 0x5A };

static lab_kit *watching_open(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&evstep_wide_application, EVWIRE_STRICT);
    CHECK_EQ_I64(test, kit->built, EVPLAN_OK);
    kit->watch = true;
    kit->engine.watching = &kit->watching;
    return kit;
}

static evstep_rc step(lab_kit *kit, uint16_t stray, uint64_t seq) {
    probe_go order = expect_order(GO_STRAY, stray);
    kit_go(kit, &order, NULL);
    kit->input.head.seq = seq;
    return kit_run(kit);
}

static lab_kit *after_clean_step(ctest_t *test) {
    lab_kit *kit = watching_open(test);
    CHECK_EQ_I64(test, step(kit, STRAY_NONE, KIT_SEQ), EVSTEP_DONE);
    return kit;
}

static bool marked(const lab_kit *kit) {
    const evstep_watching *watching = &kit->watching;
    if (watching->zero_bytes != kit->area.bytes || watching->zero_cap != kit->area.cap) return false;
    return watching->zero_from == kit->area.used;
}

static bool refused_at_step(const lab_kit *kit, evstep_rc ran, uint64_t seq) {
    const evstep_result *result = &kit->result;
    if (ran != EVSTEP_REFUSED || result->reason != EV_REFUSED_INVALID_EMIT) return false;
    return result->instance == EV_NO_INSTANCE && result->at_seq == seq && kit->watching.zero_bytes == NULL;
}

static void t_a_clean_step_marks_its_free_area_zero(ctest_t *test) {
    lab_kit *kit = after_clean_step(test);
    CHECK(test, marked(kit));
    CHECK(test, kit_zero_from(kit, kit->area.used));
}

static void stray_with_the_mark(ctest_t *test, uint16_t stray) {
    lab_kit *kit = after_clean_step(test);
    uint64_t seq = kit->result.next_seq;
    CHECK(test, marked(kit));
    CHECK(test, refused_at_step(kit, step(kit, stray, seq), seq));
}

static void t_a_far_stray_with_the_mark_carried_is_refused_at_that_step(ctest_t *test) {
    stray_with_the_mark(test, STRAY_FAR_IN_BUDGET);
}

static void t_a_stray_past_the_budget_with_the_mark_carried_is_refused_at_that_step(ctest_t *test) {
    stray_with_the_mark(test, STRAY_PAST_BUDGET);
}

static void t_a_dirty_byte_below_the_mark_is_refused_on_entry(ctest_t *test) {
    lab_kit *kit = after_clean_step(test);
    uint32_t mark = kit->area.used;
    memset(kit->area.bytes, 0, mark);
    kit->area.bytes[mark - 1u] = DIRT;
    kit->area.used = 0;
    CHECK_EQ_I64(test, step(kit, STRAY_NONE, kit->result.next_seq), EVSTEP_ARG);
    kit->area.bytes[mark - 1u] = 0;
    CHECK_EQ_I64(test, step(kit, STRAY_NONE, kit->result.next_seq), EVSTEP_DONE);
}

static void t_a_dirty_byte_past_a_moved_used_is_refused_on_entry(ctest_t *test) {
    lab_kit *kit = after_clean_step(test);
    kit->area.used += EV_RECORD_EVENT_OVERHEAD;
    kit->area.bytes[kit->area.cap - 1u] = DIRT;
    CHECK_EQ_I64(test, step(kit, STRAY_NONE, kit->result.next_seq), EVSTEP_ARG);
}

static void t_a_stray_between_steps_past_the_mark_is_refused_at_the_next_step(ctest_t *test) {
    lab_kit *kit = after_clean_step(test);
    uint64_t seq = kit->result.next_seq;
    kit->area.bytes[kit->area.cap - 1u] = DIRT;
    CHECK(test, refused_at_step(kit, step(kit, STRAY_NONE, seq), seq));
}

static void t_without_watching_a_dirty_free_area_is_refused_on_entry(ctest_t *test) {
    lab_kit *kit = evstep_kit_open(&evstep_wide_application, EVWIRE_STRICT);
    CHECK_EQ_I64(test, step(kit, STRAY_NONE, KIT_SEQ), EVSTEP_DONE);
    kit->area.bytes[kit->area.cap - 1u] = DIRT;
    CHECK_EQ_I64(test, step(kit, STRAY_NONE, kit->result.next_seq), EVSTEP_ARG);
}

CTEST_SUITE("evstep_watch_area", {"a_clean_step_marks_its_free_area_zero", t_a_clean_step_marks_its_free_area_zero},
            {"a_far_stray_with_the_mark_carried_is_refused_at_that_step",
             t_a_far_stray_with_the_mark_carried_is_refused_at_that_step},
            {"a_stray_past_budget_with_the_mark_is_refused_at_that_step",
             t_a_stray_past_the_budget_with_the_mark_carried_is_refused_at_that_step},
            {"a_dirty_byte_below_the_mark_is_refused_on_entry", t_a_dirty_byte_below_the_mark_is_refused_on_entry},
            {"a_dirty_byte_past_a_moved_used_is_refused_on_entry",
             t_a_dirty_byte_past_a_moved_used_is_refused_on_entry},
            {"a_stray_between_steps_past_the_mark_is_refused_at_next_step",
             t_a_stray_between_steps_past_the_mark_is_refused_at_the_next_step},
            {"without_watching_a_dirty_free_area_is_refused_on_entry",
             t_without_watching_a_dirty_free_area_is_refused_on_entry})
