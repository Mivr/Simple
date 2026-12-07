#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evplan/tests/box.h"
#include "lib/rt/evplan/tests/expect.h"
#include "lib/rt/evplan/tests/fixtures/fixtures.h"
#include "lib/rt/evplan/tests/kit.h"

typedef struct expect_row {
    uint16_t system;
    uint16_t kind;
    uint16_t flags;
    uint16_t handlers;
    uint16_t folds;
    uint16_t targets;
    evplan_ref first;
} expect_row;

static const uint16_t NONE = EVPLAN_NONE;

static const expect_row DEMO_ROWS[] = {
    {DEMO_KIOSK, EV_KIND_STEP_REFUSED, EVPLAN_OUTLET, 0, 0, 0, {0, 0, 0, 0}},
    {DEMO_KIOSK, EV_KIND_STARTED, EVPLAN_INPUT, 1, 0, 0, {1, 0, NONE, NONE}},
    {DEMO_KIOSK, DESK_ASK, EVPLAN_INPUT, 1, 1, 0, {0, 0, NONE, NONE}},
    {DEMO_KIOSK, DESK_WAITING, EVPLAN_EMITTED, 0, 1, 0, {0, 1, 0, NONE}},
    {DEMO_KIOSK, DESK_ANSWER, EVPLAN_OUTLET | EVPLAN_EMITTED, 0, 1, 0, {0, 2, 0, NONE}},
    {DEMO_KIOSK, DESK_ROLL_PRESENT, EVPLAN_ROUTED_IN | EVPLAN_EMITTED, 0, 1, 0, {0, 0, 1, NONE}},
    {DEMO_KIOSK, FOREIGN_COUNTS_ADD, EVPLAN_EMITTED, 0, 0, 1, {NONE, NONE, NONE, 0}},
    {DEMO_KIOSK, FOREIGN_COUNTS_ADDED, EVPLAN_ROUTED_IN, 1, 0, 0, {0, 1, NONE, NONE}},
    {DEMO_KIOSK, FOREIGN_COUNTS_REFUSED, EVPLAN_ROUTED_IN, 1, 0, 0, {0, 2, NONE, NONE}},
    {DEMO_TALLY, EV_KIND_STEP_REFUSED, EVPLAN_OUTLET, 0, 0, 0, {0, 0, 0, 0}},
    {DEMO_TALLY, EV_KIND_STARTED, EVPLAN_INPUT, 1, 0, 0, {1, 0, NONE, NONE}},
    {DEMO_TALLY, COUNTS_ADD, EVPLAN_ROUTED_IN, 1, 0, 0, {0, 0, NONE, NONE}},
    {DEMO_TALLY, COUNTS_ADDED, EVPLAN_EMITTED, 0, 1, 1, {0, 0, 0, NONE}},
    {DEMO_TALLY, COUNTS_REFUSED, EVPLAN_EMITTED, 0, 0, 1, {NONE, NONE, NONE, 2}},
    {DEMO_TALLY, COUNTS_ROLL_PRESENT, EVPLAN_EMITTED, 0, 0, 1, {NONE, NONE, NONE, 3}},
};

static void check_ref(ctest_t *test, const evplan_ref *ref, const evplan_ref *expected) {
    CHECK(test, ref != NULL);
    if (ref == NULL) return;
    CHECK_EQ_U64(test, ref->instance, expected->instance);
    CHECK_EQ_U64(test, ref->row, expected->row);
    CHECK_EQ_U64(test, ref->selector, expected->selector);
    CHECK_EQ_U64(test, ref->route, expected->route);
}

static uint32_t check_row(ctest_t *test, const expect_row *expect, uint32_t next) {
    const evplan_kind *row = evplan_kind_of(box_plan(), expect->system, expect->kind);
    CHECK(test, row != NULL);
    if (row == NULL) return next;
    CHECK_EQ_U64(test, row->flags, expect->flags);
    CHECK_EQ_U64(test, row->handler_count, expect->handlers);
    CHECK_EQ_U64(test, row->fold_count, expect->folds);
    CHECK_EQ_U64(test, row->target_count, expect->targets);
    CHECK_EQ_U64(test, row->handlers, next);
    CHECK_EQ_U64(test, row->folds, row->handlers + row->handler_count);
    CHECK_EQ_U64(test, row->targets, row->folds + row->fold_count);
    CHECK(test, row->entry == evwire_kind_entry(&evplan_demo_application, expect->system, expect->kind));
    if (expect->handlers > 0) check_ref(test, evplan_ref_at(box_plan(), row->handlers), &expect->first);
    else if (expect->folds > 0) check_ref(test, evplan_ref_at(box_plan(), row->folds), &expect->first);
    else if (expect->targets > 0) check_ref(test, evplan_ref_at(box_plan(), row->targets), &expect->first);
    return row->targets + row->target_count;
}

