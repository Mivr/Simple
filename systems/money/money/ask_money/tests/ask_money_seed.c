#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/ask_money/tests/ask_money_bench.h"

enum { NAME_BYTES = 128, MINUTE_S = 60 };

static int hex_value(char symbol) {
    if (symbol >= '0' && symbol <= '9') return symbol - '0';
    if (symbol >= 'a' && symbol <= 'f') return symbol - 'a' + 10;
    if (symbol >= 'A' && symbol <= 'F') return symbol - 'A' + 10;
    return -1;
}

bool bench_identity(const char *uuid, uint8_t identity[16]) {
    size_t place = 0;
    if (strlen(uuid) != 36u) return false;
    for (size_t index = 0; index < 16u; index++) {
        if (place == 8u || place == 13u || place == 18u || place == 23u) place++;
        if (hex_value(uuid[place]) < 0 || hex_value(uuid[place + 1u]) < 0) return false;
        identity[index] = (uint8_t)(hex_value(uuid[place]) * 16 + hex_value(uuid[place + 1u]));
        place += 2u;
    }
    return true;
}

int32_t ask_money_bench_night(const char *date) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(date), &day)) return INT32_MIN;
    return day;
}

int64_t ask_money_bench_local(const char *date, int32_t hour, int32_t minute) {
    return eutime_local_to_utc(ask_money_bench_night(date), hour * BENCH_HOUR_S + minute * MINUTE_S, BENCH_UTC_OFFSET_S);
}

bool ask_money_bench_core(const calendar_event_set *core) {
    return ask_money_bench_fold(MONEY_FOREIGN_CALENDAR_EVENT_SET, core, sizeof *core, false) == EVTEST_OK;
}

bool ask_money_bench_event(const char *uuid, const char *date, int32_t start_hour, int32_t hours) {
    calendar_event_set core = {.brand = 1, .status = 1, .kind = 1};
    if (!bench_identity(uuid, core.event_id)) return false;
    core.start_utc = ask_money_bench_local(date, start_hour, 0);
    core.end_utc = core.start_utc + (int64_t)hours * BENCH_HOUR_S;
    return ask_money_bench_core(&core);
}

bool ask_money_bench_draft(const char *uuid, const char *name) {
    unsigned char buffer[NAME_BYTES] = {0};
    size_t length = strlen(name);
    calendar_put_name head = {.text_bytes = (uint16_t)length};
    if (!bench_identity(uuid, head.event_id)) return false;
    memcpy(buffer, &head, sizeof head);
    memcpy(buffer + sizeof head, name, length);
    return ask_money_bench_fold(MONEY_FOREIGN_CALENDAR_EVENT_NAMED, buffer, (uint32_t)(sizeof head + length), false) == EVTEST_OK;
}

bool bench_example(void) {
    return ask_money_bench_reset() && ask_money_bench_event("3f1e9a52-7c4b-4d2e-9a61-0b5c8d7e2f10", "2026-12-05", 23, 7) &&
           ask_money_bench_event("11111111-2222-4333-8444-555555555555", "1999-12-31", 10, 1) &&
           ask_money_bench_draft("99999999-2222-4333-8444-555555555555", "Only A Name");
}
