#include <string.h>

#include "lib/mod/roll/src/roll_glue.h"

enum { ROLL_ON_LABEL_MAX = 32 };

void roll_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const roll_label *label = roll_read_label(view);
    roll_present present = {.starts = event->starts, .system = ev_view_system(view), .base = ev_view_base(view)};
    unsigned char *tail;
    (void)head;
    if (label == NULL || label->len > ROLL_ON_LABEL_MAX) return;
    present.label_bytes = label->len;
    tail = roll_emit_present(out, &present, label->len);
    if (tail == NULL) return;
    memcpy(tail, label->text, label->len);
    ev_commit(out);
}
