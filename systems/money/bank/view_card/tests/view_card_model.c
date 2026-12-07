#include "systems/money/bank/view_card/tests/view_card_model.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"

enum { SECONDS_DAY = 86400, LAST_SHOWN_DAY = 84005, OFFSET_S = 7200, WEEK = 7 };

static char text[MODEL_TEXT_BYTES];
static size_t used;

static const char *const weekdays[WEEK] = {"Thursday", "Friday", "Saturday", "Sunday", "Monday", "Tuesday", "Wednesday"};

void view_card_model_reset(void) {
    used = 0;
    text[0] = 0;
}

void view_card_model_put(const char *literal) {
    view_card_model_put_bytes(literal, strlen(literal));
}

void model_u64(uint64_t value) {
    char digits[24];
    size_t count = 0;
    do {
        digits[count++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value != 0);
    while (count > 0) view_card_model_put_bytes(&digits[--count], 1);
}

void model_two(uint64_t value) {
    char digits[2] = {(char)('0' + value / 10u % 10u), (char)('0' + value % 10u)};
    view_card_model_put_bytes(digits, 2);
}

void view_card_model_put_bytes(const void *bytes, size_t length) {
    if (used + length >= sizeof text) return;
    memcpy(text + used, bytes, length);
    used += length;
    text[used] = 0;
}

size_t model_length(void) {
    return used;
}

void model_truncate(size_t length) {
    if (length > used) return;
    used = length;
    text[used] = 0;
}

const char *view_card_model_chars(void) {
    return text;
}

void view_card_model_cents(int64_t cents) {
    uint64_t magnitude = cents < 0 ? (uint64_t)0 - (uint64_t)cents : (uint64_t)cents;
    if (cents < 0) view_card_model_put("-");
    model_u64(magnitude / 100u);
    view_card_model_put(".");
    model_two(magnitude % 100u);
}

void view_card_model_eur(int64_t cents) {
    view_card_model_cents(cents);
    view_card_model_put(" EUR");
}

void model_date(int64_t day) {
    char shown[16];
    int64_t kept = day < 0 ? 0 : day > LAST_SHOWN_DAY ? LAST_SHOWN_DAY : day;
    size_t length = eutime_day_to_text((int32_t)kept, shown, sizeof shown);
    view_card_model_put_bytes(shown, length);
}

void model_time(int64_t utc) {
    int64_t last = (int64_t)LAST_SHOWN_DAY * SECONDS_DAY;
    int64_t moment = utc < 0 ? 0 : utc > last ? last : utc;
    int32_t day = eutime_local_day(moment, OFFSET_S);
    int64_t second = moment + eutime_offset_s(moment, OFFSET_S) - (int64_t)day * SECONDS_DAY;
    model_date(day);
    view_card_model_put(" ");
    model_two((uint64_t)(second / 3600));
    view_card_model_put(":");
    model_two((uint64_t)(second % 3600 / 60));
}

void model_weekday(int32_t night, bool full) {
    const char *name = weekdays[((night % WEEK) + WEEK) % WEEK];
    view_card_model_put_bytes(name, full ? strlen(name) : 3);
}

void model_uuid(const uint8_t bytes[BANK_ID_BYTES]) {
    static const char hex[] = "0123456789abcdef";
    for (size_t index = 0; index < BANK_ID_BYTES; index++) {
        char pair[2] = {hex[bytes[index] >> 4], hex[bytes[index] & 15u]};
        if (index == 4 || index == 6 || index == 8 || index == 10) view_card_model_put("-");
        view_card_model_put_bytes(pair, 2);
    }
}

int64_t view_card_model_add(int64_t first, int64_t second) {
    if (second > 0 && first > INT64_MAX - second) return INT64_MAX;
    if (second < 0 && first < INT64_MIN - second) return INT64_MIN;
    return first + second;
}

int64_t view_card_model_subtract(int64_t first, int64_t second) {
    if (second < 0 && first > INT64_MAX + second) return INT64_MAX;
    if (second > 0 && first < INT64_MIN + second) return INT64_MIN;
    return first - second;
}

int64_t view_card_model_negate(int64_t value) {
    return value == INT64_MIN ? INT64_MAX : -value;
}

size_t model_limit(size_t start) {
    return start + MODEL_BUDGET - MODEL_RESERVE;
}

void model_count(uint64_t count, const char *one, const char *many) {
    model_u64(count);
    view_card_model_put(" ");
    view_card_model_put(count == 1u ? one : many);
}

void model_difference(int64_t difference, bool sentence) {
    view_card_model_put(sentence ? "Difference: " : "difference: ");
    if (difference > 0) {
        view_card_model_put("Viva has ");
        view_card_model_eur(difference);
        view_card_model_put(" more than the receipts");
    } else if (difference < 0) {
        view_card_model_put("the receipts have ");
        view_card_model_eur(view_card_model_negate(difference));
        view_card_model_put(" more card money than Viva");
    } else {
        view_card_model_put("none");
    }
}
