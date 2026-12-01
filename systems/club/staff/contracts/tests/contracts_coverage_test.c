#include "ctest/ctest.h"
#include "systems/club/staff/contracts/tests/cfx.h"

enum { H_2200 = 10, H_2300 = 11, H_0000 = 12, H_0100 = 13, H_0500 = 17, H_0600 = 18, BAR = 0, DOOR = 1 };

static contracts_coverage_t g_coverage;

static bool shift(unsigned event, const char *night, int hour, int minute, int minutes, uint8_t position,
                  uint32_t person) {
    cfx_shift_t record = {event, night, hour, minute, minutes, position, person, true};
    return cfx_shift(&record);
}

static bool staff(void) {
    contracts_contract_t ben = cfx_summarised(CFX_BEN, "2026-09-01", "2026-10");
    contracts_contract_t owner = cfx_contract(CFX_ANA, CONTRACTS_OWNER, "2025-03-01", 0);
    return cfx_open() && cfx_put(&ben) && cfx_put(&owner) && cfx_role(CFX_BAR, CONTRACTS_ROLE_BAR) &&
           cfx_role(CFX_DOOR, CONTRACTS_ROLE_DOOR);
}

static bool cover(const char *night, const fiscal_slice_t *fiscal) {
    return contracts_coverage(cfx_contracts(), cfx_shifts(), cfx_cal(), cfx_sales(), fiscal, cfx_day(night),
                              &g_coverage);
}

static const contracts_cover_t *bar(void) {
    return &g_coverage.registers[BAR];
}

static const contracts_cover_t *door(void) {
    return &g_coverage.registers[DOOR];
}

static bool busy_bar_night(void) {
    int32_t night = cfx_day("2026-11-07");
    return cfx_receipts(night, SALES_REG_BAR, H_2300, 39, 796) && cfx_receipts(night, SALES_REG_BAR, H_0000, 44, 914) &&
           cfx_receipts(night, SALES_REG_BAR, H_0100, 52, 876);
}

static void t_load_needs_one_declared_person_per_45_receipts(ctest_t *test) {
    CHECK(test, staff() && busy_bar_night());
    CHECK(test, shift(1, "2026-11-07", 22, 0, 480, CFX_BAR, CFX_BEN));
    CHECK(test, shift(2, "2026-11-08", 0, 30, 90, CFX_BAR, CFX_DIA));
    CHECK(test, cover("2026-11-07", cfx_fiscal()));
    CHECK_EQ_I64(test, g_coverage.night, cfx_day("2026-11-07"));
    CHECK_EQ_U64(test, bar()->hours[H_0100].receipts, 52);
    CHECK_EQ_I64(test, bar()->hours[H_0100].cents, 52 * 876);
    CHECK_EQ_U64(test, bar()->hours[H_0100].declared, 1);
    CHECK_EQ_U64(test, bar()->hours[H_0100].not_declared, 1);
    CHECK_EQ_U64(test, bar()->hours[H_0000].not_declared, 1);
    CHECK_EQ_U64(test, bar()->hours[H_2300].not_declared, 0);
    CHECK_EQ_U64(test, bar()->fail_hour[CONTRACTS_COVER_LOAD], H_0100);
    CHECK_EQ_U64(test, bar()->fail_hour[CONTRACTS_COVER_PRESENCE], CONTRACTS_NO_HOUR);
    CHECK_EQ_U64(test, bar()->fail_hour[CONTRACTS_COVER_TURNOVER], CONTRACTS_NO_HOUR);
    CHECK_EQ_U64(test, bar()->declared_staff_minutes, 450);
    CHECK_EQ_I64(test, bar()->turnover_per_staff_hour_cents, (39 * 796 + 44 * 914 + 52 * 876) * 60 / 450);
    CHECK_EQ_U64(test, bar()->fails, 1);
    CHECK_EQ_U64(test, bar()->ok, 0);
}

