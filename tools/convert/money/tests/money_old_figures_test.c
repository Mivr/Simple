#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/money/sales/sales.h"
#include "tools/convert/money/tests/money_night_fixture.h"

static sales_slice_t slice;

static const ev_type_t *row_of(uint16_t type) {
    for (size_t index = 0; index < sales_n_types; index++) {
        if (sales_types[index].id == type) return &sales_types[index];
    }
    return NULL;
}

static bool fold_fixture(void) {
    unsigned char payload[FIXTURE_PAYLOAD_BYTES];
    memset(&slice, 0, sizeof slice);
    for (uint32_t index = 0; index < FIXTURE_RECORDS; index++) {
        uint16_t type = 0;
        uint32_t bytes = fixture_record(index, &type, payload);
        ev_t event;
        memset(&event, 0, sizeof event);
        if (!ev_put(&event, row_of(type), payload, bytes)) return false;
        sales_fold(&slice, &event);
    }
    return true;
}

static void check_lane(ctest_t *test, const fixture_night *expected, uint8_t reg, uint32_t lane) {
    sales_hour_t hours[SALES_NIGHT_HOURS];
    (void)sales_night_hours(&slice, expected->night, reg, hours);
    for (uint32_t hour = 0; hour < SALES_NIGHT_HOURS; hour++) {
        uint16_t receipts = 0;
        int32_t cents = fixture_cell_cents(expected, lane, hour, &receipts);
        CHECK_EQ_U64(test, hours[hour].receipts, receipts);
        CHECK_EQ_I64(test, hours[hour].cents, cents);
    }
}

static void t_the_old_code_shows_the_fixture_figures(ctest_t *test) {
    CHECK(test, fold_fixture());
    for (uint32_t index = 0; index < FIXTURE_NIGHTS; index++) {
        const fixture_night *expected = fixture_expected(index);
        const sales_night_t *night = sales_night(&slice, expected->night);
        CHECK_EQ_U64(test, night == NULL ? SALES_SOURCE_NONE : night->source, expected->source);
        CHECK_EQ_U64(test, sales_night_final(&slice, expected->night) ? 1u : 0u, expected->final);
        check_lane(test, expected, SALES_REG_DOOR, 0);
        check_lane(test, expected, SALES_REG_BAR, 1);
    }
}

static void t_the_fixture_night_starts_where_the_old_code_says(ctest_t *test) {
    CHECK_EQ_I64(test, eutime_night_start_utc(FIXTURE_NIGHT, CLUB_UTC_OFFSET_S), FIXTURE_NIGHT_START_UTC);
    CHECK_EQ_U64(test, FIXTURE_LANE_HOURS, SALES_NIGHT_HOURS);
}

CTEST_SUITE("money_convert_old_figures", {"the_old_code_shows_the_fixture_figures", t_the_old_code_shows_the_fixture_figures},
            {"the_fixture_night_starts_where_the_old_code_says", t_the_fixture_night_starts_where_the_old_code_says})
