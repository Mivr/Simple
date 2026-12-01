#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/monthcheck/tests/mcfx.h"

static mcfx_world_t g_first;
static mcfx_world_t g_second;
static monthcheck_t g_first_check;
static monthcheck_t g_second_check;
static mcfx_raise_t g_first_raises[MCFX_RAISES_CAP];
static mcfx_raise_t g_second_raises[MCFX_RAISES_CAP];

static bool busy_world(mcfx_world_t *world) {
    return mcfx_clean_month(world) && mcfx_account(world, "wallet-eur", MCFX_EUR, "2026-10-01", NULL) == 2 &&
           mcfx_device(world, SALES_REG_DOOR, FISCAL_MIRROR_POS, "2026-01-01") == 2 &&
           mcfx_cash(world, "2026-11-26", LEDGER_OUT, 450) == 3 &&
           mcfx_close(world, "2026-10-01", mcfx_utc("2026-11-09", MCFX_NOON)) &&
           mcfx_cash(world, "2026-10-20", LEDGER_IN, 700) == 4 &&
           mcfx_shift(world, "2026-11-21", 1, MCFX_PERSON, 0, 4500);
}

static bool same_slices(void) {
    return memcmp(&g_first.bankbook, &g_second.bankbook, sizeof g_first.bankbook) == 0 &&
           memcmp(&g_first.recon, &g_second.recon, sizeof g_first.recon) == 0 &&
           memcmp(&g_first.fiscal, &g_second.fiscal, sizeof g_first.fiscal) == 0 &&
           memcmp(&g_first.monthend, &g_second.monthend, sizeof g_first.monthend) == 0 &&
           memcmp(&g_first.ledger, &g_second.ledger, sizeof g_first.ledger) == 0 &&
           memcmp(&g_first.sales, &g_second.sales, sizeof g_first.sales) == 0 &&
           memcmp(&g_first.shifts, &g_second.shifts, sizeof g_first.shifts) == 0;
}

static bool same_check(const char *month, const char *today) {
    return mcfx_check(&g_first, month, today, &g_first_check) &&
           mcfx_check(&g_second, month, today, &g_second_check) &&
           memcmp(&g_first_check, &g_second_check, sizeof g_first_check) == 0;
}

static bool same_figures(const char *month) {
    monthcheck_inputs_t first = mcfx_inputs(&g_first);
    monthcheck_inputs_t second = mcfx_inputs(&g_second);
    monthend_figures_t first_figures, second_figures;
    return monthcheck_figures(&first, mcfx_day(month), &first_figures) &&
           monthcheck_figures(&second, mcfx_day(month), &second_figures) &&
           memcmp(&first_figures, &second_figures, sizeof first_figures) == 0;
}

static void t_a_replayed_log_gives_the_same_checklist_and_figures(ctest_t *test) {
    CHECK(test, busy_world(&g_first));
    mcfx_replay(&g_first, &g_second);
    CHECK(test, same_slices());
    CHECK(test, same_check("2026-11-01", "2026-12-08"));
    CHECK(test, same_check("2026-10-01", "2026-12-08"));
    CHECK(test, same_check("2026-11-01", "2026-12-02"));
    CHECK(test, same_figures("2026-11-01"));
    CHECK(test, same_figures("2026-10-01"));
    CHECK(test, mcfx_check(&g_first, "2026-10-01", "2026-12-08", &g_first_check));
    CHECK_EQ_U64(test, g_first_check.changed, 1);
}

static bool same_tick(const char *day, int32_t second_of_day) {
    size_t first, second;
    memset(g_first_raises, 0, sizeof g_first_raises);
    memset(g_second_raises, 0, sizeof g_second_raises);
    first = mcfx_tick(&g_first, mcfx_utc(day, second_of_day), g_first_raises);
    second = mcfx_tick(&g_second, mcfx_utc(day, second_of_day), g_second_raises);
    return first == second && memcmp(g_first_raises, g_second_raises, sizeof g_first_raises) == 0;
}

static void t_the_same_ticks_raise_the_same_notifications(ctest_t *test) {
    size_t step;
    CHECK(test, busy_world(&g_first));
    mcfx_replay(&g_first, &g_second);
    for (step = 0; step < 8; step++) CHECK(test, same_tick("2026-12-11", MCFX_NOON + (int32_t)step));
    CHECK_EQ_U64(test, notify_count(&g_first.notify), 5);
    CHECK(test, memcmp(&g_first.notify, &g_second.notify, sizeof g_first.notify) == 0);
}

static void t_the_checklist_does_not_change_its_inputs(ctest_t *test) {
    CHECK(test, busy_world(&g_first));
    mcfx_replay(&g_first, &g_second);
    CHECK(test, mcfx_check(&g_first, "2026-11-01", "2026-12-08", &g_first_check));
    CHECK(test, mcfx_check(&g_first, "2026-11-01", "2026-12-08", &g_second_check));
    CHECK(test, memcmp(&g_first_check, &g_second_check, sizeof g_first_check) == 0);
    CHECK(test, same_slices());
}

CTEST_SUITE("monthcheck_replay",
            {"a_replayed_log_gives_the_same_checklist_and_figures",
             t_a_replayed_log_gives_the_same_checklist_and_figures},
            {"the_same_ticks_raise_the_same_notifications", t_the_same_ticks_raise_the_same_notifications},
            {"the_checklist_does_not_change_its_inputs", t_the_checklist_does_not_change_its_inputs})
