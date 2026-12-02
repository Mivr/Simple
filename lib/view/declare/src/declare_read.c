#include "lib/view/declare/src/declare_internal.h"

static uint16_t declare_get_u16(const unsigned char *wire) {
    return (uint16_t)(wire[0] | (wire[1] << 8));
}

static bool declare_read_lengths(const unsigned char *wire, uint32_t bytes, const declare_kind *kind,
                                 declare_view *view) {
    uint64_t total = DECLARE_HEADER_BYTES;
    uint64_t place = DECLARE_HEADER_BYTES;
    for (uint8_t index = 0; index < DECLARE_TEXTS; index++) {
        uint16_t length = declare_get_u16(wire + index * DECLARE_LENGTH_BYTES);
        uint16_t cap = index < kind->text_count ? kind->caps[index] : 0;
        if (length > cap) return false;
        total += length;
    }
    if (total != bytes) return false;
    for (uint8_t index = 0; index < kind->text_count; index++) {
        size_t length = declare_get_u16(wire + index * DECLARE_LENGTH_BYTES);
        view->texts[index] = (core_str_t){length == 0 ? NULL : (const char *)wire + place, length};
        place += length;
    }
    return true;
}

static void declare_read_fields(const unsigned char *wire, declare_view *view) {
    view->order = declare_get_u16(wire + DECLARE_ORDER_AT);
    view->annotations = wire[DECLARE_ANNOTATIONS_AT];
    view->has_directory = wire[DECLARE_DIRECTORY_AT];
    view->verbs = wire[DECLARE_VERBS_AT];
    view->serve = wire[DECLARE_SERVE_AT];
}

static bool declare_texts_valid(const declare_view *view) {
    for (uint8_t index = 0; index < DECLARE_TEXTS; index++) {
        if (!declare_text_valid(view->texts[index].ptr, view->texts[index].len)) return false;
    }
    return true;
}

bool declare_wire_read(const unsigned char *wire, uint32_t bytes, uint8_t row_kind, declare_view *view) {
    const declare_kind *kind = declare_kind_of(row_kind);
    declare_view read = {0};
    if (view == NULL) return false;
    *view = read;
    if (wire == NULL || kind == NULL || bytes < DECLARE_HEADER_BYTES) return false;
    if (!declare_read_lengths(wire, bytes, kind, &read)) return false;
    declare_read_fields(wire, &read);
    if (!declare_fields_allowed(kind, &read) || !declare_texts_valid(&read)) return false;
    *view = read;
    return true;
}
