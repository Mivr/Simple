#include <string.h>

#include "ctest/ctest.h"
#include "tools/dump/old/tests/dumpfx.h"

enum { IMAGE = 1 << 17 };

static unsigned char g_before[IMAGE];
static unsigned char g_after[IMAGE];

static void money_seed(void) {
    fx_receipt(1, 1, 5000, 3000);
    fx_receipt(2, 2, 700, 0);
    fx_open_receipt(3, 2);
    fx_night_totals(FX_FIRST_DAY + 1, 4000, 2000);
    fx_taken_up_to(FX_FIRST_NIGHT + 100000);
    fx_sales_rejected(9, FX_FIRST_DAY);
    fx_forecast(FX_FIRST_DAY + 2, 1000, 3000, 5000);
}

static void t_an_empty_log_dumps_the_money_counts_at_zero(ctest_t *test) {
    dump_old_fx_start();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("money."), 2);
    CHECK(test, fx_has("money.sales_counts nights=0 kept=0 taken_up_to=0 frozen_up_to=0 rejected=0"));
    CHECK(test, fx_has("money.forecast_counts nights=0 rejected=0"));
}

static void t_the_money_family_is_left_out_unless_asked_for(ctest_t *test) {
    dump_old_fx_start();
    money_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_PHASE3), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("money."), 0);
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_VENUE | DUMP_OLD_NOTIFY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("money."), 0);
}

static void t_a_night_of_receipts_dumps_its_sums_in_the_old_hub(ctest_t *test) {
    dump_old_fx_start();
    money_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_report()->events, fx_facts());
    CHECK(test, fx_has("money.sales_night night=20787 source=1 totals_dropped=0 receipts=2 refunds=0 voided=0 open=1 refused=1 "
                       "bar=700 door=7700 other_register=0 cash=5700 card=3000 other_payment=0 tip=300 open_cents=0"));
}

static void t_a_night_of_totals_dumps_the_bar_and_door_totals(ctest_t *test) {
    dump_old_fx_start();
    money_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("money.sales_night night=20788 source=2 totals_dropped=0 receipts=0 refunds=0 voided=0 open=0 refused=0 "
                       "bar=4000 door=2000 other_register=0 cash=0 card=0 other_payment=0 tip=0 open_cents=0"));
    CHECK(test, fx_ordered("money.sales_night night=20787", "money.sales_night night=20788"));
}

static void t_splits_and_hours_print_only_the_cells_in_use(ctest_t *test) {
    dump_old_fx_start();
    money_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("money.sales_split "), 2);
    CHECK_EQ_U64(test, fx_count("money.sales_hour "), 2);
    CHECK(test, fx_has("money.sales_split night=20787 register=0 part=0 cash=5000 card=3000 other=0 tip=300 refund=0"));
    CHECK(test, fx_has("money.sales_hour night=20787 register=1 hour=2 receipts=1 cents=700"));
}

static void t_receipts_print_by_number_with_their_stored_fields(ctest_t *test) {
    dump_old_fx_start();
    money_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("money.sales_receipt "), 3);
    CHECK(test, fx_has("money.sales_receipt receipt=1 night=20787 complete=1796040001 cash=5000 card=3000 other=0 tip=300 "
                       "register=1 status=2 kind=1"));
    CHECK(test, fx_has("money.sales_receipt receipt=3 night=20787 complete=0 cash=0 card=0 other=0 tip=0 register=2 status=1 kind=1"));
    CHECK(test, fx_ordered("money.sales_receipt receipt=1 ", "money.sales_receipt receipt=3 "));
}

static void t_the_sales_counts_hold_the_marks_and_rejections(ctest_t *test) {
    dump_old_fx_start();
    money_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("money.sales_counts nights=2 kept=3 taken_up_to=1796100000 frozen_up_to=0 rejected=1"));
}

static void t_a_forecast_night_prints_its_stored_figures(ctest_t *test) {
    dump_old_fx_start();
    money_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("money.forecast night=20789 has=3 source=2 made=1796000000 low=1000 expected=3000 high=5000 bar=0 door=0"));
    CHECK(test, fx_has("money.forecast_counts nights=1 rejected=0"));
}

static void t_the_old_log_is_unchanged_after_a_money_dump(ctest_t *test) {
    size_t size;
    dump_old_fx_start();
    money_seed();
    CHECK(test, fx_seal());
    size = fx_log_image(g_before, IMAGE);
    CHECK(test, size > 0);
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_report()->torn_bytes, 0);
    CHECK_EQ_U64(test, fx_log_image(g_after, IMAGE), size);
    CHECK(test, memcmp(g_before, g_after, size) == 0);
}

CTEST_SUITE("dump_old_money",
            {"an_empty_log_dumps_the_money_counts_at_zero", t_an_empty_log_dumps_the_money_counts_at_zero},
            {"the_money_family_is_left_out_unless_asked_for", t_the_money_family_is_left_out_unless_asked_for},
            {"a_night_of_receipts_dumps_its_sums_in_the_old_hub", t_a_night_of_receipts_dumps_its_sums_in_the_old_hub},
            {"a_night_of_totals_dumps_the_bar_and_door_totals", t_a_night_of_totals_dumps_the_bar_and_door_totals},
            {"splits_and_hours_print_only_the_cells_in_use", t_splits_and_hours_print_only_the_cells_in_use},
            {"receipts_print_by_number_with_their_stored_fields", t_receipts_print_by_number_with_their_stored_fields},
            {"the_sales_counts_hold_the_marks_and_rejections", t_the_sales_counts_hold_the_marks_and_rejections},
            {"a_forecast_night_prints_its_stored_figures", t_a_forecast_night_prints_its_stored_figures},
            {"the_old_log_is_unchanged_after_a_money_dump", t_the_old_log_is_unchanged_after_a_money_dump})
