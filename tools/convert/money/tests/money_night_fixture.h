#ifndef TOOLS_CONVERT_MONEY_TESTS_MONEY_NIGHT_FIXTURE_H
#define TOOLS_CONVERT_MONEY_TESTS_MONEY_NIGHT_FIXTURE_H

#include <stdint.h>

enum {
    FIXTURE_NIGHT = 20100,
    FIXTURE_TOTALS_NIGHT = 20101,
    FIXTURE_DROPPED_NIGHT = 20102,
    FIXTURE_NIGHT_START_UTC = 1736676000,
    FIXTURE_DAY_SECONDS = 86400,
    FIXTURE_RECORDS = 9,
    FIXTURE_NIGHTS = 3,
    FIXTURE_CELLS = 4,
    FIXTURE_LANE_HOURS = 24,
    FIXTURE_PAYLOAD_BYTES = 72
};

typedef struct fixture_cell {
    uint8_t lane;
    uint8_t hour;
    uint16_t receipts;
    int32_t cents;
} fixture_cell;

typedef struct fixture_night {
    int32_t night;
    uint8_t source;
    uint8_t final;
    uint8_t record;
    uint8_t reserved;
    fixture_cell cells[FIXTURE_CELLS];
} fixture_night;

uint32_t fixture_record(uint32_t index, uint16_t *type, unsigned char *payload);
const fixture_night *fixture_expected(uint32_t index);
int32_t fixture_cell_cents(const fixture_night *night, uint32_t lane, uint32_t hour, uint16_t *receipts);

#endif
