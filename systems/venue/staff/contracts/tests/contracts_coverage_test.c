#include "ctest/ctest.h"
#include "systems/venue/staff/contracts/tests/contracts_bench.h"

enum { H_2200 = 10, H_2300 = 11, H_0000 = 12, H_0100 = 13, H_0500 = 17, H_0600 = 18, BAR = 0, DOOR = 1 };

static contracts_night_cover g_coverage;

typedef struct shift_window {
    int hour;
    int minute;
    int minutes;
    uint8_t position;
} shift_window;

static bool shift(unsigned event, const char *night, shift_window window, uint32_t person) {
    bench_shift_spec record = {event, night, window.hour, window.minute, window.minutes, window.position, person, true};
    return bench_shift(&record);
}

static bool shift_between(unsigned event, int64_t start_utc, int64_t end_utc) {
    bench_shift_spec who = {.position = BENCH_BAR, .person = BENCH_BEN, .fixed = true};
    return bench_shift_at(event, start_utc, end_utc, &who);
}

static bool staff(void) {
    staff_contract ben = bench_summarised(BENCH_BEN, "2026-09-01", "2026-10");
    staff_contract owner = bench_contract(BENCH_ANA, STAFF_KIND_OWNER, "2025-03-01", 0);
    return bench_scene() && contracts_bench_put(&ben) && contracts_bench_put(&owner) && contracts_bench_role(BENCH_BAR, STAFF_ROLE_BAR) &&
           contracts_bench_role(BENCH_DOOR, STAFF_ROLE_DOOR);
}

static bool cover(const char *night, const venue_money_money *money) {
    contracts_world world = contracts_bench_world();
    return contracts_coverage(&world, money, contracts_bench_day(night), &g_coverage);
}

static const contracts_cover *bar(void) {
    return &g_coverage.registers[BAR];
}

static const contracts_cover *door(void) {
    return &g_coverage.registers[DOOR];
}

static bool busy_bar_night(void) {
    int32_t night = contracts_bench_day("2026-11-07");
    bench_hour_slot first = {VENUE_MONEY_LANE_BAR, H_2300};
    bench_hour_slot second = {VENUE_MONEY_LANE_BAR, H_0000};
    bench_hour_slot third = {VENUE_MONEY_LANE_BAR, H_0100};
    return contracts_bench_receipts(night, first, 39, 796) && contracts_bench_receipts(night, second, 44, 914) &&
           contracts_bench_receipts(night, third, 52, 876);
}

static void t_load_needs_one_declared_person_per_45_receipts(ctest_t *test) {
    CHECK(test, staff() && busy_bar_night());
    CHECK(test, shift(1, "2026-11-07", (shift_window){22, 0, 480, BENCH_BAR}, BENCH_BEN));
    CHECK(test, shift(2, "2026-11-08", (shift_window){0, 30, 90, BENCH_BAR}, BENCH_DIA));
    CHECK(test, cover("2026-11-07", bench_money_to_change()));
    CHECK_EQ_I64(test, g_coverage.night, contracts_bench_day("2026-11-07"));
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
    CHECK_EQ_U64(test, bar()->passes, 0);
}

static void t_a_register_without_receipts_is_ok(ctest_t *test) {
    CHECK(test, staff() && busy_bar_night());
    CHECK(test, shift(1, "2026-11-07", (shift_window){22, 0, 480, BENCH_BAR}, BENCH_BEN));
    CHECK(test, cover("2026-11-07", bench_money_to_change()));
    CHECK_EQ_U64(test, door()->fails, 0);
    CHECK_EQ_U64(test, door()->incomplete, 0);
    CHECK_EQ_U64(test, door()->passes, 1);
    CHECK_EQ_I64(test, door()->turnover_per_staff_hour_cents, 0);
}

static void t_a_shift_counts_for_an_hour_it_covers_at_least_half_of(ctest_t *test) {
    int32_t night = contracts_bench_day("2026-11-07");
    CHECK(test, staff() && contracts_bench_receipts(night, (bench_hour_slot){VENUE_MONEY_LANE_BAR, H_2200}, 5, 1000) &&
                    contracts_bench_receipts(night, (bench_hour_slot){VENUE_MONEY_LANE_BAR, H_2300}, 5, 1000));
    CHECK(test, shift(1, "2026-11-07", (shift_window){22, 30, 59, BENCH_BAR}, BENCH_BEN));
    CHECK(test, cover("2026-11-07", bench_money_to_change()));
    CHECK_EQ_U64(test, bar()->hours[H_2200].declared, 1);
    CHECK_EQ_U64(test, bar()->hours[H_2300].declared, 0);
    CHECK_EQ_U64(test, bar()->fail_hour[CONTRACTS_COVER_PRESENCE], H_2300);
}

