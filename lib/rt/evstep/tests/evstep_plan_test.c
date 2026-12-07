#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/src/evstep_internal.h"
#include "lib/rt/evstep/tests/flip.h"

enum { MOVED_TAIL_BYTES = 0x51, MOVED_SLOT_COUNT = 3 };

static evstep_work plan_work;
static const unsigned char moved_tail[4] = {7, 1, 8, 2};

static uint64_t reference_table(uint64_t digest, const void *table, uint64_t bytes) {
    if (bytes == 0) return evstep_word_chain(digest, 0);
    return evstep_word_chain(digest, evstep_word_digest(table, (uint32_t)bytes));
}

static uint64_t reference_digest(const evstep_work *work) {
    const evplan *plan = work->plan;
    const evplan_counts *used = &work->guard.used;
    uint64_t digest = reference_table(0, plan, sizeof *plan);
    digest = reference_table(digest, plan->tables.kinds, (uint64_t)used->kinds * sizeof(evplan_kind));
    digest = reference_table(digest, plan->tables.refs, (uint64_t)used->refs * sizeof(evplan_ref));
    return reference_table(digest, plan->tables.instances, (uint64_t)used->instances * sizeof(evplan_instance));
}

static lab_kit *open_plan(void) {
    lab_kit *kit = flip_open();
    evstep_begin(&plan_work, &kit->engine, &kit->area, 0);
    evstep_guard_open(&plan_work, 0, NULL, 0);
    return kit;
}

static void turn_on(evstep_work *work, uint16_t number) {
    work->turn.instance = evplan_instance_at(work->plan, work->system, number);
    work->turn.number = number;
}

static bool view_moves_whole(evstep_work *work, uint16_t number) {
    ev_view *view;
    uint64_t before;
    turn_on(work, number);
    view = &work->turn.instance->view;
    (void)evstep_plan_digest(work);
    before = evstep_view_terms(work);
    view->tail = moved_tail;
    view->tail_bytes = MOVED_TAIL_BYTES + number;
    view->slot_count = MOVED_SLOT_COUNT;
    evstep_view_moved(work, before);
    return work->guard.plan_sums && evstep_plan_now(work) == reference_digest(work);
}

static void t_a_plan_digest_chains_its_four_table_digests(ctest_t *test) {
    (void)open_plan();
    CHECK_EQ_U64(test, evstep_plan_digest(&plan_work), reference_digest(&plan_work));
    CHECK(test, plan_work.guard.plan_sums);
    CHECK_EQ_U64(test, evstep_plan_now(&plan_work), reference_digest(&plan_work));
}

static void t_a_view_the_engine_moves_keeps_the_plan_digest_whole(ctest_t *test) {
    uint16_t count;
    (void)open_plan();
    count = evplan_instance_count(plan_work.plan, plan_work.system);
    CHECK(test, count >= 2);
    for (uint16_t number = 0; number < count; number++) CHECK(test, view_moves_whole(&plan_work, number));
}

static void t_a_write_beside_the_view_needs_the_full_digest(ctest_t *test) {
    evplan_instance *instance;
    uint64_t kept;
    (void)open_plan();
    kept = evstep_plan_digest(&plan_work);
    instance = evplan_instance_at(plan_work.plan, plan_work.system, FLIP_NEAR_INSTANCE);
    instance->reserved ^= 0x40u;
    CHECK_EQ_U64(test, evstep_plan_now(&plan_work), kept);
    CHECK(test, evstep_plan_digest(&plan_work) != kept);
    CHECK_EQ_U64(test, evstep_plan_digest(&plan_work), reference_digest(&plan_work));
}

static void t_without_instances_the_plan_digest_chains_a_zero(ctest_t *test) {
    (void)open_plan();
    plan_work.guard.used.instances = 0;
    CHECK_EQ_U64(test, evstep_plan_digest(&plan_work), reference_digest(&plan_work));
    CHECK(test, !plan_work.guard.plan_sums);
    CHECK_EQ_U64(test, evstep_plan_now(&plan_work), reference_digest(&plan_work));
}

CTEST_SUITE("evstep_plan",
            {"a_plan_digest_chains_its_four_table_digests", t_a_plan_digest_chains_its_four_table_digests},
            {"a_view_the_engine_moves_keeps_the_plan_digest_whole",
             t_a_view_the_engine_moves_keeps_the_plan_digest_whole},
            {"a_write_beside_the_view_needs_the_full_digest", t_a_write_beside_the_view_needs_the_full_digest},
            {"without_instances_the_plan_digest_chains_a_zero", t_without_instances_the_plan_digest_chains_a_zero})
