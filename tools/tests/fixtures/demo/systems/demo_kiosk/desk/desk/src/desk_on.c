#include <string.h>

#include "systems/demo_kiosk/desk/desk/src/desk_glue.h"

```c
static void desk_forward(const ev_view *view, ev_out *out, const desk_ask *event) {
    counts_add add = {.ticket = event->request, .counter = event->counter, .amount = event->amount,
                      .label_bytes = event->label_bytes};
    desk_waiting waiting = {.request = event->request};
    uint32_t label_bytes = 0;
    const unsigned char *label = ev_view_tail(view, &label_bytes);
    unsigned char *tail = desk_emit_counts_add(out, &add, label_bytes);
    if (tail == NULL) return;
    if (label_bytes > 0) memcpy(tail, label, label_bytes);
    ev_commit(out);
    (void)desk_emit_waiting(out, &waiting);
}
