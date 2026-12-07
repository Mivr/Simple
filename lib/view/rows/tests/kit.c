#include "lib/view/rows/tests/kit.h"

#include <string.h>

enum { KIT_AREA_BYTES = KIT_GUARD_BYTES + ROWS_TAIL_MAX + KIT_GUARD_BYTES, KIT_REPEAT_BYTES = 70000, KIT_FLAT_HEAD_BYTES = 6 };

const uint64_t kit_conn = 0x0000000700000003u;

static unsigned char kit_area[KIT_AREA_BYTES];
static unsigned char kit_direct[ROWS_TAIL_MAX];
static char kit_text_storage[ROWS_TEXT_MAX];
static char kit_repeat_storage[KIT_REPEAT_BYTES + 1];
static core_buf_t kit_buffer;
static kit_answer kit_last;

static bool kit_guards_kept(uint32_t bytes) {
    for (size_t position = 0; position < KIT_GUARD_BYTES; position++) {
        if (kit_area[position] != KIT_GUARD || kit_area[KIT_GUARD_BYTES + bytes + position] != KIT_GUARD) return false;
    }
    return true;
}

static bool kit_is_flat(uint32_t bytes, uint32_t shown) {
    const unsigned char head[KIT_FLAT_HEAD_BYTES] = {ROWS_TAG_ROW, 0, 0, ROWS_TAG_LITERAL, (unsigned char)(shown & 0xFFu),
                                                     (unsigned char)(shown >> 8u)};
    if (bytes != (uint64_t)KIT_FLAT_HEAD_BYTES + shown || shown >= ROWS_TEXT_MAX) return false;
    return memcmp(kit_area + KIT_GUARD_BYTES, head, sizeof head) == 0;
}

static bool kit_agrees(rows_fill_fn fill, const void *subject, uint32_t bytes) {
    rows writer = {.bytes = kit_direct, .capacity = ROWS_TAIL_MAX};
    if (fill != NULL) fill(&writer, subject);
    if (writer.overflow) return kit_is_flat(bytes, writer.shown);
    return writer.used == bytes && memcmp(kit_direct, kit_area + KIT_GUARD_BYTES, bytes) == 0;
}

rows_render_rc kit_render(const unsigned char *tail, uint32_t bytes) {
    if (!core_buf_init(&kit_buffer, kit_text_storage, sizeof kit_text_storage)) return ROWS_TOO_LONG;
    return rows_render(tail, bytes, &kit_buffer);
}

const char *kit_rendered(void) {
    return core_buf_cstr(&kit_buffer);
}

size_t kit_rendered_length(void) {
    return core_buf_len(&kit_buffer);
}

const unsigned char *kit_tail(void) {
    return kit_area + KIT_GUARD_BYTES;
}

const kit_answer *kit_reply(rows_fill_fn fill, const void *subject, uint8_t is_error) {
    rows_reply reply = {.fill = fill, .subject = subject, .is_error = is_error};
    memset(kit_area, KIT_GUARD, sizeof kit_area);
    kit_last = (kit_answer){.rendered = ROWS_MALFORMED};
    kit_last.prepared = rows_prepare(&reply, kit_conn, &kit_last.fixed);
    if (kit_last.prepared > 0) rows_fill(&reply, kit_area + KIT_GUARD_BYTES, kit_last.prepared);
    kit_last.guards_kept = kit_guards_kept(kit_last.prepared);
    kit_last.agreed = kit_agrees(fill, subject, kit_last.prepared);
    kit_last.rendered = kit_render(kit_tail(), kit_last.prepared);
    kit_last.text = kit_rendered();
    return &kit_last;
}

const char *kit_text_of(rows_fill_fn fill, const void *subject) {
    const kit_answer *answer = kit_reply(fill, subject, 0);
    if (answer->fixed.overflow != 0) return "kit: the rows overflowed";
    if (answer->fixed.conn != kit_conn || answer->fixed.bytes != answer->prepared) return "kit: the fixed part is wrong";
    if (!answer->guards_kept) return "kit: the fill wrote outside its tail";
    if (!answer->agreed) return "kit: the measure and the fill disagree";
    if (answer->rendered != ROWS_RENDERED) return "kit: the tail did not render";
    return answer->text;
}

char *rows_kit_repeat(char byte, size_t count) {
    size_t length = count < KIT_REPEAT_BYTES ? count : KIT_REPEAT_BYTES;
    memset(kit_repeat_storage, byte, length);
    kit_repeat_storage[length] = '\0';
    return kit_repeat_storage;
}
