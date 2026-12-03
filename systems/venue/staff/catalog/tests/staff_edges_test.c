#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/catalog/tests/staff_kit.h"

static void t_shifts_put_position_edges(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_edges(&staff_shifts_put_position_entry), 0);
}

static void t_shifts_put_defaults_edges(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_edges(&staff_shifts_put_defaults_entry), 0);
}

static void t_shifts_assign_edges(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_edges(&staff_shifts_assign_entry), 0);
}

static void t_shifts_unassign_edges(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_edges(&staff_shifts_unassign_entry), 0);
}

static void t_shifts_add_edges(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_edges(&staff_shifts_add_entry), 0);
}

static void t_shifts_remove_edges(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_edges(&staff_shifts_remove_entry), 0);
}

static void t_contracts_put_edges(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_edges(&staff_contracts_put_entry), 0);
}

static void t_contracts_put_role_edges(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_edges(&staff_contracts_put_role_entry), 0);
}

static void t_contracts_approve_edges(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_edges(&staff_contracts_approve_entry), 0);
}

static void t_shifts_position_set_edges(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_edges(&staff_shifts_position_set_entry), 0);
}

static void t_shifts_defaults_set_edges(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_edges(&staff_shifts_defaults_set_entry), 0);
    CHECK_EQ_I64(test, staff_kit_record_edges(&staff_shifts_defaults_set_entry), 0);
}

static void t_shifts_row_set_edges(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_edges(&staff_shifts_row_set_entry), 0);
}

static void t_shifts_row_dropped_edges(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_edges(&staff_shifts_row_dropped_entry), 0);
}

static void t_shifts_note_set_edges(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_edges(&staff_shifts_note_set_entry), 0);
}

static void t_shifts_event_frozen_edges(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_edges(&staff_shifts_event_frozen_entry), 0);
}

static void t_shifts_rejected_edges(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_edges(&staff_shifts_rejected_entry), 0);
}

static void t_contracts_contract_set_edges(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_edges(&staff_contracts_contract_set_entry), 0);
}

static void t_contracts_role_set_edges(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_edges(&staff_contracts_role_set_entry), 0);
}

static void t_contracts_approved_edges(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_edges(&staff_contracts_approved_entry), 0);
}

static void t_contracts_planned_set_edges(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_edges(&staff_contracts_planned_set_entry), 0);
    CHECK_EQ_I64(test, staff_kit_record_edges(&staff_contracts_planned_set_entry), 0);
}

static void t_contracts_rejected_edges(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_edges(&staff_contracts_rejected_entry), 0);
}

static void t_raise_refused_edges(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_edges(&staff_raise_refused_entry), 0);
}

static void t_answered_shifts_edges(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_edges(&staff_answered_shifts_entry), 0);
}

static void t_answered_report_edges(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_edges(&staff_answered_report_entry), 0);
}

static void t_answered_records_edges(ctest_t *test) {
    CHECK_EQ_I64(test, staff_kit_edges(&staff_answered_records_entry), 0);
}

CTEST_SUITE("staff_edges",
            {"shifts_put_position_edges", t_shifts_put_position_edges},
            {"shifts_put_defaults_edges", t_shifts_put_defaults_edges},
            {"shifts_assign_edges", t_shifts_assign_edges},
            {"shifts_unassign_edges", t_shifts_unassign_edges},
            {"shifts_add_edges", t_shifts_add_edges},
            {"shifts_remove_edges", t_shifts_remove_edges},
            {"contracts_put_edges", t_contracts_put_edges},
            {"contracts_put_role_edges", t_contracts_put_role_edges},
            {"contracts_approve_edges", t_contracts_approve_edges},
            {"shifts_position_set_edges", t_shifts_position_set_edges},
            {"shifts_defaults_set_edges", t_shifts_defaults_set_edges},
            {"shifts_row_set_edges", t_shifts_row_set_edges},
            {"shifts_row_dropped_edges", t_shifts_row_dropped_edges},
            {"shifts_note_set_edges", t_shifts_note_set_edges},
            {"shifts_event_frozen_edges", t_shifts_event_frozen_edges},
            {"shifts_rejected_edges", t_shifts_rejected_edges},
            {"contracts_contract_set_edges", t_contracts_contract_set_edges},
            {"contracts_role_set_edges", t_contracts_role_set_edges},
            {"contracts_approved_edges", t_contracts_approved_edges},
            {"contracts_planned_set_edges", t_contracts_planned_set_edges},
            {"contracts_rejected_edges", t_contracts_rejected_edges},
            {"raise_refused_edges", t_raise_refused_edges},
            {"answered_shifts_edges", t_answered_shifts_edges},
            {"answered_report_edges", t_answered_report_edges},
            {"answered_records_edges", t_answered_records_edges})