static void t_kind_rows_hold_order_flags_and_references(ctest_t *test) {
    uint32_t next = 0;
    const evplan_kind *first;
    CHECK_EQ_I64(test, box_build(&evplan_demo_application, EVWIRE_STRICT), EVPLAN_OK);
    first = evplan_kind_of(box_plan(), DEMO_KIOSK, EV_KIND_STEP_REFUSED);
    for (size_t index = 0; index < sizeof DEMO_ROWS / sizeof DEMO_ROWS[0]; index++) {
        next = check_row(test, &DEMO_ROWS[index], next);
        CHECK(test, evplan_kind_of(box_plan(), DEMO_ROWS[index].system, DEMO_ROWS[index].kind) == first + index);
    }
    CHECK_EQ_U64(test, next, 15);
    CHECK(test, evplan_ref_at(box_plan(), 15) == NULL);
}

static void t_kind_of_refuses_kinds_without_an_entry(ctest_t *test) {
    CHECK_EQ_I64(test, box_build(&evplan_demo_application, EVWIRE_STRICT), EVPLAN_OK);
    CHECK(test, evplan_kind_of(box_plan(), DEMO_KIOSK, DESK_ROLL_PRESENT + 1) == NULL);
    CHECK(test, evplan_kind_of(box_plan(), DEMO_KIOSK, FIX_SECOND) == NULL);
    CHECK(test, evplan_kind_of(box_plan(), DEMO_TALLY, FOREIGN_COUNTS_ADD) == NULL);
    CHECK(test, evplan_kind_of(box_plan(), DEMO_KIOSK, EV_NO_KIND) == NULL);
    CHECK(test, evplan_kind_of(box_plan(), DEMO_KIOSK, SLOT_FIRST) == NULL);
    CHECK(test, evplan_kind_of(box_plan(), 2, EV_KIND_STARTED) == NULL);
}

static void t_emitted_marks_primary_kinds_after_relocation(ctest_t *test) {
    CHECK_EQ_I64(test, box_build(&evplan_wide_application, EVWIRE_STRICT), EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_kind_of(box_plan(), LEDGER_MONEY, BANK_STUB)->flags, EVPLAN_EMITTED);
    CHECK_EQ_U64(test, evplan_kind_of(box_plan(), LEDGER_MONEY, BANK_SLIP)->flags, 0);
    CHECK_EQ_U64(test, evplan_kind_of(box_plan(), LEDGER_MONEY, MONEY_NOTE)->flags, EVPLAN_EMITTED);
    CHECK_EQ_U64(test, evplan_kind_of(box_plan(), LEDGER_MONEY, BANK_PAID)->flags, EVPLAN_INPUT);
}

static void t_slots_relocate_per_instance(ctest_t *test) {
    const evplan *plan;
    CHECK_EQ_I64(test, box_build(&evplan_demo_application, EVWIRE_STRICT), EVPLAN_OK);
    plan = box_plan();
    CHECK_EQ_U64(test, evplan_instance_at(plan, DEMO_KIOSK, 0)->slots[0], FOREIGN_COUNTS_ADD);
    CHECK_EQ_U64(test, evplan_instance_at(plan, DEMO_KIOSK, 0)->slots[1], FOREIGN_COUNTS_ADDED);
    CHECK_EQ_U64(test, evplan_instance_at(plan, DEMO_KIOSK, 0)->slots[2], FOREIGN_COUNTS_REFUSED);
    CHECK_EQ_U64(test, evplan_instance_at(plan, DEMO_KIOSK, 0)->slots[3], EV_NO_KIND);
    CHECK_EQ_U64(test, evplan_instance_at(plan, DEMO_KIOSK, 1)->slots[0], DESK_ROLL_PRESENT);
    CHECK_EQ_U64(test, evplan_instance_at(plan, DEMO_TALLY, 1)->slots[0], COUNTS_ROLL_PRESENT);
    CHECK_EQ_U64(test, evplan_instance_at(plan, DEMO_TALLY, 0)->slots[0], EV_NO_KIND);
    CHECK_EQ_U64(test, evplan_instance_at(plan, DEMO_TALLY, 1)->slots[EV_MAX_SLOTS - 1], EV_NO_KIND);
}

static void t_bound_slot_gives_a_reference_per_kind(ctest_t *test) {
    const evplan *plan;
    const evplan_ref expected = {2, 0, 2, NONE};
    const evplan_kind *own;
    const evplan_kind *other;
    CHECK_EQ_I64(test, box_build(&evplan_wide_application, EVWIRE_STRICT), EVPLAN_OK);
    plan = box_plan();
    own = evplan_kind_of(plan, LEDGER_MONEY, MONEY_ROLL_PRESENT);
    other = evplan_kind_of(plan, LEDGER_MONEY, BANK_ROLL_PRESENT);
    CHECK_EQ_U64(test, own->fold_count, 1);
    CHECK_EQ_U64(test, other->fold_count, 1);
    check_ref(test, evplan_ref_at(plan, own->folds), &expected);
    check_ref(test, evplan_ref_at(plan, other->folds), &expected);
    CHECK_EQ_U64(test, evplan_instance_at(plan, LEDGER_MONEY, 2)->slots[0], MONEY_ROLL_PRESENT);
    CHECK_EQ_U64(test, evplan_instance_at(plan, LEDGER_MONEY, 5)->slots[0], BANK_STUB);
}

