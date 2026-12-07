#include <string.h>

#include "systems/venue/calendar/calendar_ask/tests/calendar_ask_bench.h"

enum { TAIL_BYTES = 128, EVENT_MARK = 0xc0 };

void ask_bench_series_id(uint8_t identity[16], unsigned number) {
    memset(identity, 0, VENUE_CALENDAR_ID_BYTES);
    identity[0] = ASK_BENCH_SERIES_MARK;
    identity[14] = (uint8_t)(number >> 8);
    identity[15] = (uint8_t)number;
}

static void event_id(uint8_t identity[16], unsigned number) {
    memset(identity, 0, VENUE_CALENDAR_ID_BYTES);
    identity[0] = EVENT_MARK;
    identity[15] = (uint8_t)number;
}

bool ask_bench_brand(uint8_t brand, const char *name) {
    unsigned char buffer[TAIL_BYTES] = {0};
    size_t length = strlen(name);
    calendar_brand_set fixed = {.brand = brand, .name_bytes = (uint8_t)length};
    memcpy(buffer, &fixed, sizeof fixed);
    memcpy(buffer + sizeof fixed, name, length);
    return ask_bench_fold(CALENDAR_BRAND_SET, buffer, (uint32_t)(sizeof fixed + length), false) == EVTEST_OK;
}

bool ask_bench_series(unsigned number, const char *name) {
    unsigned char buffer[TAIL_BYTES] = {0};
    size_t length = strlen(name);
    calendar_put_series fixed = {.name_bytes = (uint16_t)length};
    ask_bench_series_id(fixed.series_id, number);
    memcpy(buffer, &fixed, sizeof fixed);
    memcpy(buffer + sizeof fixed, name, length);
    return ask_bench_fold(CALENDAR_SERIES_SET, buffer, (uint32_t)(sizeof fixed + length), false) == EVTEST_OK;
}

bool calendar_ask_bench_event(uint32_t number, uint32_t series) {
    calendar_event_set core = {.start_utc = ASK_BENCH_START, .end_utc = ASK_BENCH_END, .brand = 1, .status = 1};
    calendar_put_event_series link;
    event_id(core.event_id, number);
    event_id(link.event_id, number);
    ask_bench_series_id(link.series_id, series);
    if (ask_bench_fold(CALENDAR_EVENT_SET, &core, sizeof core, false) != EVTEST_OK) return false;
    return ask_bench_fold(CALENDAR_EVENT_SERIES_SET, &link, sizeof link, false) == EVTEST_OK;
}

bool calendar_ask_bench_standard(void) {
    return calendar_ask_bench_open() && ask_bench_brand(1, "Party Hall") && ask_bench_brand(2, "Garden Stage") &&
           ask_bench_series(1, "Twin") && ask_bench_series(2, "twin") && ask_bench_series(3, "Monthly Example") &&
           calendar_ask_bench_event(1, 3);
}
