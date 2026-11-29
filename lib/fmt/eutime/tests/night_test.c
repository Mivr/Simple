#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"

int64_t eufx_at(int32_t day, int64_t second_of_day);

static const int64_t march_switch_2024 = 1711846800;
static const int64_t october_switch_2024 = 1729990800;
static const int32_t march_sunday_2024 = 19813;
static const int32_t october_sunday_2024 = 20023;

static void t_night_starts_at_local_noon(ctest_t *t) {
    CHECK_EQ_I64(t, EUTIME_NIGHT_STARTS_AT_S, 43200);
    CHECK_EQ_I64(t, eutime_night_start_utc(19737, 7200), eufx_at(19737, 43200 - 7200));
    CHECK_EQ_I64(t, eutime_night_start_utc(19905, 7200), eufx_at(19905, 43200 - 10800));
    CHECK_EQ_I64(t, eutime_night_start_utc(19737, 0), eufx_at(19737, 43200));
    CHECK_EQ_I64(t, eutime_night_start_utc(19905, 0), eufx_at(19905, 43200 - 3600));
}

static void t_night_is_named_by_the_date_it_starts_on(ctest_t *t) {
    CHECK_EQ_I64(t, eutime_night(eufx_at(19905, 43200 - 10800), 7200), 19905);
    CHECK_EQ_I64(t, eutime_night(eufx_at(19905, 43200 - 10801), 7200), 19904);
    CHECK_EQ_I64(t, eutime_night(eufx_at(19906, 0), 7200), 19905);
    CHECK_EQ_I64(t, eutime_night(eufx_at(19906, 43200 - 10801), 7200), 19905);
    CHECK_EQ_I64(t, eutime_night(eufx_at(19737, 43200), 0), 19737);
    CHECK_EQ_I64(t, eutime_night(eufx_at(19737, 43199), 0), 19736);
}

static void check_boundary(ctest_t *t, int32_t night, int32_t base, int64_t start) {
    CHECK_EQ_I64(t, eutime_night_start_utc(night, base), start);
    CHECK_EQ_I64(t, eutime_night(start, base), night);
    CHECK_EQ_I64(t, eutime_night(start - 1, base), night - 1);
}

static void t_night_boundaries_on_the_march_switch_day(ctest_t *t) {
    check_boundary(t, march_sunday_2024 - 1, 7200, eufx_at(march_sunday_2024 - 1, 43200 - 7200));
    check_boundary(t, march_sunday_2024, 7200, eufx_at(march_sunday_2024, 43200 - 10800));
    check_boundary(t, march_sunday_2024 - 1, 0, eufx_at(march_sunday_2024 - 1, 43200));
    check_boundary(t, march_sunday_2024, 0, eufx_at(march_sunday_2024, 43200 - 3600));
    CHECK_EQ_I64(t, eutime_night(march_switch_2024 - 1, 7200), march_sunday_2024 - 1);
    CHECK_EQ_I64(t, eutime_night(march_switch_2024, 7200), march_sunday_2024 - 1);
    CHECK_EQ_I64(t, eutime_night_start_utc(march_sunday_2024, 7200) -
                        eutime_night_start_utc(march_sunday_2024 - 1, 7200), 82800);
}

static void t_night_boundaries_on_the_october_switch_day(ctest_t *t) {
    check_boundary(t, october_sunday_2024 - 1, 7200, eufx_at(october_sunday_2024 - 1, 43200 - 10800));
    check_boundary(t, october_sunday_2024, 7200, eufx_at(october_sunday_2024, 43200 - 7200));
    check_boundary(t, october_sunday_2024 - 1, 0, eufx_at(october_sunday_2024 - 1, 43200 - 3600));
    check_boundary(t, october_sunday_2024, 0, eufx_at(october_sunday_2024, 43200));
    CHECK_EQ_I64(t, eutime_night(october_switch_2024 - 1, 7200), october_sunday_2024 - 1);
    CHECK_EQ_I64(t, eutime_night(october_switch_2024 + 3599, 7200), october_sunday_2024 - 1);
    CHECK_EQ_I64(t, eutime_night_start_utc(october_sunday_2024, 7200) -
                        eutime_night_start_utc(october_sunday_2024 - 1, 7200), 90000);
}

static int64_t night_errors(int32_t base) {
    int64_t wrong = 0;
    int32_t n;
    for (n = 0; n < 84005; n++) {
        int64_t start = eutime_night_start_utc(n, base);
        int64_t length = eutime_night_start_utc(n + 1, base) - start;
        wrong += eutime_night(start, base) != n;
        wrong += eutime_night(start - 1, base) != n - 1;
        wrong += length != 82800 && length != 86400 && length != 90000;
    }
    return wrong;
}

static void t_every_night_starts_where_the_previous_one_ends(ctest_t *t) {
    CHECK_EQ_I64(t, night_errors(7200), 0);
    CHECK_EQ_I64(t, night_errors(0), 0);
    CHECK_EQ_I64(t, night_errors(3600), 0);
}

static void t_first_hours_of_1970_belong_to_night_minus_one(ctest_t *t) {
    CHECK_EQ_I64(t, eutime_night(0, 7200), -1);
    CHECK_EQ_I64(t, eutime_night(-86400 * 3, 7200), -1);
    CHECK_EQ_I64(t, eutime_night(INT64_MIN, 0), -1);
    CHECK_EQ_I64(t, eutime_night_start_utc(0, 7200), 36000);
    CHECK_EQ_I64(t, eutime_night_start_utc(-5, 7200), 36000);
    CHECK_EQ_I64(t, eutime_night_start_utc(INT32_MIN, 0), 43200);
}

static void t_nights_after_2199_are_clamped(ctest_t *t) {
    CHECK_EQ_I64(t, eutime_night_start_utc(INT32_MAX, 0), eufx_at(84005, 43200));
    CHECK_EQ_I64(t, eutime_night(INT64_MAX, 0), 84005);
    CHECK_EQ_I64(t, eutime_night(INT64_MAX, 7200), 84005);
}

CTEST_SUITE("eutime_night",
    {"night_starts_at_local_noon", t_night_starts_at_local_noon},
    {"night_is_named_by_the_date_it_starts_on", t_night_is_named_by_the_date_it_starts_on},
    {"night_boundaries_on_the_march_switch_day", t_night_boundaries_on_the_march_switch_day},
    {"night_boundaries_on_the_october_switch_day", t_night_boundaries_on_the_october_switch_day},
    {"every_night_starts_where_the_previous_one_ends", t_every_night_starts_where_the_previous_one_ends},
    {"first_hours_of_1970_belong_to_night_minus_one", t_first_hours_of_1970_belong_to_night_minus_one},
    {"nights_after_2199_are_clamped", t_nights_after_2199_are_clamped})
