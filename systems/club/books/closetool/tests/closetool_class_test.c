#include "ctest/ctest.h"
#include "systems/club/books/closetool/tests/ctfx.h"

static const char security[] = "{\"eik\":\"204000010\",\"class\":\"security\"}";
static const char none[] = "{\"eik\":\"204000010\",\"class\":\"none\"}";

static const char *const issued[] = {"2026-11-20", "2026-09-03", "2026-09-10", "2026-09-17", "2026-09-24",
                                     "2026-10-01", "2026-10-08", "2026-10-15", "2026-10-22", "2026-10-29",
                                     "2026-11-05", "2026-11-12", "2026-11-13", "2026-09-30"};

static void same(ctest_t *test, const char *got, const char *want) {
    CHECK_EQ_STR(test, ctfx_tail(got, want), ctfx_tail(want, got));
}

static bool guard_world(void) {
    size_t position;
    if (!ctfx_open(ctfx_local("2026-12-06", 10, 0))) return false;
    for (position = 0; position < sizeof issued / sizeof issued[0]; position++) {
        ctfx_invoice_t spec = {36000, 30000, CTFX_EUR, INVOICES_KIND_INVOICE,
                               position == 0 ? "Example Guard Ltd" : "Example Guard", "G-7", "204000010",
                               issued[position], NULL};
        if (ctfx_invoice(&spec) != position + 1u) return false;
    }
    return ctfx_close_month("2026-09-01", ctfx_local("2026-10-09", 12, 0)) &&
           ctfx_close_month("2026-10-01", ctfx_local("2026-11-09", 12, 0));
}

static void t_the_class_example_is_exact(ctest_t *test) {
    CHECK(test, guard_world());
    CHECK_EQ_STR(test, ctfx_ok("set_supplier_class", security),
                 "Set 204000010 (Example Guard Ltd) to security.\n"
                 "Invoices of this supplier: 14; closed months affected: 2026-09, 2026-10.\n");
    CHECK_EQ_STR(test, ctfx_ok("set_supplier_class", security),
                 "Unchanged: 204000010 (Example Guard Ltd) is already security.\n");
    CHECK_EQ_STR(test, ctfx_ok("set_supplier_class", none),
                 "Removed the class of 204000010 (Example Guard Ltd).\n"
                 "Invoices of this supplier: 14; closed months affected: 2026-09, 2026-10.\n");
    CHECK_EQ_STR(test, ctfx_ok("set_supplier_class", none),
                 "Unchanged: 204000010 (Example Guard Ltd) is already without a class.\n");
}

static void t_a_supplier_without_invoices_is_named_so(ctest_t *test) {
    CHECK(test, guard_world());
    CHECK_EQ_STR(test, ctfx_ok("set_supplier_class", "{\"eik\":\"204000035\",\"class\":\"rent\"}"),
                 "Set 204000035 (no invoice yet) to rent.\n"
                 "Invoices of this supplier: 0; closed months affected: none.\n");
}

static void t_refusals_and_lost_submits(ctest_t *test) {
    CHECK(test, guard_world());
    ctfx_forge_rejection(MONTHEND_PUT_CLASS, MONTHEND_REJECT_FULL);
    CHECK_EQ_STR(test, ctfx_error("set_supplier_class", security),
                 "Refused: the month-end store is full (240 months, 2048 marks or 512 classes); nothing changed.\n");
    ctfx_forge_rejection(MONTHEND_PUT_CLASS, MONTHEND_REJECT_BAD_FIELD);
    CHECK_EQ_STR(test, ctfx_error("set_supplier_class", security),
                 "Refused: the class is not valid (a field outside its limits); nothing changed.\n");
    ctfx_forge_rejection(0, 0);
    ctfx_fail_submit(1);
    CHECK_EQ_STR(test, ctfx_error("set_supplier_class", security), "Not changed: the change could not be recorded.\n");
    ctfx_forge_silence(MONTHEND_PUT_CLASS);
    same(test, ctfx_ok("set_supplier_class", security), "Unchanged: 204000010 (Example Guard Ltd) is already security.\n");
}

CTEST_SUITE("closetool_class", {"the_class_example_is_exact", t_the_class_example_is_exact},
            {"a_supplier_without_invoices_is_named_so", t_a_supplier_without_invoices_is_named_so},
            {"refusals_and_lost_submits", t_refusals_and_lost_submits})
