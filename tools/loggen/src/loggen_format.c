#include "tools/loggen/src/loggen_format.h"

#include "tools/loggen/src/loggen_words.h"

static const char hex_digits[] = "0123456789abcdef";

uint64_t loggen_days_from_civil(uint64_t year, uint64_t month, uint64_t day) {
    uint64_t shifted_year = month <= 2u ? year - 1u : year;
    uint64_t era = shifted_year / 400u;
    uint64_t year_of_era = shifted_year % 400u;
    uint64_t month_part = month > 2u ? month - 3u : month + 9u;
    uint64_t day_of_year = (153u * month_part + 2u) / 5u + day - 1u;
    uint64_t day_of_era = year_of_era * 365u + year_of_era / 4u - year_of_era / 100u + day_of_year;
    return era * 146097u + day_of_era - 719468u;
}

void loggen_put_padded(core_buf_t *out, uint64_t value, uint32_t width) {
    char digits[LOGGEN_DIGITS_MAX];
    uint32_t used = 0;
    uint64_t rest = value;
    while (used < width && used < LOGGEN_DIGITS_MAX) {
        digits[used] = hex_digits[rest % 10u];
        rest = rest / 10u;
        used++;
    }
    while (used > 0) {
        used--;
        core_buf_put_char(out, digits[used]);
    }
}

void loggen_put_hex(core_buf_t *out, uint64_t value, uint32_t width) {
    for (uint32_t place = width; place > 0; place--) {
        core_buf_put_char(out, hex_digits[(value >> ((place - 1u) * 4u)) & 15u]);
    }
}

void loggen_put_date(core_buf_t *out, uint64_t days) {
    uint64_t shifted = days + 719468u;
    uint64_t era = shifted / 146097u;
    uint64_t day_of_era = shifted % 146097u;
    uint64_t year_of_era = (day_of_era - day_of_era / 1460u + day_of_era / 36524u - day_of_era / 146096u) / 365u;
    uint64_t day_of_year = day_of_era - (365u * year_of_era + year_of_era / 4u - year_of_era / 100u);
    uint64_t month_part = (5u * day_of_year + 2u) / 153u;
    uint64_t day = day_of_year - (153u * month_part + 2u) / 5u + 1u;
    uint64_t month = month_part < 10u ? month_part + 3u : month_part - 9u;
    uint64_t year = year_of_era + era * 400u + (month <= 2u ? 1u : 0u);
    loggen_put_padded(out, year, 4);
    core_buf_put_char(out, '-');
    loggen_put_padded(out, month, 2);
    core_buf_put_char(out, '-');
    loggen_put_padded(out, day, 2);
}

void loggen_put_month(core_buf_t *out, uint64_t months) {
    loggen_put_padded(out, 1970u + months / 12u, 4);
    core_buf_put_char(out, '-');
    loggen_put_padded(out, months % 12u + 1u, 2);
}

void loggen_put_name(core_buf_t *out, uint64_t seed, uint64_t value) {
    core_buf_put_str(out, core_str_from_cstr(loggen_word(value)));
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, core_str_from_cstr(loggen_word(loggen_mix(seed, value) >> 8)));
}

void loggen_put_euro(core_buf_t *out, uint64_t seed, uint64_t value) {
    uint64_t mixed = loggen_mix(seed, value);
    core_buf_put_u64(out, 1u + mixed % 400u);
    core_buf_put_char(out, '.');
    loggen_put_padded(out, (mixed >> 16) % 100u, 2);
}

void loggen_put_uuid(core_buf_t *out, uint64_t index) {
    loggen_put_hex(out, index, 2);
    core_buf_put_str(out, core_str_from_cstr("000100-0000-0000-0000-000000000000"));
}

void loggen_put_booking_uuid(core_buf_t *out, uint64_t guest) {
    loggen_put_hex(out, guest & 255u, 2);
    loggen_put_hex(out, guest >> 8, 2);
    core_buf_put_str(out, core_str_from_cstr("0200-0000-0000-0000-000000000000"));
}

void loggen_put_time(core_buf_t *out, uint64_t value) {
    uint64_t slot = value % 8u;
    loggen_put_padded(out, 19u + slot / 2u, 2);
    core_buf_put_char(out, ':');
    loggen_put_padded(out, (slot % 2u) * 30u, 2);
}
