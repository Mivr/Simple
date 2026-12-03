#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/venue/calendar/calendar_view/src/calendar_view_glue.h"

core_str_t calendar_view_padded(const char *bytes, size_t capacity) {
    size_t length = 0;
    while (length < capacity && bytes[length] != '\0') length++;
    return (core_str_t){bytes, length};
}

bool calendar_view_valid_utf8(core_str_t text) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    size_t position = 0;
    while (position < text.len) {
        size_t length = json_utf8_seq_len(bytes + position, text.len - position);
        if (length == 0) return false;
        position += length;
    }
    return true;
}

bool calendar_view_put_plain(rows *builder, uint8_t key, core_str_t text) {
    if (text.len == 0) {
        rows_literal(builder, "(no name)");
        return true;
    }
    if (!calendar_view_valid_utf8(text)) return false;
    rows_text_masked(builder, key, text, ROWS_MASK_SPACE);
    return true;
}

void calendar_view_put_uuid(rows *builder, uint8_t key, const uint8_t identity[16]) {
    static const char digits[] = "0123456789abcdef";
    char shown[CALENDAR_VIEW_UUID_BYTES];
    size_t length = 0;
    for (size_t index = 0; index < 16; index++) {
        if (index == 4 || index == 6 || index == 8 || index == 10) shown[length++] = '-';
        shown[length++] = digits[identity[index] >> 4];
        shown[length++] = digits[identity[index] & 15u];
    }
    rows_text(builder, key, (core_str_t){shown, length});
}

void calendar_view_put_count(rows *builder, uint64_t count, const char *one, const char *many) {
    rows_unsigned(builder, CALENDAR_VIEW_KEY_COUNT, count);
    rows_literal(builder, " ");
    rows_literal(builder, count == 1 ? one : many);
}

const venue_calendar_brand *calendar_view_brand_record(const venue_calendar_calendar *calendar, uint8_t brand) {
    const venue_calendar_brand *record = venue_calendar_brand_of(calendar, brand);
    return record != NULL && record->brand == brand ? record : NULL;
}
