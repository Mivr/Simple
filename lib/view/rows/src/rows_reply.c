#include <string.h>

#include "lib/view/rows/rows.h"

uint32_t rows_prepare(const rows_reply *reply, uint64_t conn, call_reply *fixed) {
    rows counter = {.bytes = NULL, .capacity = ROWS_TAIL_MAX, .counting = true};
    if (fixed == NULL) return 0;
    *fixed = (call_reply){.conn = conn, .overflow = 1};
    if (reply == NULL) return 0;
    fixed->is_error = reply->is_error != 0 ? 1 : 0;
    if (reply->fill != NULL) reply->fill(&counter, reply->subject);
    if (counter.overflow) return 0;
    fixed->overflow = 0;
    fixed->rows = counter.rows;
    fixed->bytes = counter.used;
    return counter.used;
}

void rows_fill(const rows_reply *reply, unsigned char *tail, uint32_t bytes) {
    rows writer = {.bytes = tail, .capacity = bytes, .counting = false};
    if (tail == NULL || bytes == 0) return;
    if (reply != NULL && reply->fill != NULL && bytes <= ROWS_TAIL_MAX) reply->fill(&writer, reply->subject);
    if (writer.overflow || writer.used != bytes) memset(tail, 0, bytes);
}
