#include <string.h>

#include "lib/view/rows/rows.h"
#include "lib/view/rows/src/rows_internal.h"

typedef enum rows_form { ROWS_FORM_CELLS = 0, ROWS_FORM_FLAT, ROWS_FORM_OVERFLOW } rows_form;

static rows rows_measure(const rows_reply *reply) {
    rows counter = {.bytes = NULL, .capacity = UINT32_MAX, .counting = true};
    if (reply->fill != NULL) reply->fill(&counter, reply->subject);
    return counter;
}

static rows_form rows_form_of(const rows *counter) {
    if (counter->overflow) return ROWS_FORM_OVERFLOW;
    if (counter->used <= ROWS_TAIL_MAX) return ROWS_FORM_CELLS;
    return counter->shown <= ROWS_SHOWN_MAX ? ROWS_FORM_FLAT : ROWS_FORM_OVERFLOW;
}

uint32_t rows_prepare(const rows_reply *reply, uint64_t conn, call_reply *fixed) {
    rows counter;
    rows_form form;
    if (fixed == NULL) return 0;
    *fixed = (call_reply){.conn = conn, .overflow = 1};
    if (reply == NULL) return 0;
    fixed->is_error = reply->is_error != 0 ? 1 : 0;
    counter = rows_measure(reply);
    form = rows_form_of(&counter);
    if (form == ROWS_FORM_OVERFLOW) return 0;
    fixed->overflow = 0;
    fixed->rows = form == ROWS_FORM_FLAT ? 1 : counter.rows;
    fixed->bytes = form == ROWS_FORM_FLAT ? ROWS_FLAT_HEAD_BYTES + counter.shown : counter.used;
    return fixed->bytes;
}

static void rows_open_flat(rows *writer, uint32_t shown) {
    static const unsigned char head[ROWS_FLAT_HEAD_BYTES - ROWS_LENGTH_BYTES] = {ROWS_TAG_ROW, 0, 0, ROWS_TAG_LITERAL};
    if (writer->capacity < ROWS_FLAT_HEAD_BYTES) {
        writer->overflow = true;
        return;
    }
    memcpy(writer->bytes, head, sizeof head);
    rows_store_le(writer->bytes + sizeof head, shown, ROWS_LENGTH_BYTES);
    writer->used = ROWS_FLAT_HEAD_BYTES;
    writer->rows = 1;
    writer->flat = true;
}

static void rows_write_reply(const rows_reply *reply, rows *writer) {
    rows counter = rows_measure(reply);
    rows_form form = rows_form_of(&counter);
    if (form == ROWS_FORM_OVERFLOW) {
        writer->overflow = true;
        return;
    }
    if (form == ROWS_FORM_FLAT) rows_open_flat(writer, counter.shown);
    if (!writer->overflow) reply->fill(writer, reply->subject);
}

void rows_fill(const rows_reply *reply, unsigned char *tail, uint32_t bytes) {
    rows writer = {.bytes = tail, .capacity = bytes, .counting = false};
    if (tail == NULL || bytes == 0) return;
    if (reply != NULL && reply->fill != NULL && bytes <= ROWS_TAIL_MAX) rows_write_reply(reply, &writer);
    if (writer.overflow || writer.used != bytes) memset(tail, 0, bytes);
}