static const void *state_of(const ev_application *application, uint16_t system, uint16_t subsystem, uint16_t index) {
    evwire_place place = {system, subsystem, index};
    return evwire_instance(application, &place)->state;
}

static void check_read(ctest_t *test, const ev_view *view, uint32_t index, const ev_view_read *expected) {
    CHECK(test, ev_view_state(view, index, expected->bytes) == expected->state);
    CHECK_EQ_U64(test, view->reads[index].bytes, expected->bytes);
}

static void t_views_point_at_reads_slots_system_and_base(ctest_t *test) {
    const evplan_instance *desk;
    const unsigned char *desk_state = state_of(&evplan_demo_application, DEMO_KIOSK, 0, 0);
    CHECK_EQ_I64(test, box_build(&evplan_demo_application, EVWIRE_STRICT), EVPLAN_OK);
    desk = evplan_instance_at(box_plan(), DEMO_KIOSK, 0);
    CHECK(test, desk->module == &evplan_desk_module && desk->state == desk_state && desk->number == 0);
    CHECK_EQ_U64(test, desk->view.read_count, 2);
    check_read(test, &desk->view, 0, &(ev_view_read){desk_state, DESK_BOOK_BYTES, 0});
    check_read(test, &desk->view, 1, &(ev_view_read){desk_state + DESK_BOOK_BYTES, DESK_ROSTER_BYTES, 0});
    CHECK_EQ_U64(test, ev_view_system(&desk->view), 1);
    CHECK_EQ_U64(test, ev_view_base(&desk->view), FIX_FIRST);
    CHECK_EQ_U64(test, ev_view_kind(&desk->view, 1), FOREIGN_COUNTS_ADDED);
    CHECK_EQ_U64(test, ev_view_kind(&desk->view, 3), EV_NO_KIND);
    CHECK(test, desk->view.tail == NULL && desk->view.blob == NULL && desk->view.host == NULL);
    CHECK_EQ_U64(test, ev_view_system(&evplan_instance_at(box_plan(), DEMO_TALLY, 1)->view), 2);
    CHECK_EQ_U64(test, evplan_instance_at(box_plan(), DEMO_TALLY, 1)->first_selector, 1);
    CHECK_EQ_U64(test, evplan_instance_count(box_plan(), DEMO_TALLY), 2);
    CHECK(test, evplan_instance_at(box_plan(), DEMO_TALLY, 2) == NULL);
}

static void t_views_read_system_scope_selectors(ctest_t *test) {
    const evplan *plan;
    const evplan_instance *teller;
    const evplan_instance *totals;
    CHECK_EQ_I64(test, box_build(&evplan_ledger_application, EVWIRE_STRICT), EVPLAN_OK);
    plan = box_plan();
    teller = evplan_instance_at(plan, LEDGER_MONEY, 2);
    totals = evplan_instance_at(plan, LEDGER_MONEY, 4);
    CHECK_EQ_U64(test, teller->subsystem, LEDGER_BANK_SUBSYSTEM);
    CHECK_EQ_U64(test, ev_view_base(&teller->view), FIX_SECOND);
    check_read(test, &teller->view, 0, &(ev_view_read){teller->state, SMALL_STATE_BYTES, 0});
    check_read(test, &teller->view, 1, &(ev_view_read){totals->state, SMALL_STATE_BYTES, 0});
    CHECK_EQ_U64(test, totals->subsystem, EVPLAN_NONE);
    CHECK_EQ_U64(test, totals->scope, 0);
    CHECK_EQ_U64(test, ev_view_base(&totals->view), 0);
    CHECK_EQ_U64(test, totals->first_selector, 4);
}

CTEST_SUITE("evplan_tables",
            {"kind_rows_hold_order_flags_and_references", t_kind_rows_hold_order_flags_and_references},
            {"kind_of_refuses_kinds_without_an_entry", t_kind_of_refuses_kinds_without_an_entry},
            {"emitted_marks_primary_kinds_after_relocation", t_emitted_marks_primary_kinds_after_relocation},
            {"slots_relocate_per_instance", t_slots_relocate_per_instance},
            {"bound_slot_gives_a_reference_per_kind", t_bound_slot_gives_a_reference_per_kind},
            {"views_point_at_reads_slots_system_and_base", t_views_point_at_reads_slots_system_and_base},
            {"views_read_system_scope_selectors", t_views_read_system_scope_selectors})
