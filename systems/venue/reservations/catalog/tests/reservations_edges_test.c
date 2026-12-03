#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/reservations/catalog/tests/reservations_kit.h"

static void t_put_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_put_entry), 0);
}

static void t_put_cancelled_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_put_cancelled_entry), 0);
}

static void t_drop_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_drop_entry), 0);
}

static void t_apply_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_apply_entry), 0);
}

static void t_fail_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_fail_entry), 0);
}

static void t_set_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_set_entry), 0);
}

static void t_cancelled_at_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_cancelled_at_entry), 0);
}

static void t_text_set_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_text_set_entry), 0);
}

static void t_removed_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_removed_entry), 0);
}

static void t_changed_outside_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_changed_outside_entry), 0);
}

static void t_requested_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_requested_entry), 0);
}

static void t_applied_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_applied_entry), 0);
}

static void t_failed_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_failed_entry), 0);
}

static void t_change_forgotten_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_change_forgotten_entry), 0);
}

static void t_rejected_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_rejected_entry), 0);
}

static void t_book_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_book_entry), 0);
}

static void t_update_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_update_entry), 0);
}

static void t_cancel_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_cancel_entry), 0);
}

static void t_reinstate_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_reinstate_entry), 0);
}

static void t_answered_edges(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_kit_edges(&reservations_answered_entry), 0);
}

CTEST_SUITE("reservations_edges",
            {"put_edges", t_put_edges},
            {"put_cancelled_edges", t_put_cancelled_edges},
            {"drop_edges", t_drop_edges},
            {"apply_edges", t_apply_edges},
            {"fail_edges", t_fail_edges},
            {"set_edges", t_set_edges},
            {"cancelled_at_edges", t_cancelled_at_edges},
            {"text_set_edges", t_text_set_edges},
            {"removed_edges", t_removed_edges},
            {"changed_outside_edges", t_changed_outside_edges},
            {"requested_edges", t_requested_edges},
            {"applied_edges", t_applied_edges},
            {"failed_edges", t_failed_edges},
            {"change_forgotten_edges", t_change_forgotten_edges},
            {"rejected_edges", t_rejected_edges},
            {"book_edges", t_book_edges},
            {"update_edges", t_update_edges},
            {"cancel_edges", t_cancel_edges},
            {"reinstate_edges", t_reinstate_edges},
            {"answered_edges", t_answered_edges})
