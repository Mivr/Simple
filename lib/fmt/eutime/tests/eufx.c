#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/eutime/eutime.h"

int32_t eufx_day(const char *text);
void eufx_date_text(char *out, int32_t year, int32_t month, int32_t day);
int64_t eufx_at(int32_t day, int64_t second_of_day);
int32_t eufx_weekday_from_sunday(int32_t day);

static const int32_t not_a_day = -999999;

int32_t eufx_day(const char *text) {
    int32_t day = not_a_day;
    return eutime_day_from_text(core_str_from_cstr(text), &day) ? day : not_a_day;
}

static void put_digits(char *out, int32_t n, int32_t value) {
    int32_t v = value;
    int32_t i;
    for (i = n - 1; i >= 0; i--) {
        out[i] = (char)('0' + v % 10);
        v /= 10;
    }
}

void eufx_date_text(char *out, int32_t year, int32_t month, int32_t day) {
    put_digits(out, 4, year);
    out[4] = '-';
    put_digits(out + 5, 2, month);
    out[7] = '-';
    put_digits(out + 8, 2, day);
    out[10] = '\0';
}

int64_t eufx_at(int32_t day, int64_t second_of_day) {
    return (int64_t)day * 86400 + second_of_day;
}

int32_t eufx_weekday_from_sunday(int32_t day) {
    return (day + 4) % 7;
}