static void t_a_register_without_receipts_is_ok(ctest_t *test) {
    CHECK(test, staff() && busy_bar_night());
    CHECK(test, shift(1, "2026-11-07", 22, 0, 480, CFX_BAR, CFX_BEN));
    CHECK(test, cover("2026-11-07", cfx_fiscal()));
    CHECK_EQ_U64(test, door()->fails, 0);
    CHECK_EQ_U64(test, door()->incomplete, 0);
    CHECK_EQ_U64(test, door()->ok, 1);
    CHECK_EQ_I64(test, door()->turnover_per_staff_hour_cents, 0);
}

static void t_a_shift_counts_for_an_hour_it_covers_at_least_half_of(ctest_t *test) {
    int32_t night = cfx_day("2026-11-07");
    CHECK(test, staff() && cfx_receipts(night, SALES_REG_BAR, H_2200, 5, 1000) &&
                    cfx_receipts(night, SALES_REG_BAR, H_2300, 5, 1000));
    CHECK(test, shift(1, "2026-11-07", 22, 30, 59, CFX_BAR, CFX_BEN));
    CHECK(test, cover("2026-11-07", cfx_fiscal()));
    CHECK_EQ_U64(test, bar()->hours[H_2200].declared, 1);
    CHECK_EQ_U64(test, bar()->hours[H_2300].declared, 0);
    CHECK_EQ_U64(test, bar()->fail_hour[CONTRACTS_COVER_PRESENCE], H_2300);
}

static void t_staff_without_a_contract_never_satisfy_the_rule(ctest_t *test) {
    CHECK(test, staff() && cfx_receipts(cfx_day("2026-11-07"), SALES_REG_DOOR, H_2300, 20, 800));
    CHECK(test, shift(1, "2026-11-07", 22, 0, 240, CFX_DOOR, CFX_DIA));
    CHECK(test, shift(2, "2026-11-07", 22, 0, 240, CFX_DJ, CFX_BEN));
    CHECK(test, cover("2026-11-07", cfx_fiscal()));
    CHECK_EQ_U64(test, door()->hours[H_2300].not_declared, 1);
    CHECK_EQ_U64(test, door()->hours[H_2300].declared, 0);
    CHECK_EQ_U64(test, door()->fail_hour[CONTRACTS_COVER_PRESENCE], H_2300);
    CHECK_EQ_U64(test, door()->fail_hour[CONTRACTS_COVER_LOAD], H_2300);
    CHECK_EQ_U64(test, door()->fail_hour[CONTRACTS_COVER_TURNOVER], CONTRACTS_NO_HOUR);
}

static void t_the_owner_counts_as_declared_staff(ctest_t *test) {
    CHECK(test, staff() && cfx_receipts(cfx_day("2026-11-07"), SALES_REG_DOOR, H_2300, 20, 800));
    CHECK(test, shift(1, "2026-11-07", 22, 0, 240, CFX_DOOR, CFX_ANA));
    CHECK(test, cover("2026-11-07", cfx_fiscal()));
    CHECK_EQ_U64(test, door()->hours[H_2300].declared, 1);
    CHECK_EQ_U64(test, door()->ok, 1);
}

static void t_more_than_300_eur_per_declared_staff_hour_fails_the_turnover(ctest_t *test) {
    CHECK(test, staff() && cfx_receipts(cfx_day("2026-11-07"), SALES_REG_BAR, H_2200, 40, 1000));
    CHECK(test, shift(1, "2026-11-07", 22, 0, 60, CFX_BAR, CFX_BEN));
    CHECK(test, cover("2026-11-07", cfx_fiscal()));
    CHECK_EQ_I64(test, bar()->turnover_per_staff_hour_cents, 40000);
    CHECK_EQ_U64(test, bar()->fail_hour[CONTRACTS_COVER_TURNOVER], H_2200);
    CHECK_EQ_U64(test, bar()->fail_hour[CONTRACTS_COVER_LOAD], CONTRACTS_NO_HOUR);
    CHECK_EQ_U64(test, bar()->fails, 1);
}