static void t_staff_without_a_contract_never_satisfy_the_rule(ctest_t *test) {
    CHECK(test, staff() && contracts_bench_receipts(contracts_bench_day("2026-11-07"), (bench_hour_slot){VENUE_MONEY_LANE_DOOR, H_2300}, 20, 800));
    CHECK(test, shift(1, "2026-11-07", (shift_window){22, 0, 240, BENCH_DOOR}, BENCH_DIA));
    CHECK(test, shift(2, "2026-11-07", (shift_window){22, 0, 240, BENCH_DJ}, BENCH_BEN));
    CHECK(test, cover("2026-11-07", bench_money_to_change()));
    CHECK_EQ_U64(test, door()->hours[H_2300].not_declared, 1);
    CHECK_EQ_U64(test, door()->hours[H_2300].declared, 0);
    CHECK_EQ_U64(test, door()->fail_hour[CONTRACTS_COVER_PRESENCE], H_2300);
    CHECK_EQ_U64(test, door()->fail_hour[CONTRACTS_COVER_LOAD], H_2300);
    CHECK_EQ_U64(test, door()->fail_hour[CONTRACTS_COVER_TURNOVER], CONTRACTS_NO_HOUR);
}

static void t_the_owner_counts_as_declared_staff(ctest_t *test) {
    CHECK(test, staff() && contracts_bench_receipts(contracts_bench_day("2026-11-07"), (bench_hour_slot){VENUE_MONEY_LANE_DOOR, H_2300}, 20, 800));
    CHECK(test, shift(1, "2026-11-07", (shift_window){22, 0, 240, BENCH_DOOR}, BENCH_ANA));
    CHECK(test, cover("2026-11-07", bench_money_to_change()));
    CHECK_EQ_U64(test, door()->hours[H_2300].declared, 1);
    CHECK_EQ_U64(test, door()->passes, 1);
}

static void t_more_than_300_eur_per_declared_staff_hour_fails_the_turnover(ctest_t *test) {
    CHECK(test, staff() && contracts_bench_receipts(contracts_bench_day("2026-11-07"), (bench_hour_slot){VENUE_MONEY_LANE_BAR, H_2200}, 40, 1000));
    CHECK(test, shift(1, "2026-11-07", (shift_window){22, 0, 60, BENCH_BAR}, BENCH_BEN));
    CHECK(test, cover("2026-11-07", bench_money_to_change()));
    CHECK_EQ_I64(test, bar()->turnover_per_staff_hour_cents, 40000);
    CHECK_EQ_U64(test, bar()->fail_hour[CONTRACTS_COVER_TURNOVER], H_2200);
    CHECK_EQ_U64(test, bar()->fail_hour[CONTRACTS_COVER_LOAD], CONTRACTS_NO_HOUR);
    CHECK_EQ_U64(test, bar()->fails, 1);
}

static void t_an_unmirrored_device_in_use_makes_its_register_incomplete(ctest_t *test) {
    CHECK(test, staff() && contracts_bench_receipts(contracts_bench_day("2026-11-07"), (bench_hour_slot){VENUE_MONEY_LANE_BAR, H_2200}, 10, 1000));
    CHECK(test, shift(1, "2026-11-07", (shift_window){22, 0, 120, BENCH_BAR}, BENCH_BEN));
    CHECK(test, bench_unmirrored_device(BOOKS_REGISTER_BAR, contracts_bench_day("2026-11-08")));
    CHECK(test, cover("2026-11-07", bench_money_to_change()));
    CHECK_EQ_U64(test, bar()->passes, 1);
    CHECK(test, cover("2026-11-08", bench_money_to_change()));
    CHECK_EQ_U64(test, bar()->incomplete, 1);
    CHECK_EQ_U64(test, bar()->passes, 0);
    CHECK_EQ_U64(test, bar()->fails, 0);
    CHECK_EQ_U64(test, door()->incomplete, 0);
    CHECK_EQ_U64(test, door()->passes, 1);
}

static void t_without_the_fiscal_slice_every_register_is_incomplete(ctest_t *test) {
    CHECK(test, staff() && contracts_bench_receipts(contracts_bench_day("2026-11-07"), (bench_hour_slot){VENUE_MONEY_LANE_BAR, H_2200}, 10, 1000));
    CHECK(test, !cover("2026-11-07", NULL));
}

static void t_the_clock_change_night_is_marked_and_counted_in_elapsed_hours(ctest_t *test) {
    CHECK(test, staff());
    CHECK(test, shift_between(1, bench_at("2026-10-24", 22, 0), bench_at("2026-10-25", 6, 0)));
    CHECK(test, shift_between(2, bench_at("2026-10-17", 22, 0), bench_at("2026-10-18", 6, 0)));
    CHECK(test, cover("2026-10-24", bench_money_to_change()));
    CHECK_EQ_U64(test, g_coverage.clock_change, 1);
    CHECK_EQ_U64(test, bar()->hours[H_0600].declared, 1);
    CHECK_EQ_U64(test, bar()->declared_staff_minutes, 510);
    CHECK(test, cover("2026-10-17", bench_money_to_change()));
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
