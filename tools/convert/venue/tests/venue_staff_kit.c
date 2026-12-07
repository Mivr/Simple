#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "tools/convert/venue/tests/venue_fuzz_app.h"
#include "tools/convert/venue/tests/venue_staff_kit.h"

enum { LINE_START = -60, LINE_END = 240, MONTH_DAY = 20000 };

void st_use(void) {
    kit_use(&venue_staff_app, club_host.group_bytes, club_host.window_bytes);
}

void st_event(uint8_t *event, uint8_t seed) {
    kit_identity(event, seed);
}

void st_stage(uint32_t corr, const st_stage_shape *shape) {
    old_shifts_stage_t old;
    memset(&old, 0, sizeof old);
    st_event(old.series, shape->series);
    old.first = shape->first;
    old.count = shape->count;
    old.total = shape->total;
    for (uint8_t index = 0; index < shape->count && index < OLD_STAFF_STAGE_LINES; index++) {
        old.line[index].position = (uint8_t)(shape->first + index + 1u);
        old.line[index].count = 1;
        old.line[index].start_offset = LINE_START;
        old.line[index].end_offset = (int16_t)(LINE_END + index);
    }
    kit_log(OLD_SHIFTS_DEFAULTS_STAGED, corr, &old, sizeof old);
}

void st_commit(uint32_t corr, uint8_t series, uint8_t total) {
    old_shifts_commit_t old;
    memset(&old, 0, sizeof old);
    st_event(old.series, series);
    old.since_utc = ST_SINCE;
    old.total = total;
    kit_log(OLD_SHIFTS_DEFAULTS_SET, corr, &old, sizeof old);
}

bool st_converted(void) {
    convert_report report;
    if (kit_convert(&report) != CONVERT_OK) return false;
    return kit_read() > 0;
}

const unsigned char *st_tail(int index, uint32_t fixed) {
    return index < 0 ? NULL : convert_venue_kit_records[index].copy + fixed;
}

void st_planned(uint32_t corr, uint8_t count, uint16_t index) {
    old_contracts_planned_t old;
    memset(&old, 0, sizeof old);
    old.month_day = MONTH_DAY;
    old.index = index;
    old.count = count;
    for (uint8_t row = 0; row < count && row < OLD_STAFF_PLANNED_ROWS; row++) {
        old.rows[row].start_utc = ST_SINCE + row * 3600;
        old.rows[row].end_utc = ST_SINCE + row * 3600 + 1800;
        old.rows[row].person = 1u + row;
        old.rows[row].position = 2;
        old.rows[row].slot = (uint8_t)(1u + row);
        old.rows[row].event_first = 5u + row;
    }
    kit_log(OLD_CONTRACTS_PLANNED_SET, corr, &old, sizeof old);
}
