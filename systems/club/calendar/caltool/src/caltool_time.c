#include "systems/club/calendar/caltool/src/caltool_impl.h"

static const int64_t last_second_of_9999 = 253402300799;
static const int64_t seconds_per_day = 86400;
static const int64_t days_from_year_0_to_1970 = 719468;

typedef struct {
    int64_t year;
    int64_t month;
    int64_t day;
} civil_date_t;

static int64_t clamp_to_supported_years(int64_t unix_seconds) {
    if (unix_seconds < 0) return 0;
    if (unix_seconds > last_second_of_9999) return last_second_of_9999;
    return unix_seconds;
}

static civil_date_t civil_from_days(int64_t days_since_1970) {
    int64_t z = days_since_1970 + days_from_year_0_to_1970;
    int64_t era = z / 146097;
    int64_t day_of_era = z - era * 146097;
    int64_t year_of_era = (day_of_era - day_of_era / 1460 + day_of_era / 36524 - day_of_era / 146096) / 365;
    int64_t day_of_year = day_of_era - (365 * year_of_era + year_of_era / 4 - year_of_era / 100);
    int64_t month_from_march = (5 * day_of_year + 2) / 153;
    civil_date_t d;
    d.day = day_of_year - (153 * month_from_march + 2) / 5 + 1;
    d.month = month_from_march < 10 ? month_from_march + 3 : month_from_march - 9;
    d.year = year_of_era + era * 400 + (d.month <= 2 ? 1 : 0);
    return d;
}

static void put_digits(char *out, int64_t value, int width) {
    int i;
    for (i = width - 1; i >= 0; i--) {
        out[i] = (char)('0' + value % 10);
        value /= 10;
    }
}

void caltool_iso_utc(int64_t unix_seconds, char out[CALTOOL_ISO_SIZE]) {
    int64_t s = clamp_to_supported_years(unix_seconds);
    int64_t second_of_day = s % seconds_per_day;
    civil_date_t d = civil_from_days(s / seconds_per_day);
    put_digits(out, d.year, 4);
    out[4] = '-';
    put_digits(out + 5, d.month, 2);
    out[7] = '-';
    put_digits(out + 8, d.day, 2);
    out[10] = 'T';
    put_digits(out + 11, second_of_day / 3600, 2);
    out[13] = ':';
    put_digits(out + 14, second_of_day % 3600 / 60, 2);
    out[16] = ':';
    put_digits(out + 17, second_of_day % 60, 2);
    out[19] = 'Z';
    out[20] = '\0';
}
