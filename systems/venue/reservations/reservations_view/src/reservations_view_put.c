#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/reservations/reservations_view/src/reservations_view_glue.h"

enum { SECONDS_MINUTE = 60, FIELD_WORDS = 7 };

typedef struct reservations_view_field_word {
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

static void reservations_view_two_digits(char *out, int64_t value) {
    out[0] = (char)('0' + value / 10 % 10);
    out[1] = (char)('0' + value % 10);
}

void reservations_view_put_time(rows *builder, uint8_t key, int64_t utc) {
    const int64_t last_utc = 7258107599;
    words_put_time(builder, key, utc > last_utc ? last_utc : utc, VENUE_CALENDAR_UTC_OFFSET_S);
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
