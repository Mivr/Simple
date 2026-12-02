#include <string.h>

#include "lib/view/declare/src/declare_internal.h"

static void declare_put_u16(unsigned char *wire, uint16_t value) {
    wire[0] = (unsigned char)(value & 0xFFu);
    wire[1] = (unsigned char)(value >> 8);
}

static void declare_put_header(const declare_view *view, unsigned char *wire) {
    for (uint8_t index = 0; index < DECLARE_TEXTS; index++) {
        declare_put_u16(wire + index * DECLARE_LENGTH_BYTES, (uint16_t)view->texts[index].len);
    }
    declare_put_u16(wire + DECLARE_ORDER_AT, view->order);
    wire[DECLARE_ANNOTATIONS_AT] = view->annotations;
    wire[DECLARE_DIRECTORY_AT] = view->has_directory;
    wire[DECLARE_VERBS_AT] = view->verbs;
    wire[DECLARE_SERVE_AT] = view->serve;
}

static void declare_put_texts(const declare_view *view, unsigned char *wire) {
    size_t place = DECLARE_HEADER_BYTES;
    for (uint8_t index = 0; index < DECLARE_TEXTS; index++) {
        if (view->texts[index].len == 0) continue;
        memcpy(wire + place, view->texts[index].ptr, view->texts[index].len);
        place += view->texts[index].len;
    }
}

uint32_t declare_wire_bytes(const declare_table *table, declare_ref ref) {
    declare_view view;
    if (declare_prepare(table, ref, &view) != DECLARE_FINE) return 0;
    return declare_view_bytes(&view);
}

uint32_t declare_wire_write(const declare_table *table, declare_ref ref, unsigned char *wire, uint32_t capacity) {
    declare_view view;
    uint32_t bytes = 0;
    if (wire == NULL || declare_prepare(table, ref, &view) != DECLARE_FINE) return 0;
    bytes = declare_view_bytes(&view);
    if (bytes > capacity) return 0;
    declare_put_header(&view, wire);
    declare_put_texts(&view, wire);
    return bytes;
}
