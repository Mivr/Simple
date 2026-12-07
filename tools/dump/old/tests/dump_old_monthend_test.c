#include <string.h>

#include "ctest/ctest.h"
#include "tools/dump/old/tests/dumpfx.h"

enum { IMAGE = 1 << 17 };

static unsigned char g_before[IMAGE];
static unsigned char g_after[IMAGE];

static void monthend_seed(void) {
    fx_monthend_mark(FX_FIRST_MONTH, 9, 1, "sent");
    fx_monthend_close(FX_FIRST_MONTH, 30000, 5000);
    fx_monthend_class("100000001", 3);
    fx_monthend_rejected(FX_FIRST_MONTH);
}

static void t_an_empty_log_dumps_the_monthend_counts_at_zero(ctest_t *test) {
    dump_old_fx_start();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("monthend."), 1);
    CHECK(test, fx_has("monthend.counts months=0 marks=0 classes=0 rejected=0"));
}

static void t_the_monthend_family_is_left_out_unless_asked_for(ctest_t *test) {
    dump_old_fx_start();
    monthend_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_PHASE3), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("monthend."), 0);
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_VENUE | DUMP_OLD_NOTIFY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("monthend."), 0);
}

static void t_a_closed_month_prints_its_figures(ctest_t *test) {
    dump_old_fx_start();
    monthend_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("monthend.month month=20727 state=2 closes=1 reopens=0 closed_by=4 reopened_by=0 closed=1796000900 "
                       "reopened=0 bank_net=30000 cash_net=5000 invoices_euro=0 receipts=35000 fiscal=0 undocumented=0 "
                       "shift_pay=0"));
}

static void t_a_mark_prints_its_key_action_and_note(ctest_t *test) {
    dump_old_fx_start();
    monthend_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("monthend.mark month=20727 item=9 subject=0 report=0 action=1 person=3 decided=1796000000 "
                       "note=\"sent\""));
}

static void t_a_class_prints_by_its_eik(ctest_t *test) {
    dump_old_fx_start();
    monthend_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("monthend.class eik=\"100000001\" class=3 person=3"));
    CHECK(test, fx_has("monthend.counts months=1 marks=1 classes=1 rejected=1"));
}

static void t_the_old_log_is_unchanged_after_a_monthend_dump(ctest_t *test) {
    size_t size;
    dump_old_fx_start();
    monthend_seed();
    CHECK(test, fx_seal());
    size = fx_log_image(g_before, IMAGE);
    CHECK(test, size > 0);
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_report()->torn_bytes, 0);
    CHECK_EQ_U64(test, fx_log_image(g_after, IMAGE), size);
    CHECK(test, memcmp(g_before, g_after, size) == 0);
}

CTEST_SUITE("dump_old_monthend",
            {"an_empty_log_dumps_the_monthend_counts_at_zero", t_an_empty_log_dumps_the_monthend_counts_at_zero},
            {"the_monthend_family_is_left_out_unless_asked_for", t_the_monthend_family_is_left_out_unless_asked_for},
            {"a_closed_month_prints_its_figures", t_a_closed_month_prints_its_figures},
            {"a_mark_prints_its_key_action_and_note", t_a_mark_prints_its_key_action_and_note},
            {"a_class_prints_by_its_eik", t_a_class_prints_by_its_eik},
            {"the_old_log_is_unchanged_after_a_monthend_dump", t_the_old_log_is_unchanged_after_a_monthend_dump})
