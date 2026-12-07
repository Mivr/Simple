#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/fiscal/tests/fiscal_bench.h"

enum { GENERATED_REPORTS = 40, GENERATOR_MULTIPLIER = 1103515245, GENERATOR_STEP = 12345, SHIFT = 8 };

static int32_t november(void) {
    return bench_month("2026-11");
}

static fiscal_month month_of(uint8_t register_kind) {
    fiscal_month month = {.month_day = bench_month("2026-11"), .register_kind = register_kind};
    return month;
}

static bool add_device(const char *label, const char *serial, uint8_t register_kind, uint8_t mirror) {
    bench_spec spec = {label, serial, register_kind, mirror, bench_month("2026-01")};
    books_fiscal_device_set device = bench_device(&spec);
    return bench_add_device(&device);
}

static bool put_vat(uint8_t device, int64_t group_b, int64_t total) {
    books_fiscal_report_set report = bench_vat(bench_at_month(device, november(), BOOKS_REPORT_PRINTED), 0, group_b);
    report.amounts[FISCAL_VAT_TOTAL] = total;
    return bench_put_report(&report);
}

static int64_t groups_of(uint8_t register_kind) {
    fiscal_month month = month_of(register_kind);
    return fiscal_register_groups_vat(fiscal_bench_book(), &month);
}

static void t_a_half_cent_rounds_up(ctest_t *test) {
    CHECK(test, fiscal_bench_open() && add_device("bar-1", "XB000101", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS));
    CHECK(test, put_vat(1, 3, 1));
    CHECK_EQ_I64(test, groups_of(BOOKS_REGISTER_BAR), 1);
    CHECK(test, put_vat(1, 2, 0));
    CHECK_EQ_I64(test, groups_of(BOOKS_REGISTER_BAR), 0);
    CHECK(test, put_vat(1, 462030, 77005));
    CHECK_EQ_I64(test, groups_of(BOOKS_REGISTER_BAR), 77005);
}

static void t_a_negative_turnover_rounds_away_from_zero(ctest_t *test) {
    CHECK(test, fiscal_bench_open() && add_device("bar-1", "XB000101", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS));
    CHECK(test, put_vat(1, -3, -1));
    CHECK_EQ_I64(test, groups_of(BOOKS_REGISTER_BAR), -1);
}

static void t_a_rate_of_zero_gives_no_vat(ctest_t *test) {
    books_fiscal_report_set report;
    CHECK(test, fiscal_bench_open() && add_device("bar-1", "XB000101", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS));
    report = bench_vat(bench_at_month(1, november(), BOOKS_REPORT_PRINTED), 5000000, 0);
    report.amounts[FISCAL_VAT_TOTAL] = 0;
    CHECK(test, bench_put_report(&report));
    CHECK_EQ_I64(test, groups_of(BOOKS_REGISTER_BAR), 0);
}

static void t_no_report_gives_zero(ctest_t *test) {
    CHECK(test, fiscal_bench_open() && add_device("bar-1", "XB000101", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS));
    CHECK_EQ_I64(test, groups_of(BOOKS_REGISTER_BAR), 0);
}

static void t_a_device_not_mirrored_is_left_out(ctest_t *test) {
    CHECK(test, fiscal_bench_open() && add_device("bar-j", "XJ000301", BOOKS_REGISTER_BAR, BOOKS_MIRROR_NONE));
    CHECK(test, put_vat(1, 462030, 77005));
    CHECK_EQ_I64(test, groups_of(BOOKS_REGISTER_BAR), 0);
}

static void t_an_inactive_device_is_left_out(ctest_t *test) {
    bench_spec spec = {"bar-1", "XB000101", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS, bench_month("2026-12")};
    books_fiscal_device_set device = bench_device(&spec);
    CHECK(test, fiscal_bench_open() && bench_add_device(&device));
    CHECK(test, !put_vat(1, 462030, 77005));
    CHECK_EQ_I64(test, groups_of(BOOKS_REGISTER_BAR), 0);
}

static void t_a_device_closed_before_the_month_is_left_out(ctest_t *test) {
    bench_spec spec = {"bar-1", "XB000101", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS, bench_month("2026-01")};
    books_fiscal_device_set device = bench_device(&spec);
    CHECK(test, fiscal_bench_open() && bench_add_device(&device));
    CHECK(test, put_vat(1, 462030, 77005));
    CHECK_EQ_I64(test, groups_of(BOOKS_REGISTER_BAR), 77005);
    device.device = 1;
    device.to_day = fiscal_bench_day("2026-10-31");
    CHECK(test, bench_add_device(&device));
    CHECK_EQ_I64(test, groups_of(BOOKS_REGISTER_BAR), 0);
}

static void t_stored_figures_past_their_limits_are_clamped(ctest_t *test) {
    static fiscal_book image;
    int64_t limit = FISCAL_AMOUNT_MAX_CENTS;
    int64_t rate = FISCAL_RATE_STANDARD;
    CHECK(test, fiscal_bench_open() && add_device("bar-1", "XB000101", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS));
    CHECK(test, put_vat(1, 462030, 77005));
    memcpy(&image, fiscal_bench_book(), sizeof image);
    image.reports[0].amounts[FISCAL_GROUP_B] = INT64_MIN;
    image.reports[0].amounts[FISCAL_GROUP_V] = INT64_MAX;
    image.reports[0].rates[FISCAL_GROUP_V] = UINT16_MAX;
    CHECK(test, fiscal_bench_preset(&image));
    CHECK_EQ_I64(test, groups_of(BOOKS_REGISTER_BAR),
                 -((limit * rate * 2 + (10000 + rate)) / (2 * (10000 + rate))) +
                     ((limit * BOOKS_RATE_MAX * 2 + (10000 + BOOKS_RATE_MAX)) / (2 * (10000 + BOOKS_RATE_MAX))));
}

