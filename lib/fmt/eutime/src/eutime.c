#include "lib/fmt/eutime/eutime.h"

int32_t eutime_offset_s(int64_t utc, int32_t base_offset_s) {
    (void)utc;
    return base_offset_s;
}

int32_t eutime_local_day(int64_t utc, int32_t base_offset_s) {
    (void)utc;
    (void)base_offset_s;
    return 0;
}

int32_t eutime_night(int64_t utc, int32_t base_offset_s) {
    (void)utc;
    (void)base_offset_s;
    return 0;
}

int64_t eutime_night_start_utc(int32_t night, int32_t base_offset_s) {
    (void)night;
    (void)base_offset_s;
    return 0;
}

int64_t eutime_local_to_utc(int32_t day, int32_t second_of_day, int32_t base_offset_s) {
    (void)day;
    (void)second_of_day;
    (void)base_offset_s;
    return 0;
}

bool eutime_day_from_text(core_str_t text, int32_t *day) {
    (void)text;
    (void)day;
    return false;
}

size_t eutime_day_to_text(int32_t day, char *out, size_t cap) {
    (void)day;
    (void)out;
    (void)cap;
    return 0;
}
