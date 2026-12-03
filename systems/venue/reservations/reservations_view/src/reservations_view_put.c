#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/reservations/reservations_view/src/reservations_view_glue.h"

enum {
    SECONDS_MINUTE = 60,
    SECONDS_HOUR = 3600,
    SECONDS_DAY = 86400,
    UUID_BYTES = 36,
    TIME_BYTES = 16,
    FIELD_WORDS = 7
};

typedef struct {
    uint8_t bit;
    const char *word;
} reservations_view_field_word;

static const reservations_view_field_word reservations_view_field_words[FIELD_WORDS] = {
    {RESERVATIONS_CHANGE_EVENT, "event"}, {RESERVATIONS_CHANGE_TABLE, "table"},   {RESERVATIONS_CHANGE_PARTY, "party"},
    {RESERVATIONS_CHANGE_ARRIVAL, "arrival"}, {RESERVATIONS_CHANGE_NOTES, "notes"}, {RESERVATIONS_CHANGE_STATUS, "status"},
    {RESERVATIONS_CHANGE_GUEST, "guest"},
};

core_str_t reservations_view_padded(const char *bytes, size_t capacity) {
    size_t length = 0;
    while (length < capacity && bytes[length] != '\0') length++;
    return (core_str_t){bytes, length};
}

void reservations_view_put_value(rows *builder, uint8_t key, core_str_t text) {
    if (text.len == 0) {
        rows_literal(builder, "-");
        return;
    }
    rows_text_spaced(builder, key, text);
}

void reservations_view_put_padded(rows *builder, uint8_t key, const char *bytes, size_t capacity) {
    reservations_view_put_value(builder, key, reservations_view_padded(bytes, capacity));
}

void reservations_view_put_uuid(rows *builder, uint8_t key, const uint8_t identity[16]) {
    static const char digits[] = "0123456789abcdef";
    char shown[UUID_BYTES];
    size_t length = 0;
    for (size_t index = 0; index < 16; index++) {
        if (index == 4 || index == 6 || index == 8 || index == 10) shown[length++] = '-';
        shown[length++] = digits[identity[index] >> 4];
        shown[length++] = digits[identity[index] & 15u];
    }
    rows_text(builder, key, (core_str_t){shown, length});
}

static void reservations_view_two_digits(char *out, int64_t value) {
    out[0] = (char)('0' + value / 10 % 10);
    out[1] = (char)('0' + value % 10);
}

void reservations_view_put_time(rows *builder, uint8_t key, int64_t utc) {
    const int64_t last_utc = 7258107599;
    char shown[TIME_BYTES];
    int64_t clamped = utc < 0 ? 0 : (utc > last_utc ? last_utc : utc);
    int64_t local = clamped + eutime_offset_s(clamped, VENUE_CALENDAR_UTC_OFFSET_S);
    int64_t second_of_day = local % SECONDS_DAY;
    size_t length = eutime_day_to_text(eutime_local_day(clamped, VENUE_CALENDAR_UTC_OFFSET_S), shown, sizeof shown);
    shown[length++] = ' ';
    reservations_view_two_digits(shown + length, second_of_day / SECONDS_HOUR);
    shown[length + 2] = ':';
    reservations_view_two_digits(shown + length + 3, second_of_day % SECONDS_HOUR / SECONDS_MINUTE);
    rows_text(builder, key, (core_str_t){shown, length + 5});
}

void reservations_view_put_day(rows *builder, uint8_t key, int32_t day) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t length = eutime_day_to_text(day, shown, sizeof shown);
    rows_text(builder, key, (core_str_t){shown, length});
}

void reservations_view_put_arrival(rows *builder, uint16_t minutes) {
    char shown[5];
    reservations_view_two_digits(shown, minutes / SECONDS_MINUTE);
    shown[2] = ':';
    reservations_view_two_digits(shown + 3, minutes % SECONDS_MINUTE);
    rows_text(builder, RESERVATIONS_VIEW_KEY_ARRIVAL, (core_str_t){shown, sizeof shown});
}

void reservations_view_put_fields(rows *builder, uint8_t fields) {
    bool first = true;
    if (fields == 0) {
        rows_literal(builder, "-");
        return;
    }
    for (size_t index = 0; index < FIELD_WORDS; index++) {
        if ((fields & reservations_view_field_words[index].bit) == 0) continue;
        if (!first) rows_literal(builder, ", ");
        rows_literal(builder, reservations_view_field_words[index].word);
        first = false;
    }
}

void reservations_view_put_count(rows *builder, uint64_t count, const char *one, const char *many) {
    rows_unsigned(builder, RESERVATIONS_VIEW_KEY_COUNT, count);
    rows_literal(builder, " ");
    rows_literal(builder, count == 1 ? one : many);
}

const char *reservations_view_status_word(uint8_t status) {
    if (status == RESERVATIONS_STATUS_ACTIVE) return "active";
    if (status == RESERVATIONS_STATUS_CANCELLED) return "cancelled";
    return "not booked";
}

const char *reservations_view_mark_word(uint8_t mark) {
    if (mark == RESV_MARK_WAITING) return "change waiting";
    if (mark == RESV_MARK_FAILED) return "last change failed";
    return "in sync";
}