static void t_another_register_is_left_out(ctest_t *test) {
    CHECK(test, fiscal_bench_open() && add_device("bar-1", "XB000101", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS));
    CHECK(test, put_vat(1, 462030, 77005));
    CHECK_EQ_I64(test, groups_of(BOOKS_REGISTER_DOOR), 0);
    CHECK_EQ_I64(test, groups_of(BOOKS_REGISTER_OTHER), 0);
}

static void t_several_devices_of_one_register_are_summed(ctest_t *test) {
    CHECK(test, fiscal_bench_open() && add_device("bar-1", "XB000101", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS));
    CHECK(test, add_device("bar-2", "XB000102", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS));
    CHECK(test, add_device("door-1", "XD000201", BOOKS_REGISTER_DOOR, BOOKS_MIRROR_POS));
    CHECK(test, put_vat(1, 462030, 77005));
    CHECK(test, put_vat(2, 3, 1));
    CHECK(test, put_vat(3, 6000, 1000));
    CHECK_EQ_I64(test, groups_of(BOOKS_REGISTER_BAR), 77006);
    CHECK_EQ_I64(test, groups_of(BOOKS_REGISTER_DOOR), 1000);
}

static void t_a_month_or_register_out_of_range_gives_zero(ctest_t *test) {
    fiscal_month month = month_of(BOOKS_REGISTER_BAR);
    CHECK(test, fiscal_bench_open() && add_device("bar-1", "XB000101", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS));
    CHECK(test, put_vat(1, 462030, 77005));
    month.month_day++;
    CHECK_EQ_I64(test, fiscal_register_groups_vat(fiscal_bench_book(), &month), 0);
    month = month_of(0);
    CHECK_EQ_I64(test, fiscal_register_groups_vat(fiscal_bench_book(), &month), 0);
    CHECK_EQ_I64(test, fiscal_register_groups_vat(NULL, &month), 0);
    CHECK_EQ_I64(test, fiscal_register_groups_vat(fiscal_bench_book(), NULL), 0);
}

static uint32_t next_draw(uint32_t *state) {
    *state = *state * GENERATOR_MULTIPLIER + GENERATOR_STEP;
    return *state >> SHIFT;
}

static books_fiscal_report_set generated(uint32_t *state) {
    books_fiscal_report_set report = bench_vat(bench_at_month(1, november(), BOOKS_REPORT_PRINTED), 0, 0);
    for (size_t group = 0; group < BOOKS_RATES; group++) {
        report.amounts[group] = (int64_t)(next_draw(state) % 2000001u) - 1000000;
        report.rates[group] = group == FISCAL_GROUP_A ? 0 : (uint16_t)(next_draw(state) % (BOOKS_RATE_MAX + 1u));
    }
    return report;
}

static bool stored(const books_fiscal_report_set *report) {
    uint8_t outcome = bench_report_outcome(report);
    return outcome == BENCH_ACCEPTED || outcome == BENCH_NOTHING;
}

static bool agrees_for_offsets(books_fiscal_report_set report) {
    static const int64_t offsets[] = {-101, -100, -1, 0, 1, 100, 101};
    fiscal_key key = bench_key(1, BOOKS_REPORT_VAT, november(), BOOKS_REPORT_PRINTED);
    int64_t sum;
    report.amounts[FISCAL_VAT_TOTAL] = 0;
    if (!stored(&report)) return false;
    sum = groups_of(BOOKS_REGISTER_BAR);
    for (size_t index = 0; index < sizeof offsets / sizeof offsets[0]; index++) {
        int64_t gap = offsets[index];
        report.amounts[FISCAL_VAT_TOTAL] = sum + gap;
        if (!stored(&report)) return false;
        if (fiscal_vat_ok(fiscal_bench_report(&key)) != ((gap < 0 ? -gap : gap) <= FISCAL_TOLERANCE_CENTS)) return false;
    }
    return true;
}

static void t_register_groups_vat_agrees_with_vat_ok(ctest_t *test) {
    uint32_t state = 7;
    CHECK(test, fiscal_bench_open() && add_device("bar-1", "XB000101", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS));
    for (unsigned count = 0; count < GENERATED_REPORTS; count++) CHECK(test, agrees_for_offsets(generated(&state)));
}

CTEST_SUITE("fiscal_groups",
    {"a_half_cent_rounds_up", t_a_half_cent_rounds_up},
    {"a_negative_turnover_rounds_away_from_zero", t_a_negative_turnover_rounds_away_from_zero},
    {"a_rate_of_zero_gives_no_vat", t_a_rate_of_zero_gives_no_vat},
    {"no_report_gives_zero", t_no_report_gives_zero},
    {"a_device_not_mirrored_is_left_out", t_a_device_not_mirrored_is_left_out},
    {"an_inactive_device_is_left_out", t_an_inactive_device_is_left_out},
    {"a_device_closed_before_the_month_is_left_out", t_a_device_closed_before_the_month_is_left_out},
    {"stored_figures_past_their_limits_are_clamped", t_stored_figures_past_their_limits_are_clamped},
    {"another_register_is_left_out", t_another_register_is_left_out},
    {"several_devices_of_one_register_are_summed", t_several_devices_of_one_register_are_summed},
    {"a_month_or_register_out_of_range_gives_zero", t_a_month_or_register_out_of_range_gives_zero},
    {"register_groups_vat_agrees_with_vat_ok", t_register_groups_vat_agrees_with_vat_ok})
