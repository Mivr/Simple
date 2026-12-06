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

const venue_calendar_brand *calendar_view_brand_record(const venue_calendar_calendar *calendar, uint8_t brand) {
    const venue_calendar_brand *record = venue_calendar_brand_of(calendar, brand);
    return record != NULL && record->brand == brand ? record : NULL;
}