static void t_an_unmirrored_device_in_use_makes_its_register_incomplete(ctest_t *test) {
    CHECK(test, staff() && cfx_receipts(cfx_day("2026-11-07"), SALES_REG_BAR, H_2200, 10, 1000));
    CHECK(test, shift(1, "2026-11-07", 22, 0, 120, CFX_BAR, CFX_BEN));
    CHECK(test, cfx_unmirrored_device(SALES_REG_BAR, cfx_day("2026-11-08")));
    CHECK(test, cover("2026-11-07", cfx_fiscal()));
    CHECK_EQ_U64(test, bar()->ok, 1);
    CHECK(test, cover("2026-11-08", cfx_fiscal()));
    CHECK_EQ_U64(test, bar()->incomplete, 1);
    CHECK_EQ_U64(test, bar()->ok, 0);
    CHECK_EQ_U64(test, bar()->fails, 0);
    CHECK_EQ_U64(test, door()->incomplete, 0);
    CHECK_EQ_U64(test, door()->ok, 1);
}

static void t_without_the_fiscal_slice_every_register_is_incomplete(ctest_t *test) {
    CHECK(test, staff() && cfx_receipts(cfx_day("2026-11-07"), SALES_REG_BAR, H_2200, 10, 1000));
    CHECK(test, cover("2026-11-07", NULL));
    CHECK_EQ_U64(test, bar()->incomplete, 1);
    CHECK_EQ_U64(test, door()->incomplete, 1);
    CHECK_EQ_U64(test, bar()->fails, 1);
    CHECK_EQ_U64(test, bar()->fail_hour[CONTRACTS_COVER_PRESENCE], H_2200);
    CHECK_EQ_I64(test, bar()->turnover_per_staff_hour_cents, -1);
    CHECK_EQ_U64(test, bar()->ok, 0);
}

static void t_the_clock_change_night_is_marked_and_counted_in_elapsed_hours(ctest_t *test) {
    CHECK(test, staff());
    CHECK(test, cfx_shift_at(1, cfx_at("2026-10-24", 22, 0), cfx_at("2026-10-25", 6, 0), CFX_BAR, CFX_BEN, true));
    CHECK(test, cfx_shift_at(2, cfx_at("2026-10-17", 22, 0), cfx_at("2026-10-18", 6, 0), CFX_BAR, CFX_BEN, true));
    CHECK(test, cover("2026-10-24", cfx_fiscal()));
    CHECK_EQ_U64(test, g_coverage.clock_change, 1);
    CHECK_EQ_U64(test, bar()->hours[H_0600].declared, 1);
    CHECK_EQ_U64(test, bar()->declared_staff_minutes, 510);
    CHECK(test, cover("2026-10-17", cfx_fiscal()));
    CHECK_EQ_U64(test, g_coverage.clock_change, 0);
    CHECK_EQ_U64(test, bar()->hours[H_0500].declared, 1);
    CHECK_EQ_U64(test, bar()->hours[H_0600].declared, 0);
}

CTEST_SUITE("contracts_coverage",
    {"load_needs_one_declared_person_per_45_receipts", t_load_needs_one_declared_person_per_45_receipts},
    {"a_register_without_receipts_is_ok", t_a_register_without_receipts_is_ok},
    {"a_shift_counts_for_an_hour_it_covers_at_least_half_of", t_a_shift_counts_for_an_hour_it_covers_at_least_half_of},
    {"staff_without_a_contract_never_satisfy_the_rule", t_staff_without_a_contract_never_satisfy_the_rule},
    {"the_owner_counts_as_declared_staff", t_the_owner_counts_as_declared_staff},
    {"more_than_300_eur_per_declared_staff_hour_fails_the_turnover",
     t_more_than_300_eur_per_declared_staff_hour_fails_the_turnover},
    {"an_unmirrored_device_in_use_makes_its_register_incomplete",
     t_an_unmirrored_device_in_use_makes_its_register_incomplete},
    {"without_the_fiscal_slice_every_register_is_incomplete", t_without_the_fiscal_slice_every_register_is_incomplete},
    {"the_clock_change_night_is_marked_and_counted_in_elapsed_hours",
     t_the_clock_change_night_is_marked_and_counted_in_elapsed_hours})
